/* Umidor refrigerado V2 - RP2040 + FreeRTOS
   Tarefas:  sensores (prio 2) -> fila -> controle (prio 3) ; bluetooth/USB (prio 1)            */
#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "hardware/adc.h"
#include "hardware/pwm.h"
#include "hardware/uart.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include "config.h"
#include "ntc.h"
#include "dht11.h"
#include "control.h"
#include "proto.h"

typedef enum { MODE_OFF = 0, MODE_AUTO = 1, MODE_MAN = 2 } run_mode_t;

typedef struct {            /* leitura enviada da tarefa de sensores para o controle */
    float ntc_c, dht_c, dht_h;
    bool  ntc_ok, dht_ok;
} reading_t;

typedef struct {            /* estado compartilhado (protegido por mutex) */
    reading_t  r;
    bool       peltier_on;
    int        duty;
    run_mode_t mode;
    float      setpoint, band;
    int        manual_duty;
} state_t;

static state_t g;
static SemaphoreHandle_t g_mtx;
static QueueHandle_t q_read;       /* tamanho 1, sobrescreve: sempre a leitura mais nova */

/* ---------------- PWM do Peltier (GP20, 1 kHz) ---------------- */
static uint pwm_slice, pwm_chan;
static const uint16_t PWM_WRAP = 12499;   /* 125 MHz / 10 / 12500 = 1 kHz */
static void peltier_init(void)
{
    gpio_set_function(PIN_PELTIER_PWM, GPIO_FUNC_PWM);
    pwm_slice = pwm_gpio_to_slice_num(PIN_PELTIER_PWM);
    pwm_chan  = pwm_gpio_to_channel(PIN_PELTIER_PWM);
    pwm_set_clkdiv(pwm_slice, 10.0f);
    pwm_set_wrap(pwm_slice, PWM_WRAP);
    pwm_set_chan_level(pwm_slice, pwm_chan, 0);     /* sai desligado */
    pwm_set_enabled(pwm_slice, true);
}
static void peltier_set(int duty_pct)
{
    if (duty_pct < 0) duty_pct = 0;
    if (duty_pct > 100) duty_pct = 100;
    pwm_set_chan_level(pwm_slice, pwm_chan, (uint16_t)((uint32_t)PWM_WRAP * duty_pct / 100));
}

/* ---------------- Tarefa 1: sensores ---------------- */
static void task_sensors(void *arg)
{
    (void)arg;
    reading_t r = {0};
    bool first = true;
    int dht_fail = 0;
    TickType_t last = xTaskGetTickCount();
    uint32_t n = 0;
    for (;;) {
        /* NTC: 16 amostras (media) + filtro exponencial */
        uint32_t acc = 0;
        adc_select_input(ADC_CH_NTC);
        for (int i = 0; i < 16; i++) acc += adc_read();
        bool ok;
        float t = ntc_celsius_from_raw(acc / 16.0f, &ok);
        r.ntc_ok = ok;
        if (ok) {
            r.ntc_c = first ? t : r.ntc_c + NTC_EMA_ALPHA * (t - r.ntc_c);
            first = false;
        }
        /* DHT11: a cada 2,5 s (minimo do sensor = 1 s) */
        if (n % 10 == 0) {
            float dt, dh;
            if (dht11_read(PIN_DHT11, &dt, &dh)) { r.dht_c = dt; r.dht_h = dh; r.dht_ok = true; dht_fail = 0; }
            else if (++dht_fail >= 3) r.dht_ok = false;
        }
        n++;
        xQueueOverwrite(q_read, &r);
        vTaskDelayUntil(&last, pdMS_TO_TICKS(250));
    }
}

/* ---------------- Tarefa 2: controle (a mais prioritaria) ---------------- */
static void task_control(void *arg)
{
    (void)arg;
    hyst_t h = { SP_DEFAULT, BAND_DEFAULT, false };
    run_mode_t prev_mode = MODE_OFF;
    bool out = false;
    TickType_t last_change = xTaskGetTickCount();
    reading_t r;
    for (;;) {
        if (xQueueReceive(q_read, &r, pdMS_TO_TICKS(1500)) != pdTRUE) {
            /* sem leitura nova por 1,5 s: falha de seguranca, desliga */
            peltier_set(0); out = false;
            xSemaphoreTake(g_mtx, portMAX_DELAY); g.peltier_on = false; g.duty = 0; g.r.ntc_ok = false; xSemaphoreGive(g_mtx);
            continue;
        }
        xSemaphoreTake(g_mtx, portMAX_DELAY);
        g.r = r;
        run_mode_t mode = g.mode;
        h.setpoint = g.setpoint; h.band = g.band;
        int man = g.manual_duty;
        xSemaphoreGive(g_mtx);

        bool want = false; int duty = 0;
        if (mode == MODE_AUTO && r.ntc_ok) {
            if (prev_mode != MODE_AUTO) { hyst_reset(&h, r.ntc_c); out = h.on; last_change = xTaskGetTickCount(); }
            bool next = out;
            hyst_t tmp = h; tmp.on = out;
            next = hyst_update(&tmp, r.ntc_c);
            if (next != out && (xTaskGetTickCount() - last_change) >= pdMS_TO_TICKS(MIN_HOLD_MS)) {
                out = next; last_change = xTaskGetTickCount();
            }
            want = out; duty = want ? PELTIER_DUTY_AUTO : 0;
        } else if (mode == MODE_MAN && r.ntc_ok) {
            want = man > 0; duty = man; out = want;
        } else {                      /* OFF, ou sensor com defeito */
            out = false;
        }
        prev_mode = mode;
        peltier_set(duty);
        xSemaphoreTake(g_mtx, portMAX_DELAY); g.peltier_on = want; g.duty = duty; xSemaphoreGive(g_mtx);
    }
}

