# Lista de materiais

A lista reúne itens documentados nas montagens e no projeto de correção. As quantidades se referem aos componentes individuais indicados no esquema ou no artigo.

## V1 e V2 — componentes documentados

| Componente | Quantidade | Aplicação |
| --- | ---: | --- |
| Raspberry Pi Pico (RP2040) | 1 | Aquisição, controle e comunicação |
| Termistor NTC de 10 kΩ | 1 | Medição de temperatura |
| DHT11 | 1 | Medição de temperatura e umidade |
| Módulo Bluetooth serial | 1 | Comunicação com o painel |
| Pastilha Peltier de 12 V, 6 A nominais | 1 | Refrigeração |
| Dissipador, ventoinha e caixa de isopor | 1 conjunto | Dissipação e isolamento |
| LM358N e IRFZ34N | 1 de cada | Amplificação do comando e chaveamento no lado negativo da pastilha |
| Resistores de 10 kΩ, 22 kΩ, 1 kΩ e 100 kΩ | 2, 1, 1 e 1 | Valores da etapa de acionamento da V2 |
| Capacitor cerâmico de 100 nF | 1 | Desacoplamento do LM358N no esquema da V2 |
| PCB, fiação e conectores | Conforme a montagem | Interligações |

Para os valores e conexões da PCB de cada montagem, consulte os [esquemas e fotos](imagens/README.md).

## V3 — materiais previstos na proposta teórica

| Componente | Quantidade | Aplicação |
| --- | ---: | --- |
| Raspberry Pi Pico (RP2040) e soquetes | 1 conjunto | Leitura e controle |
| Módulo Bluetooth serial (HC-06 previsto) | 1 | Telemetria |
| DHT11 e NTC de 10 kΩ | 1 de cada | Temperatura e umidade |
| MOSFET de canal N com dissipador | 1 conjunto | Chave da pastilha. Seleção final condicionada à baixa RDS(on) especificada à tensão efetiva de gate do Pico, de até 3,3 V |
| Resistores de 100 Ω e 10 kΩ | 1 e 2 | Resistor de gate, pull-down e divisor do NTC |
| Capacitores de 100 nF e 1000 µF / 25 V | 1 de cada | Filtro do ADC e reserva na linha de 12 V |
| Diodos Schottky 1N5822 e 1N5819 | 1 de cada | Proteção prevista nos ramos da pastilha e da ventoinha |
| Pastilha de 12 V e 6 A nominais, dissipador e ventoinha de 12 V | 1 conjunto | Refrigeração |
| Fonte de 12 V | 1 | Dimensionamento pela corrente total das cargas |
| Placa universal de fenolite 10 × 10 cm e fios de 1,5 mm² e 0,3 mm² | Conforme o layout | Montagem e ligações |

O esquema preliminar cita o IRLZ44N. A especificação de resistência máxima publicada para esse componente é dada acima de 3,3 V. A V3 permanece em nível de projeto.
