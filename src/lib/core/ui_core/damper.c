#include "lib/damper.h"

#include <stddef.h>

void damper_init(damper_t *d, uint32_t tau_ms)
{
    d->value = 0.0f;
    d->tau_ms = tau_ms;
    d->primed = false;
}

void damper_reset(damper_t *d, float value)
{
    d->value = value;
    d->primed = true;
}

float damper_update(damper_t *d, float target, uint32_t dt_ms)
{
    if (!d->primed || d->tau_ms == 0u) {
        d->value = target;
        d->primed = true;
        return d->value;
    }
    /*
     * Exact step would be 1 - exp(-dt / tau); dt / (tau + dt) has the same
     * slope for small steps, never overshoots and needs no math library.
     */
    d->value += (target - d->value) * ((float)dt_ms / (float)(d->tau_ms + dt_ms));
    return d->value;
}
