/* hal_time on esp_timer (64-bit microsecond counter since boot). */
#include "port/hal_time.h"

#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

uint64_t hal_time_us(void)
{
    return (uint64_t)esp_timer_get_time();
}

uint32_t hal_time_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

void hal_delay_ms(uint32_t ms)
{
    /* app_main() and the tasks run under the (already started) scheduler. */
    TickType_t ticks = pdMS_TO_TICKS(ms);

    if (ms != 0u) {
        vTaskDelay(ticks ? ticks : 1);
    }
}

void hal_delay_us(uint32_t us)
{
    esp_rom_delay_us(us);
}
