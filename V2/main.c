/*
 * Refrigerador climatizado de charutos - RP2040 + FreeRTOS (SMP)
 *
 * Tarefa        Nucleo  Prio  Periodo   Funcao
 * Sensores        1      2    2 s       le NTC (ADC) e DHT11, publica na fila
 * Controle        0      3    100 ms    liga/desliga com histerese -> PWM da Peltier
 * Comunicacao     0      1    20 ms     UART/Bluetooth: comandos e telemetria (1 s)
 *
 * Sincronizacao: fila de 1 posicao (xQueueOverwrite/xQueuePeek) para os sensores
 * e mutex para a configuracao/estado compartilhados.
 */
#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "hardware/pwm.h"
#include "hardware/uart.h"
#include "hardware/clocks.h"

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"

#include "logica.h"
#include "sensores.h"

// ================= PINOS / PARAMETROS =================
#define UART_ID               uart0
#define BAUD_RATE             9600
#define BT_TX_PIN             0
#define BT_RX_PIN             1
#ifndef PELTIER_PWM_PIN
#define PELTIER_PWM_PIN       20           // -> driver de potencia (MOSFET), nunca direto na carga
#endif
#define PWM_WRAP              1000         // nivel = percentual * 10
#define PWM_FREQ_HZ           20000.0f

#define PERIODO_SENSORES_MS   2000
#define PERIODO_CONTROLE_MS   100
#define PERIODO_COM_MS        20
#define PERIODO_TELEMETRIA_MS 1000
#define SENSOR_TIMEOUT_MS     6000         // dado mais velho que isso = sensor travado -> desliga

// ================= ESTADO COMPARTILHADO =================
typedef struct {
    // configuracao (escrita pela Comunicacao, lida pelo Controle)
    float  setpoint;
    modo_t modo;
    float  pwm_manual;
    // saidas (escritas pelo Controle / IA, lidas pela Comunicacao)
    float  pwm;
    bool   protecao;                       // true: Peltier forcada a 0 por seguranca
} estado_t;

static estado_t          g_estado = { SP_INICIAL, MODO_AUTO, 0.0f, 0.0f, false };
static SemaphoreHandle_t g_mutex;
static QueueHandle_t     g_fila_sensores;  // 1 posicao: sempre o dado mais recente

static uint pwm_slice, pwm_chan;

static inline uint32_t agora_ms(void) { return (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS); }

// ================= ATUADOR =================
static void peltier_init(void) {
    gpio_set_function(PELTIER_PWM_PIN, GPIO_FUNC_PWM);
    pwm_slice = pwm_gpio_to_slice_num(PELTIER_PWM_PIN);
    pwm_chan  = pwm_gpio_to_channel(PELTIER_PWM_PIN);
    pwm_set_wrap(pwm_slice, PWM_WRAP);
    pwm_set_clkdiv(pwm_slice, (float)clock_get_hz(clk_sys) / (PWM_FREQ_HZ * (PWM_WRAP + 1)));
    pwm_set_chan_level(pwm_slice, pwm_chan, 0);        // sempre inicia desligada
    pwm_set_enabled(pwm_slice, true);
}

static void peltier_set(float percentual) {
    percentual = logica_limitar(percentual, 0.0f, PWM_MAX_PCT);   // teto de 70 % tambem aqui
    uint16_t level = (uint16_t)((percentual * PWM_WRAP) / 100.0f);
    pwm_set_chan_level(pwm_slice, pwm_chan, level);
}

// ================= TAREFA: SENSORES (nucleo 1, prio 2, 2 s) =================
static void tarefa_sensores(void *arg) {
    (void)arg;
    float ultimo_t = 0.0f, ultimo_h = 0.0f;
    TickType_t ref = xTaskGetTickCount();

    for (;;) {
        sensores_t s;
        s.t_ntc  = sensores_ler_ntc(&s.raw);
        s.r_ntc  = logica_ntc_resistencia(s.raw);
        s.ntc_ok = (s.t_ntc != NTC_INVALIDO);

        float h, t;
        s.dht_ok = sensores_ler_dht11(&h, &t);
        if (s.dht_ok) { ultimo_t = t; ultimo_h = h; }
        s.t_dht = ultimo_t;
        s.h_dht = ultimo_h;
        s.ts_ms = agora_ms();

        xQueueOverwrite(g_fila_sensores, &s);
        vTaskDelayUntil(&ref, pdMS_TO_TICKS(PERIODO_SENSORES_MS));
    }
}

// ================= TAREFA: CONTROLE (nucleo 0, prio 3, 100 ms) =================
static void tarefa_controle(void *arg) {
    (void)arg;
    bool ligada = false;                    // estado do liga/desliga (histerese)
    TickType_t ref = xTaskGetTickCount();

    for (;;) {
        vTaskDelayUntil(&ref, pdMS_TO_TICKS(PERIODO_CONTROLE_MS));

        sensores_t s;
        bool tem_dado = (xQueuePeek(g_fila_sensores, &s, 0) == pdTRUE);
        bool fresco   = tem_dado && ((agora_ms() - s.ts_ms) <= SENSOR_TIMEOUT_MS);

        // configuracao atual (copia sob mutex)
        xSemaphoreTake(g_mutex, portMAX_DELAY);
        float  sp   = g_estado.setpoint;
        modo_t modo = g_estado.modo;
        float  pman = g_estado.pwm_manual;
        xSemaphoreGive(g_mutex);

        // temperatura de referencia: NTC; se falhar, DHT11
        float t_ref = 0.0f;
        bool  ref_ok = false;
        if (fresco && s.ntc_ok)      { t_ref = s.t_ntc; ref_ok = true; }
        else if (fresco && s.dht_ok) { t_ref = s.t_dht; ref_ok = true; }

        float pwm;
        bool  protecao = false;
        if (!ref_ok || t_ref <= TEMP_CORTE_MIN) {
            protecao = true;                // sem sensor valido/atual, ou frio demais
            ligada   = false;
            pwm      = 0.0f;
        } else if (modo == MODO_MANUAL) {
            pwm    = pman;
            ligada = (pwm > 0.0f);
        } else {
            pwm = logica_onoff(&ligada, t_ref, sp);
        }

        peltier_set(pwm);

        xSemaphoreTake(g_mutex, portMAX_DELAY);
        g_estado.pwm      = pwm;
        g_estado.protecao = protecao;
        xSemaphoreGive(g_mutex);
    }
}

