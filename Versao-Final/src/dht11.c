#include "dht11.h"
#include "FreeRTOS.h"
#include "task.h"
#include "pico/stdlib.h"
#include "hardware/gpio.h"

static int wait_level(unsigned pin, bool level, uint32_t timeout_us)
{
    uint32_t t0 = time_us_32();
    while (gpio_get(pin) != level) {
        if (time_us_32() - t0 > timeout_us) return -1;
    }
    return (int)(time_us_32() - t0);
}

bool dht11_read(unsigned pin, float *temp_c, float *hum_pct)
{
    uint8_t d[5] = {0};
    gpio_init(pin);
    gpio_set_dir(pin, GPIO_OUT);
    gpio_put(pin, 0);
    vTaskDelay(pdMS_TO_TICKS(20));        /* start: 18 ms ou mais em nivel baixo */

    bool ok = true;
    taskENTER_CRITICAL();                  /* temporizacao em microssegundos: sem interrupcao */
    gpio_put(pin, 1);
    gpio_set_dir(pin, GPIO_IN);
    gpio_pull_up(pin);
    busy_wait_us(30);
    if (wait_level(pin, 0, 120) < 0 || wait_level(pin, 1, 120) < 0 || wait_level(pin, 0, 120) < 0) ok = false;
    for (int i = 0; ok && i < 40; i++) {
        if (wait_level(pin, 1, 100) < 0) { ok = false; break; }   /* fim dos 50 us em baixo */
        int hi = wait_level(pin, 0, 120);                        /* largura do pulso alto */
        if (hi < 0) { ok = false; break; }
        d[i / 8] <<= 1;
        if (hi > 40) d[i / 8] |= 1;                               /* ~26 us = 0 ; ~70 us = 1 */
    }
    taskEXIT_CRITICAL();

    if (!ok) return false;
    if ((uint8_t)(d[0] + d[1] + d[2] + d[3]) != d[4]) return false;   /* checksum */
    *hum_pct = d[0] + d[1] / 10.0f;
    float t = d[2] + (d[3] & 0x7F) / 10.0f;
    *temp_c = (d[3] & 0x80) ? -t : t;
    return true;
}