/* ---------------- Tarefa 3: Bluetooth (UART0) + USB ---------------- */
static void send_line(const char *s)
{
    uart_puts(BT_UART, s);
    fputs(s, stdout); fflush(stdout);      /* espelho no USB */
}
static void handle_line(const char *line)
{
    cmd_t c;
    if (!proto_parse(line, &c)) { send_line("$A,ERR\n"); return; }
    xSemaphoreTake(g_mtx, portMAX_DELAY);
    switch (c.type) {
        case CMD_SP:   g.setpoint = c.value; break;
        case CMD_BAND: g.band = c.value; break;
        case CMD_MODE: g.mode = (run_mode_t)c.mode; break;
        case CMD_DUTY: g.manual_duty = (int)c.value; break;
        default: break;
    }
    xSemaphoreGive(g_mtx);
    send_line("$A,OK\n");
}
static void feed(char ch, char *buf, int *len)
{
    if (ch == '\r') return;
    if (ch == '\n') { buf[*len] = 0; if (*len) handle_line(buf); *len = 0; return; }
    if (*len < 47) buf[(*len)++] = ch; else *len = 0;
}
static void task_bt(void *arg)
{
    (void)arg;
    char bt_buf[48], usb_buf[48]; int bt_len = 0, usb_len = 0;
    TickType_t last_tx = xTaskGetTickCount(); uint32_t blink = 0;
    for (;;) {
        while (uart_is_readable(BT_UART)) feed(uart_getc(BT_UART), bt_buf, &bt_len);
        int c;
        while ((c = getchar_timeout_us(0)) != PICO_ERROR_TIMEOUT) feed((char)c, usb_buf, &usb_len);

        if (xTaskGetTickCount() - last_tx >= pdMS_TO_TICKS(250)) {
            last_tx += pdMS_TO_TICKS(250);
            state_t s;
            xSemaphoreTake(g_mtx, portMAX_DELAY); s = g; xSemaphoreGive(g_mtx);
            char line[128];
            snprintf(line, sizeof line, "$T,%.2f,%.1f,%.1f,%d,%.1f,%d,%d,%lu,%d\n",
                     s.r.ntc_ok ? s.r.ntc_c : 0.0f,
                     s.r.dht_ok ? s.r.dht_c : 0.0f,
                     s.r.dht_ok ? s.r.dht_h : 0.0f,
                     s.peltier_on ? 1 : 0, s.setpoint, (int)s.mode, s.duty,
                     (unsigned long)(xTaskGetTickCount() / 1000),
                     (s.r.ntc_ok ? 1 : 0) | (s.r.dht_ok ? 2 : 0));
            send_line(line);
            if ((++blink & 3) == 0) gpio_xor_mask(1u << PIN_LED);   /* LED pisca = sistema vivo */
        }
        vTaskDelay(pdMS_TO_TICKS(10));           /* FIFO da UART tem 32 bytes: 10 ms basta a 9600 */
    }
}

/* ---------------- ganchos de erro do FreeRTOS ---------------- */
void vAssertCalled(void) { peltier_set(0); for (;;); }
void vApplicationMallocFailedHook(void) { peltier_set(0); for (;;); }
void vApplicationStackOverflowHook(TaskHandle_t t, char *name) { (void)t; (void)name; peltier_set(0); for (;;); }

int main(void)
{
    stdio_init_all();
    peltier_init();                                   /* primeiro: garante Peltier desligado */
    gpio_init(PIN_LED); gpio_set_dir(PIN_LED, GPIO_OUT);
    adc_init(); adc_gpio_init(PIN_NTC_ADC);
    uart_init(BT_UART, BT_BAUD);
    gpio_set_function(PIN_BT_TX, GPIO_FUNC_UART);
    gpio_set_function(PIN_BT_RX, GPIO_FUNC_UART);

    g.mode = MODE_OFF; g.setpoint = SP_DEFAULT; g.band = BAND_DEFAULT; g.manual_duty = 0;
    g_mtx  = xSemaphoreCreateMutex();
    q_read = xQueueCreate(1, sizeof(reading_t));

    xTaskCreate(task_control, "control", STACK_WORDS, NULL, PRIO_CONTROL, NULL);
    xTaskCreate(task_sensors, "sensors", STACK_WORDS, NULL, PRIO_SENSORS, NULL);
    xTaskCreate(task_bt,      "bluetooth", STACK_WORDS, NULL, PRIO_BT,     NULL);
    vTaskStartScheduler();
    for (;;) {}
}
