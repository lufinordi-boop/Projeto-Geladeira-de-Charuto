#include "control.h"
void hyst_reset(hyst_t *h, float temp) { h->on = (temp > h->setpoint); }
bool hyst_update(hyst_t *h, float temp)
{
    if (!h->on && temp >= h->setpoint + h->band) h->on = true;
    else if (h->on && temp <= h->setpoint)       h->on = false;
    return h->on;
}
