#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "proto.h"

bool proto_parse(const char *s, cmd_t *c)
{
    c->type = CMD_NONE; c->value = 0; c->mode = 0;
    while (*s == ' ') s++;
    if (!strncmp(s, "GET", 3)) { c->type = CMD_GET; return true; }
    const char *eq = strchr(s, '=');
    if (!eq) return false;
    const char *v = eq + 1;
    if (!strncmp(s, "SP", 2))   { c->type = CMD_SP;   c->value = strtof(v, NULL); return c->value > 0.0f && c->value < 40.0f; }
    if (!strncmp(s, "BAND", 4)) { c->type = CMD_BAND; c->value = strtof(v, NULL); return c->value >= 0.5f && c->value <= 10.0f; }
    if (!strncmp(s, "DUTY", 4)) { c->type = CMD_DUTY; c->value = strtof(v, NULL); return c->value >= 0 && c->value <= 100; }
    if (!strncmp(s, "MODE", 4)) {
        c->type = CMD_MODE;
        if (!strncmp(v, "OFF", 3))  { c->mode = 0; return true; }
        if (!strncmp(v, "AUTO", 4)) { c->mode = 1; return true; }
        if (!strncmp(v, "MAN", 3))  { c->mode = 2; return true; }
    }
    return false;
}
