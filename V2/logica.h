/*
 * logica.h - Regras puras do sistema (sem dependencia de hardware / FreeRTOS).
 * Separadas para poderem ser testadas no PC (teste_logica.c).
 */
#ifndef LOGICA_H
#define LOGICA_H

#include <stdbool.h>
#include <stdint.h>

// ---------- NTC (divisor: NTC no lado de 3V3, resistor fixo ao GND) ----------
#define R_FIXO          10000.0f
#define R0_NTC          10000.0f
#define T0_KELVIN       298.15f
#define BETA_NTC        3950.0f      // valor tipico - confirmar no datasheet do NTC
#define ADC_MAX         4095
#define NTC_INVALIDO    (-99.0f)
#define NTC_TEMP_MIN    (-40.0f)     // faixa fisica aceita para o NTC
#define NTC_TEMP_MAX    (125.0f)

// ---------- DHT11 ----------
#define DHT_TEMP_MAX    60.0f
#define DHT_UMID_MAX    100.0f

// ---------- Controle liga/desliga ----------
#define PWM_MAX_PCT       70.0f      // limite: 70 % da capacidade total
#define HISTERESE_TEMP    0.5f       // liga em SP + 0,5 C; desliga em SP
#define TEMP_CORTE_MIN    4.0f       // protecao: desliga se T <= 4 C
#define SP_MIN            5.0f
#define SP_MAX            30.0f
#define SP_INICIAL        18.0f

typedef enum { MODO_AUTO = 0, MODO_MANUAL = 1 } modo_t;
typedef enum { CMD_SET = 1, CMD_MAN = 2, CMD_CAL = 3, CMD_R0 = 4 } cmd_tipo_t;
typedef struct { cmd_tipo_t tipo; float valor; } comando_t;

float logica_limitar(float v, float vmin, float vmax);

// Converte leitura ADC (12 bits) em temperatura (C). NTC_INVALIDO se fora de faixa.
float logica_ntc_celsius(uint16_t raw);

// Resistencia do NTC (ohms) a partir do ADC. 0 se invalido.
float logica_ntc_resistencia(uint16_t raw);

// Calibracao do NTC (1 ponto): ajusta R0 em tempo de execucao para que a leitura 'raw'
// corresponda a temperatura de referencia t_ref (C). Devolve false se nao for possivel.
bool  logica_calibrar_r0(uint16_t raw, float t_ref);
void  logica_set_r0(float r0);
float logica_get_r0(void);

// Valida leitura do DHT11 (mesmo criterio do relatorio).
bool logica_dht_valido(float umid, float temp);

// Liga/desliga com histerese. Atualiza *ligada e devolve o PWM em % (0 ou PWM_MAX_PCT).
float logica_onoff(bool *ligada, float temp, float setpoint);

// Interpreta uma linha "SET:xx", "MAN:xx", "CAL:xx" (temp. de referencia) ou "R0:xxxx" (ohms). Saturacao ja aplicada ao valor.
bool logica_parse_comando(const char *linha, comando_t *cmd);

#endif