// ================= TAREFA: COMUNICACAO (nucleo 0, prio 1, 20 ms) =================
static void aplicar_comando(const comando_t *c) {
    xSemaphoreTake(g_mutex, portMAX_DELAY);
    if (c->tipo == CMD_CAL || c->tipo == CMD_R0) {
        if (c->tipo == CMD_R0) {
            logica_set_r0(c->valor);
        } else {
            sensores_t s = { NTC_INVALIDO, false, 0.0f, 0.0f, false, 0, 0, 0.0f };
            if (xQueuePeek(g_fila_sensores, &s, 0) == pdTRUE) logica_calibrar_r0(s.raw, c->valor);
        }
    } else if (c->tipo == CMD_SET) {
        g_estado.setpoint = c->valor;
        g_estado.modo     = MODO_AUTO;
    } else {
        g_estado.pwm_manual = c->valor;
        g_estado.modo       = MODO_MANUAL;
    }
    xSemaphoreGive(g_mutex);
}

static void enviar_telemetria(void) {
    sensores_t s = { NTC_INVALIDO, false, 0.0f, 0.0f, false, 0, 0, 0.0f };
    xQueuePeek(g_fila_sensores, &s, 0);                // se ainda nao ha dado, envia zeros

    xSemaphoreTake(g_mutex, portMAX_DELAY);
    estado_t e = g_estado;
    xSemaphoreGive(g_mutex);

    char buf[176];
    snprintf(buf, sizeof(buf),
             "T_DHT:%.1f,H_DHT:%.1f,T_NTC:%.1f,SP:%.1f,PWM:%d,MODO:%s,RAW:%u,RNTC:%.0f,R0:%.0f\n",
             s.t_dht, s.h_dht, s.ntc_ok ? s.t_ntc : NTC_INVALIDO, e.setpoint,
             (int)(e.pwm + 0.5f), (e.modo == MODO_AUTO) ? "AUTO" : "MANUAL",
             (unsigned)s.raw, s.r_ntc, logica_get_r0());
    uart_puts(UART_ID, buf);
}

static void tarefa_comunicacao(void *arg) {
    (void)arg;
    char linha[32];
    int  n = 0;
    uint32_t acumulado_ms = 0;
    TickType_t ref = xTaskGetTickCount();

    for (;;) {
        vTaskDelayUntil(&ref, pdMS_TO_TICKS(PERIODO_COM_MS));

        while (uart_is_readable(UART_ID)) {
            char c = uart_getc(UART_ID);
            if (c == '\n' || c == '\r') {
                if (n > 0) {
                    linha[n] = '\0';
                    comando_t cmd;
                    if (logica_parse_comando(linha, &cmd)) aplicar_comando(&cmd);
                    n = 0;
                }
            } else if (n < (int)sizeof(linha) - 1) {
                linha[n++] = c;
            } else {
                n = 0;                                  // linha longa demais: descarta
            }
        }

        acumulado_ms += PERIODO_COM_MS;
        if (acumulado_ms >= PERIODO_TELEMETRIA_MS) {
            acumulado_ms = 0;
            enviar_telemetria();
        }
    }
}

// ================= HOOKS DE FALHA DO FREERTOS =================
// Em qualquer falha grave do sistema, a Peltier e desligada.
static void falha_fatal(void) {
    peltier_set(0.0f);
    taskDISABLE_INTERRUPTS();
    for (;;) { tight_loop_contents(); }
}
void vApplicationMallocFailedHook(void) { falha_fatal(); }
void vApplicationStackOverflowHook(TaskHandle_t t, char *nome) { (void)t; (void)nome; falha_fatal(); }

// ================= MAIN =================
int main(void) {
    // Hardware
    peltier_init();                                     // primeiro: garante Peltier desligada
    sensores_init();
    uart_init(UART_ID, BAUD_RATE);
    gpio_set_function(BT_TX_PIN, GPIO_FUNC_UART);
    gpio_set_function(BT_RX_PIN, GPIO_FUNC_UART);

    // Objetos do FreeRTOS
    g_mutex         = xSemaphoreCreateMutex();
    g_fila_sensores = xQueueCreate(1, sizeof(sensores_t));
    if (g_mutex == NULL || g_fila_sensores == NULL) falha_fatal();

    // Tarefas (com afinidade de nucleo) - retornos verificados antes de iniciar o escalonador
    BaseType_t ok = pdPASS;
    ok &= xTaskCreateAffinitySet(tarefa_sensores,    "Sensores",    512,  NULL, 2, 1u << 1, NULL);
    ok &= xTaskCreateAffinitySet(tarefa_controle,    "Controle",    512,  NULL, 3, 1u << 0, NULL);
    ok &= xTaskCreateAffinitySet(tarefa_comunicacao, "Comunicacao", 1024, NULL, 1, 1u << 0, NULL);
    if (ok != pdPASS) falha_fatal();

    vTaskStartScheduler();
    falha_fatal();                                      // nunca deveria chegar aqui
    return 0;
}
