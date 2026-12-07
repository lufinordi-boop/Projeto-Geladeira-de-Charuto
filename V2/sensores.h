#ifndef SENSORES_H
#define SENSORES_H
#include <stdbool.h>
#include <stdint.h>

#define NTC_ADC_PIN      26
#define NTC_ADC_CHANNEL  0
#define DHT11_PIN        16

typedef struct {
    float    t_ntc;      // C (NTC_INVALIDO se falha)
    bool     ntc_ok;
    float    t_dht;      // ultimo valor valido do DHT11
    float    h_dht;
    bool     dht_ok;     // true se a leitura DESTE ciclo foi valida
    uint32_t ts_ms;      // instante da aquisicao (ms desde o boot)
    uint16_t raw;        // media do ADC (0..4095), para calibracao
    float    r_ntc;      // resistencia do NTC em ohms (0 se invalida)
} sensores_t;

void  sensores_init(void);
float sensores_ler_ntc(uint16_t *raw);              // media de 8 leituras do ADC (raw pode ser NULL)
bool  sensores_ler_dht11(float *umid, float *temp); // com checksum
#endif
