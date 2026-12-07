#pragma once
#include <stdbool.h>
/* Protocolo texto, uma linha por mensagem, terminada em \n  (9600 8N1).
   Placa -> PC :  $T,ntc,dhtT,dhtH,peltier,setpoint,modo,duty,uptime_s,flags
                  modo: 0=OFF 1=AUTO 2=MANUAL ; flags: bit0=NTC ok, bit1=DHT ok, bit2=banda*10 (nao usado)
                  $A,OK / $A,ERR            (resposta a comando)
   PC -> Placa  :  SP=18.0   MODE=OFF|AUTO|MAN   BAND=2.0   DUTY=0..100 (manual)   GET            */
typedef enum { CMD_NONE, CMD_SP, CMD_MODE, CMD_BAND, CMD_DUTY, CMD_GET } cmd_type_t;
typedef struct { cmd_type_t type; float value; int mode; } cmd_t;
bool proto_parse(const char *line, cmd_t *out);
