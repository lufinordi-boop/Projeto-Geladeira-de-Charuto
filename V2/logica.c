#include "logica.h"
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

float logica_limitar(float v, float vmin, float vmax) {
    if (v < vmin) return vmin;
    if (v > vmax) return vmax;
    return v;
}

static float s_r0 = R0_NTC;          // pode ser recalibrado em tempo de execucao (CAL:/R0:)

float logica_get_r0(void) { return s_r0; }
void  logica_set_r0(float r0) { if (isfinite(r0) && r0 >= 500.0f && r0 <= 200000.0f) s_r0 = r0; }

float logica_ntc_resistencia(uint16_t raw) {
    if (raw == 0 || raw >= ADC_MAX) return 0.0f;
    // Divisor com NTC em 3V3: Vout/3V3 = R_FIXO/(R_FIXO+R_NTC)  =>  R_NTC = R_FIXO*(ADC_MAX-raw)/raw
    return R_FIXO * ((float)ADC_MAX - (float)raw) / (float)raw;
}

float logica_ntc_celsius(uint16_t raw) {
    float r_ntc = logica_ntc_resistencia(raw);
    if (r_ntc <= 0.0f) return NTC_INVALIDO;                   // aberto ou em curto

    // Equacao Beta: 1/T = 1/T0 + (1/B) * ln(R/R0)
    float inv_t = (1.0f / T0_KELVIN) + (1.0f / BETA_NTC) * logf(r_ntc / s_r0);
    float temp_c = (1.0f / inv_t) - 273.15f;

    if (!isfinite(temp_c) || temp_c < NTC_TEMP_MIN || temp_c > NTC_TEMP_MAX) return NTC_INVALIDO;
    return temp_c;
}

bool logica_calibrar_r0(uint16_t raw, float t_ref) {
    float r = logica_ntc_resistencia(raw);
    if (r <= 0.0f || t_ref < -20.0f || t_ref > 100.0f) return false;
    // R(T) = R0 * exp(B*(1/T - 1/T0))  =>  R0 = R / exp(B*(1/T_ref - 1/T0))
    float t_k = t_ref + 273.15f;
    float r0 = r / expf(BETA_NTC * ((1.0f / t_k) - (1.0f / T0_KELVIN)));
    if (!isfinite(r0) || r0 < 500.0f || r0 > 200000.0f) return false;
    s_r0 = r0;
    return true;
}

bool logica_dht_valido(float umid, float temp) {
    return umid >= 0.0f && umid <= DHT_UMID_MAX && temp <= DHT_TEMP_MAX;
}

float logica_onoff(bool *ligada, float temp, float setpoint) {
    if (*ligada && temp <= setpoint)
        *ligada = false;
    else if (!*ligada && temp >= setpoint + HISTERESE_TEMP)
        *ligada = true;
    return *ligada ? PWM_MAX_PCT : 0.0f;
}

bool logica_parse_comando(const char *linha, comando_t *cmd) {
    cmd_tipo_t tipo;
    if (strncmp(linha, "SET:", 4) == 0)      tipo = CMD_SET;
    else if (strncmp(linha, "MAN:", 4) == 0) tipo = CMD_MAN;
    else if (strncmp(linha, "CAL:", 4) == 0) tipo = CMD_CAL;
    else if (strncmp(linha, "R0:", 3) == 0)  tipo = CMD_R0;
    else return false;

    size_t pref = (tipo == CMD_R0) ? 3 : 4;
    char *fim = NULL;
    float v = strtof(linha + pref, &fim);
    if (fim == linha + pref || !isfinite(v)) return false;
    while (isspace((unsigned char)*fim)) fim++;
    if (*fim != '\0') return false;                            // lixo depois do numero

    cmd->tipo  = tipo;
    if (tipo == CMD_SET)      cmd->valor = logica_limitar(v, SP_MIN, SP_MAX);
    else if (tipo == CMD_MAN) cmd->valor = logica_limitar(v, 0.0f, PWM_MAX_PCT);
    else                      cmd->valor = v;                 // CAL / R0 sao validados na aplicacao
    return true;
}
