#pragma once
#include <stdbool.h>
/* Controle liga/desliga com histerese.
   Liga quando T >= SP + banda; desliga quando T <= SP.  Ex.: SP=18, banda=2 -> liga em 20, desliga em 18. */
typedef struct { float setpoint; float band; bool on; } hyst_t;
void hyst_reset(hyst_t *h, float temp);          /* ao ativar o automatico */
bool hyst_update(hyst_t *h, float temp);         /* retorna o novo estado (true = ligado) */
