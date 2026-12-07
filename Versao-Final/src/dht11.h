#pragma once
#include <stdbool.h>
/* Le o DHT11. Chamar de dentro de uma tarefa FreeRTOS. Intervalo minimo entre leituras: 1 s. */
bool dht11_read(unsigned pin, float *temp_c, float *hum_pct);
