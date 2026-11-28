/* Monotonic time and blocking delays. One implementation per port. */
#ifndef DRIVER_HAL_TIME_H
#define DRIVER_HAL_TIME_H

#include <stdint.h>

uint32_t hal_time_ms(void);   /* wraps after ~49 days; compare with subtraction */
uint64_t hal_time_us(void);
void     hal_delay_ms(uint32_t ms);
void     hal_delay_us(uint32_t us); /* busy-wait */

#endif /* DRIVER_HAL_TIME_H */
