/*
 * Needle damping: a first-order low-pass that follows a target value with a
 * time constant, independent of how often it is updated. CAN values arrive
 * in steps (every 20..100 ms); the damper turns them into smooth motion at
 * the display frame rate and hides single-frame jitter.
 *
 * After one time constant the shown value has covered ~63 % of a step,
 * after three ~95 %.
 */
#ifndef LIB_DAMPER_H
#define LIB_DAMPER_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float    value;
    uint32_t tau_ms;  /* time constant; 0 = no damping */
    bool     primed;  /* false until the first update: then it jumps to the target */
} damper_t;

void  damper_init(damper_t *d, uint32_t tau_ms);
/* Restarts from `value` (e.g. the needle's rest position). */
void  damper_reset(damper_t *d, float value);
/* Moves towards `target` by dt_ms worth of time; returns the new value. */
float damper_update(damper_t *d, float target, uint32_t dt_ms);

#endif /* LIB_DAMPER_H */
