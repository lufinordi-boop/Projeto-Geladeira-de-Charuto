// Ensaio comparativo NTC/DHT11 — Raspberry Pi Pico, Pico SDK (C).
// Sem PWM, controle, IA ou comandos. Desenergize a etapa de potência.
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include "pico/stdlib.h"
#include "hardware/adc.h"
#include "hardware/sync.h"

#define NTC_ADC_PIN 26
#define NTC_ADC_CHANNEL 0
#define DHT11_PIN 22
#define R_FIXO 10000.0f
#define R0_NTC 10000.0f
#define T0_KELVIN 298.15f
#define BETA_NTC 3950.0f

static float ler_temperatura_ntc(void) {
    adc_select_input(NTC_ADC_CHANNEL);
    uint32_t soma = 0;
    for (int i = 0; i < 8; i++) {
        soma += adc_read();
        busy_wait_us_32(200);
    }
    uint16_t raw = soma / 8;
    if (raw == 0 || raw >= 4095) return -99.0f;
    // NTC ao 3,3 V, resistor fixo ao GND.
    float v = raw * 3.3f / 4095.0f;
    float r = R_FIXO * (3.3f - v) / v;
    return 1.0f / (1.0f/T0_KELVIN + logf(r/R0_NTC)/BETA_NTC)
           - 273.15f;
}

static bool esperar_nivel(int nivel, uint32_t limite_us) {
    uint64_t inicio = time_us_64();
    while (gpio_get(DHT11_PIN) != nivel) {
        if (time_us_64() - inicio >= limite_us) return false;
    }
    return true;
}

static bool ler_dht11(float *umidade, float *temperatura) {
    uint8_t dados[5] = {0};
    gpio_put(DHT11_PIN, 0);
    gpio_set_dir(DHT11_PIN, GPIO_OUT);
    sleep_ms(30);
    uint32_t irq = save_and_disable_interrupts();
    gpio_set_dir(DHT11_PIN, GPIO_IN);
    bool ok = esperar_nivel(1, 120) && esperar_nivel(0, 120)
           && esperar_nivel(1, 120) && esperar_nivel(0, 120);
    for (int i = 0; ok && i < 40; i++) {
        if (!esperar_nivel(1, 120)) { ok = false; break; }
        uint64_t inicio = time_us_64();
        if (!esperar_nivel(0, 120)) { ok = false; break; }
        dados[i/8] = (dados[i/8] << 1) | (time_us_64()-inicio > 45);
    }
    restore_interrupts(irq);
    if (!ok || dados[4] != ((dados[0]+dados[1]+dados[2]+dados[3]) & 0xff))
        return false;
    *umidade = dados[0] + dados[1]*0.1f;
    *temperatura = dados[2] + dados[3]*0.1f;
    return *umidade <= 100.0f && *temperatura <= 50.0f;
}

int main(void) {
    stdio_init_all();
    adc_init();
    adc_gpio_init(NTC_ADC_PIN);
    gpio_init(DHT11_PIN);
    gpio_set_dir(DHT11_PIN, GPIO_IN);
    gpio_pull_up(DHT11_PIN);
    sleep_ms(3000);
    printf("NTC_C,DHT11_C,UR_pct,desvio_C\n");
    while (true) {
        float ntc = ler_temperatura_ntc();
        float umidade, dht;
        if (isfinite(ntc) && ntc != -99.0f &&
            ler_dht11(&umidade, &dht)) {
            printf("%.2f,%.2f,%.2f,%.2f\n",
                   ntc, dht, umidade, ntc - dht);
        } else {
            printf("# amostra invalida\n");
        }
        sleep_ms(2000);
    }
}
