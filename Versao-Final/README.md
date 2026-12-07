# Umidor refrigerado V2 – firmware (RP2040 + FreeRTOS)

## Como compilar (VS Code)
1. Instale a extensão **Raspberry Pi Pico** (ela baixa o SDK e o compilador).
2. Abra esta pasta no VS Code → "Import Project"/"Configure CMake" (Pico SDK 2.x, placa **pico**).
3. Na 1ª compilação o CMake baixa sozinho o FreeRTOS-Kernel V11.1.0 (precisa de internet e git).
   Sem internet: copie o FreeRTOS-Kernel para `lib/FreeRTOS-Kernel`.
4. Compile. Segure BOOTSEL, ligue o USB e copie `build/umidor.uf2` para o Pico.

## Pinos
| Função | Pino |
|---|---|
| Bluetooth HC-06 TX/RX | GP0 (TX → RXD do HC-06), GP1 (RX ← TXD) |
| NTC (ADC0) | GP26 |
| DHT11 | GP22 |
| Gate do IRLZ44N (PWM 1 kHz) | GP20 |

## Tarefas FreeRTOS (maior número = maior prioridade)
- `control` (3): histerese liga em SP+banda, desliga em SP; desliga se o sensor falhar ou ficar 1,5 s sem leitura.
- `sensors` (2): NTC 16 amostras + filtro exponencial a cada 0,25 s; DHT11 a cada 2,5 s. Envia por fila (tamanho 1).
- `bluetooth` (1): recebe comandos e envia telemetria 4 Hz (Bluetooth e USB).

## Protocolo (9600 8N1)
Placa → PC: `$T,ntc,dhtT,dhtH,peltier,sp,modo,duty,uptime,flags`
PC → placa: `SP=18.0`, `BAND=2.0`, `MODE=OFF|AUTO|MAN`, `DUTY=0..100`, `GET`
Abra `umidor_painel.html` no Chrome/Edge e conecte na porta COM do HC-06 (ou no USB).

Ajuste `NTC_BETA` em `src/config.h` se o seu NTC não for beta 3950.
