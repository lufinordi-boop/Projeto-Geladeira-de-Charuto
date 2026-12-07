# Projeto Geladeira Charuto — André Ivo e Luís Felipe Nordi

Projeto integrado de Instrumentação e Microcontroladores: monitoramento de temperatura e umidade e controle térmico de uma câmara para charutos com RP2040, FreeRTOS e diagnóstico por árvore de decisão.

## Arquivos da V2

O [projeto V2](V2/) reúne firmware, painel supervisório, PCB e fluxogramas. Para obter também o FreeRTOS, clone com `git clone --recurse-submodules https://github.com/lufinordi-boop/Projeto-Geladeira-de-Charuto.git`.

## Documentação das montagens

- [Imagens das versões V1, V2 e V3](docs/imagens/README.md)
- [Lista de materiais](docs/lista-de-materiais.md)
- [Relatório do projeto em Word](docs/Artigo_umidor_Peltier_revisado.docx)

Os registros de bancada correspondem à V1 e à V2. O esquema e o layout da V3 documentam uma proposta teórica ainda sem ensaio de bancada.

## Arquitetura

```mermaid
flowchart LR
 NTC[NTC 10 kΩ] --> ADC[ADC GP26]
 ADC --> RP[RP2040 + FreeRTOS]
 DHT[DHT11 GP22] --> RP
 RP --> PWM[PWM GP20]
 PWM --> DRIVER[Driver de potência]
 DRIVER --> P[Peltier]
 RP <-->|UART0 / Bluetooth| PC[Painel Python]
 RP --> IA[Árvore de decisão]
```

## 1. Sensor de temperatura — NTC

Trecho do firmware desenvolvido: oito leituras ADC são promediadas; a resistência é calculada pelo divisor de tensão e convertida em temperatura pela equação Beta. A expressão pressupõe o NTC ligado ao lado de 3,3 V e o resistor fixo ao GND.

```c
uint32_t soma = 0;
for (int i = 0; i < 8; i++) {
    soma += adc_read();
    busy_wait_us_32(200);
}
uint16_t raw = soma / 8;
if (raw == 0 || raw >= 4095) return -99.0f;
float v_out = (raw * 3.3f) / 4095.0f;
float r_ntc = R_FIXO * (3.3f - v_out) / v_out;
float inv_T = (1.0f / T0_KELVIN)
    + (1.0f / BETA_NTC) * logf(r_ntc / R0_NTC);
float temp_c = (1.0f / inv_T) - 273.15f;
```

Parâmetros nominais: R_FIXO = R0_NTC = 10 kΩ, T0 = 298,15 K e Beta = 3950 K (valor típico, a confirmar).

## 2. Sensor digital — DHT11

O DHT11 fornece temperatura e umidade. O firmware mede os pulsos do sensor e verifica o checksum antes de aceitar os dados.

```c
if (!ok || dados[4] != ((dados[0]+dados[1]+dados[2]+dados[3]) & 0xff))
    return 0;
*umidade = dados[0] + dados[1] * 0.1f;
*temperatura = dados[2] + dados[3] * 0.1f;
return *umidade <= 100.0f && *temperatura <= 60.0f;
```

## 3. Calibração comparativa — NTC e DHT11

**Etapa experimental pendente.** O DHT11 será utilizado como referência comparativa, não como padrão metrológico rastreável. O programa separado [calibracao_sensores.c](calibracao/calibracao_sensores.c) realiza somente aquisição e comparação, sem controle térmico, PWM ou IA. O ensaio deve ser realizado com o circuito de potência desenergizado.

```c
float ntc = ler_temperatura_ntc();
float umidade, dht;
if (isfinite(ntc) && ntc != -99.0f &&
    ler_dht11(&umidade, &dht)) {
    printf("%.2f,%.2f,%.2f,%.2f\n",
           ntc, dht, umidade, ntc - dht);
}
```

Posicionar os sensores próximos, aguardar equilíbrio térmico e coletar pelo menos 30 pares válidos em cada patamar (por exemplo 15, 18, 20, 25 e 30 °C). Não aquecer diretamente os sensores. Registrar as médias e o desvio NTC − DHT11. Não há coeficientes de correção nem resultados experimentais definidos até o momento.

## 4. Controlador de temperatura e Peltier

Controlador proporcional com histerese de 0,5 °C, setpoint inicial de 18 °C, Kp = 20 pontos percentuais/°C e PWM limitado a 80%. O firmware desliga a Peltier se o NTC apresentar falha ou temperatura igual ou inferior a 4 °C.

Trecho da lógica automática, após a verificação de segurança:

```c
if (resfriando && ref <= sp) resfriando = 0;
else if (!resfriando && ref >= sp + HISTERESE_TEMP)
    resfriando = 1;
if (resfriando) {
    potencia = (int)((ref - sp) * GANHO_PROP);
    if (potencia < PWM_MIN_ATIVO) potencia = PWM_MIN_ATIVO;
    if (potencia > PWM_MAX_PCT) potencia = PWM_MAX_PCT;
}
```

Acionamento PWM (GP20) pelo driver de potência, nunca diretamente pelo GPIO:

```c
uint16_t level = (uint16_t)((percentual * 1000) / 100);
pwm_set_chan_level(slice_num, chan_num, level);
```

## 5. FreeRTOS

| Tarefa | Núcleo | Prioridade | Intervalo nominal |
|---|---:|---:|---:|
| Sensores | 1 | 2 | 2 s |
| Controle | 0 | 3 | 100 ms |
| IA | 1 | 1 | 5 s |
| Comunicação | 0 | 1 | 20 ms |

```c
xTaskCreateAffinitySet(tarefa_sensores, "Sensores", 512, NULL, 2, 1u << 1, NULL);
xTaskCreateAffinitySet(tarefa_controle, "Controle", 512, NULL, 3, 1u << 0, NULL);
xTaskCreateAffinitySet(tarefa_ia, "IA", 768, NULL, 1, 1u << 1, NULL);
xTaskCreateAffinitySet(tarefa_comunicacao, "Comunicacao", 1024, NULL, 1, 1u << 0, NULL);
```

O firmware original verifica os retornos das criações antes de iniciar o escalonador. Filas e mutex sincronizam dados e configuração.

## 6. Inteligência artificial embarcada

Árvore de decisão treinada com dados sintéticos em Python e exportada para C. O diagnóstico é consultivo e usa a temperatura interna do DHT11, umidade, erro em relação ao setpoint, tendência térmica e PWM.

```c
float x[5] = {t.s.dht_temp, t.s.dht_umid,
              t.s.dht_temp-t.sp, d.taxa, (float)t.pwm};
d.classe = modelo_ia_prever(x);
```

A validação experimental do modelo permanece pendente. A IA não comanda diretamente a Peltier.

## 7. Comunicação e interface

UART0 a 9600 baud, GP0/GP1, para Bluetooth. O painel Python recebe a telemetria, apresenta as medições e o diagnóstico e permite ajustar o setpoint e o modo de controle.

## Estado do projeto

- [x] Documentação dos trechos principais do firmware.
- [x] Exemplo independente de aquisição para calibração.
- [ ] Publicação dos arquivos completos do firmware, painel e treinamento.
- [ ] Calibração experimental e validação física.
- [ ] Compilação integral para RP2040 e teste da comunicação.
- [ ] Arquivos da PCB, esquemático, foto do protótipo e documentação final.

Integrantes: André e Luis. RAs a preencher.
