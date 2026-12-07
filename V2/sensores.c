#include "sensores.h"
#include "logica.h"
#include "pico/stdlib.h"
#include "hardware/adc.h"
#include "hardware/sync.h"
#include "FreeRTOS.h"
#include "task.h"

void sensores_init(void) {
    adc_init();
    adc_gpio_init(NTC_ADC_PIN);
    gpio_init(DHT11_PIN);
    gpio_pull_up(DHT11_PIN);
}

float sensores_ler_ntc(uint16_t *raw_out) {
    adc_select_input(NTC_ADC_CHANNEL);
    uint32_t soma = 0;
    for (int i = 0; i < 8; i++) {
        soma += adc_read();
        busy_wait_us_32(200);
    }
    uint16_t raw = (uint16_t)(soma / 8);
    if (raw_out) *raw_out = raw;
    return logica_ntc_celsius(raw);
}

// Espera o pino chegar em 'nivel'. Devolve us gastos ou -1 (timeout).
static int dht_esperar(bool nivel, uint32_t timeout_us) {
    absolute_time_t t0 = get_absolute_time();
    while (gpio_get(DHT11_PIN) != nivel) {
        if (absolute_time_diff_us(t0, get_absolute_time()) > (int64_t)timeout_us) return -1;
    }
    return (int)absolute_time_diff_us(t0, get_absolute_time());
}

bool sensores_ler_dht11(float *umid, float *temp) {
    uint8_t d[5] = {0};

    // Pulso de start (20 ms): cede o processador as outras tarefas
    gpio_set_dir(DHT11_PIN, GPIO_OUT);
    gpio_put(DHT11_PIN, 0);
    vTaskDelay(pdMS_TO_TICKS(20));
    gpio_put(DHT11_PIN, 1);
    busy_wait_us_32(30);
    gpio_set_dir(DHT11_PIN, GPIO_IN);
    gpio_pull_up(DHT11_PIN);

    // Medicao dos 40 bits: temporizacao critica (~4 ms) -> interrupcoes desligadas neste nucleo
    uint32_t irq = save_and_disable_interrupts();
    bool ok = dht_esperar(0, 100) >= 0 && dht_esperar(1, 120) >= 0 && dht_esperar(0, 120) >= 0;
    for (int i = 0; ok && i < 40; i++) {
        if (dht_esperar(1, 100) < 0) { ok = false; break; }      // fim do nivel baixo (~50 us)
        int alto = dht_esperar(0, 120);                          // largura do pulso alto
        if (alto < 0) { ok = false; break; }
        d[i / 8] <<= 1;
        if (alto > 40) d[i / 8] |= 1;                            // ~26 us = 0 ; ~70 us = 1
    }
    restore_interrupts(irq);

    if (!ok || d[4] != ((d[0] + d[1] + d[2] + d[3]) & 0xFF)) return false;
    float u = d[0] + d[1] * 0.1f;
    float t = d[2] + (d[3] & 0x7F) * 0.1f;
    if (!logica_dht_valido(u, t)) return false;
    *umid = u;
    *temp = t;
    return true;
}
