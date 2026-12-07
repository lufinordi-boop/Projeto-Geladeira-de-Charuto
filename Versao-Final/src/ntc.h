#pragma once
#include <stdbool.h>
/* adc_raw: 0..4095 (12 bits). NTC do no do ADC para o GND, R fixo para o 3V3. */
float ntc_celsius_from_raw(float adc_raw, bool *ok);
