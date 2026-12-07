#include <math.h>
#include "ntc.h"
#include "config.h"

float ntc_celsius_from_raw(float raw, bool *ok)
{
    /* raw muito perto de 0 ou 4095 = NTC em curto ou desconectado */
    if (raw < 20.0f || raw > 4075.0f) { *ok = false; return 0.0f; }
    float r_ntc = NTC_R_FIXED * raw / (4095.0f - raw);          /* divisor de tensao */
    float inv_t = 1.0f / 298.15f + logf(r_ntc / NTC_R0) / NTC_BETA; /* equacao beta */
    float t = 1.0f / inv_t - 273.15f;
    *ok = (t > TEMP_MIN_VALID && t < TEMP_MAX_VALID);
    return t;
}
