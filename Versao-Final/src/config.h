#pragma once
/* ===== Pinos (Pico RP2040) ===== */
#define PIN_BT_TX        0     /* GP0  UART0 TX -> RXD do HC-06 */
#define PIN_BT_RX        1     /* GP1  UART0 RX <- TXD do HC-06 */
#define PIN_NTC_ADC      26    /* GP26 = ADC0 (divisor 10k + NTC 10k) */
#define ADC_CH_NTC       0
#define PIN_DHT11        22    /* GP22 */
#define PIN_PELTIER_PWM  20    /* GP20 -> resistor 100R -> gate do IRLZ44N */
#define PIN_LED          25    /* LED da placa Pico */
#define BT_UART          uart0
#define BT_BAUD          9600  /* padrao do HC-06 */

/* ===== NTC ===== */
#define NTC_R_FIXED      10000.0f   /* R3: 10k do 3V3 ate o no do ADC */
#define NTC_R0           10000.0f   /* 10k a 25 C */
#define NTC_BETA         3950.0f    /* ajuste se o seu NTC for outro */
#define NTC_EMA_ALPHA    0.20f      /* filtro digital (media movel exponencial) */

/* ===== Controle ===== */
#define SP_DEFAULT       18.0f
#define BAND_DEFAULT     2.0f       /* liga de novo em SP + BAND */
#define PELTIER_PWM_HZ   1000       /* <= 1 kHz (aquece menos o MOSFET) */
#define PELTIER_DUTY_AUTO 100       /* % quando ligado no automatico */
#define MIN_HOLD_MS      5000       /* tempo minimo ligado/desligado */
#define TEMP_MIN_VALID   (-20.0f)
#define TEMP_MAX_VALID   (80.0f)

/* ===== Tarefas FreeRTOS: prioridade (maior numero = maior prioridade) ===== */
#define PRIO_BT          1   /* comunicacao: pode esperar */
#define PRIO_SENSORS     2   /* leitura dos sensores */
#define PRIO_CONTROL     3   /* controle do Peltier: a mais importante */
#define STACK_WORDS      512
