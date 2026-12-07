# Geladeira de Charutos Climatizada (Raspberry Pi Pico + FreeRTOS)

Projeto Integrado Instrumentação + Microcontroladores (IMT Mauá, 2º sem/2026).
Controle liga/desliga com histerese de 0,5 °C, Peltier limitado a 70 % de PWM, sensores NTC 10k (ADC) e DHT11,
telemetria por Bluetooth (HC-05) para o painel supervisório em Python. Placa RP2040 (Pico 1). Sem IA.

## Estrutura
| Pasta/arquivo | O que é |
|---|---|
| `main.c` | 3 tarefas FreeRTOS: sensores, controle, comunicação |
| `sensores.c/.h` | Leitura do NTC (ADC) e do DHT11 |
| `logica.c/.h` | Lógica pura (NTC→°C, histerese, comandos) |
| `FreeRTOSConfig.h` | Configuração do FreeRTOS (SMP, 2 núcleos) |
| `FreeRTOS-Kernel/` | Cópia do FreeRTOS (usada se não houver `C:\FreeRTOS-Kernel`) |
| `hardware/pcb/` | PCB face única (KiCad), cobre espelhado 1:1, lista de componentes |
| `docs/fluxogramas/` | Fluxogramas ABNT |
| `tools/teste_logica.c` | Teste da lógica no PC (gcc) |

## Como compilar no VS Code

Após clonar o repositório, execute `git submodule update --init V2/FreeRTOS-Kernel` na raiz se o submódulo ainda não tiver sido baixado.

1. Instale o VS Code e a extensão **Raspberry Pi Pico** (SDK 2.3.1).
2. `File > Open Folder` e escolha esta pasta. Clique em **Trust** (Confiar).
3. Aguarde a extensão configurar o CMake (barra azul embaixo).
4. Clique em **Compile** (barra de status). O resultado é `build/geladeira_charutos.uf2`.

## Gravar no Pico
Peltier e potência desconectados na primeira vez. Segure BOOTSEL, conecte o USB, solte, e copie o `.uf2` para a unidade `RPI-RP2`.

## Pinos
| Função | Pino |
|---|---|
| NTC 10k (divisor com NTC no 3V3) | GP26 (ADC0) |
| DHT11 | GP16 |
| PWM do Peltier | GP20 (protótipo) / **GP15 na PCB** |
| Bluetooth HC-05 | GP0 (TX) / GP1 (RX), 9600 baud |

> A PCB usa **GP15** para o PWM. Para compilar para a PCB, em `main.c` defina `PELTIER_PWM_PIN` como 15
> (ou adicione `target_compile_definitions(geladeira_charutos PRIVATE PELTIER_PWM_PIN=15)` no `CMakeLists.txt`).
> Com LM358 no gate, reduza `PWM_FREQ_HZ` (ex.: 1000.0f).

## Protocolo (Bluetooth)
- Telemetria a cada 1 s: `T_DHT:..,H_DHT:..,T_NTC:..,SP:..,PWM:..,MODO:AUTO|MANUAL`
- Comandos: `SET:x` (setpoint 5–30 °C, volta ao automático) e `MAN:x` (PWM manual, máx. 70 %).

## Proteções
PWM = 0 se não houver sensor válido e recente (≤ 6 s) ou se a temperatura ≤ 4 °C. Hooks de falha de memória e estouro de pilha desligam o PWM.

## Pendente
Confirmar o Beta do NTC (3950 típico), calibrar NTC × DHT11 e validar em bancada.

## Painel supervisório (gráficos em tempo real)

Pasta `painel/`. Requer Python 3 com tkinter (já vem no instalador do python.org).

```
cd painel
pip install -r requirements.txt
python painel.py          # escolha a porta COM do HC-05 e clique em Conectar
python painel.py --sim    # modo simulação, sem hardware
```

- Gráficos: temperatura NTC/DHT11 + linha do setpoint, umidade, PWM do Peltier; faixas azuis = Peltier ligado.
- Campo de setpoint (5–30 °C) envia `SET:x`; slider manual envia `MAN:x` (0–70 %).
- Mostra a taxa de variação da temperatura no último minuto (°C/min), útil para ver a queda ao ligar o Peltier.
- Opção "Gravar CSV" e "Salvar PNG" para o relatório.
- `python teste_nucleo.py` testa parser e simulador sem janela.

## Calibração do NTC

A telemetria agora inclui `RAW` (ADC), `RNTC` (resistência em Ω) e `R0` (R0 em uso). Comandos novos: `CAL:x` (x = temperatura real no local do NTC; o firmware recalcula o R0) e `R0:x` (define o R0 direto).

1. Desligue o Peltier (MAN:0) e deixe o NTC e o DHT11 juntos, no ar da sala, ~10 min.
2. Meça a temperatura real com um termômetro de referência (ou use o DHT11 como aproximação).
3. No painel, clique em **Calibrar NTC (1 ponto)** e informe a temperatura real.
4. Para guardar de forma permanente, copie o `R0` mostrado (CSV ou terminal serial) para `R0_NTC` em `logica.h` e recompile. Sem isso, a calibração se perde ao reiniciar o Pico.
5. Confira: com o Peltier desligado, NTC e DHT11 devem ficar a ~1–2 °C um do outro.
