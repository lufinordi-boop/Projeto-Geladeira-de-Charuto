/* Teste no PC:  gcc -Wall -o teste teste_logica.c logica.c -lm && ./teste */
#include <stdio.h>
#include <math.h>
#include "logica.h"

static int falhas = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FALHOU: %s\n", msg); falhas++; } else printf("ok: %s\n", msg); } while (0)

int main(void) {
    // NTC 10k a 25 C: raw ~ 2047/2048 (divisor 10k/10k)
    float t = logica_ntc_celsius(2048);
    printf("raw 2048 -> %.2f C\n", t);
    CHECK(fabsf(t - 25.0f) < 0.2f, "NTC 10k em 25 C");
    CHECK(logica_ntc_celsius(0) == NTC_INVALIDO, "ADC = 0 e invalido");
    CHECK(logica_ntc_celsius(4095) == NTC_INVALIDO, "ADC = 4095 e invalido");
    CHECK(logica_ntc_celsius(4090) == NTC_INVALIDO, "curto quase total fora da faixa e invalido");
    CHECK(logica_ntc_celsius(2200) > logica_ntc_celsius(2000), "NTC em 3V3: mais tensao no ADC => NTC com menos R => mais quente");

    // Calibracao 1 ponto: NTC de 4k7 a 25 C com R_FIXO 10k  => raw = 4095*10k/(10k+4.7k) ~ 2786
    logica_set_r0(R0_NTC);
    CHECK(logica_calibrar_r0(2786, 25.0f), "CAL aceita");
    CHECK(fabsf(logica_get_r0() - 4700.0f) < 80.0f, "CAL achou R0 ~ 4k7");
    CHECK(fabsf(logica_ntc_celsius(2786) - 25.0f) < 0.05f, "apos CAL, leitura = referencia");
    CHECK(!logica_calibrar_r0(0, 25.0f), "CAL com ADC invalido rejeitada");
    logica_set_r0(R0_NTC);

    // Liga/desliga com histerese: SP = 18
    bool lig = false; float sp = 18.0f;
    CHECK(logica_onoff(&lig, 18.3f, sp) == 0.0f, "18.3 C: ainda desligada (dentro da histerese)");
    CHECK(logica_onoff(&lig, 18.5f, sp) == PWM_MAX_PCT, "18.5 C: liga em 70 %");
    CHECK(logica_onoff(&lig, 18.2f, sp) == PWM_MAX_PCT, "18.2 C: continua ligada");
    CHECK(logica_onoff(&lig, 18.0f, sp) == 0.0f, "18.0 C: desliga");
    CHECK(logica_onoff(&lig, 18.4f, sp) == 0.0f, "18.4 C: continua desligada");

    // Comandos
    comando_t c;
    CHECK(logica_parse_comando("SET:19.5", &c) && c.tipo == CMD_SET && fabsf(c.valor - 19.5f) < 1e-3f, "SET:19.5");
    CHECK(logica_parse_comando("SET:99", &c) && c.valor == SP_MAX, "SET satura em 30");
    CHECK(logica_parse_comando("MAN:100", &c) && c.tipo == CMD_MAN && c.valor == PWM_MAX_PCT, "MAN:100 satura em 70");
    CHECK(logica_parse_comando("MAN:-5", &c) && c.valor == 0.0f, "MAN negativo vira 0");
    CHECK(logica_parse_comando("CAL:24.5", &c) && c.tipo == CMD_CAL && fabsf(c.valor - 24.5f) < 1e-3f, "CAL:24.5");
    CHECK(logica_parse_comando("R0:4700", &c) && c.tipo == CMD_R0 && c.valor == 4700.0f, "R0:4700");
    CHECK(!logica_parse_comando("R0:", &c), "R0 vazio rejeitado");
    CHECK(!logica_parse_comando("SET:abc", &c), "SET invalido rejeitado");
    CHECK(!logica_parse_comando("XYZ:1", &c), "comando desconhecido rejeitado");
    CHECK(!logica_parse_comando("SET:18x", &c), "lixo apos numero rejeitado");

    CHECK(logica_dht_valido(60.0f, 20.0f), "DHT valido");
    CHECK(!logica_dht_valido(120.0f, 20.0f), "DHT umidade > 100 invalida");

    printf(falhas ? "\n%d FALHA(S)\n" : "\nTODOS OS TESTES PASSARAM\n", falhas);
    return falhas != 0;
}
