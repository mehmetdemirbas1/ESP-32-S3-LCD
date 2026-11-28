/* Compiler attributes, hidden behind macros so that every port's compiler accepts the code. */
#ifndef PORT_ATTR_H
#define PORT_ATTR_H

/*
 * ATTR_LARGE_RAM: for big buffers that do not need the fastest memory
 * (memory pools, draw buffers, lookup tables). A port whose linker script
 * has a ".large_ram" section (a slower / larger RAM area) defines
 * PORT_HAS_LARGE_RAM_SECTION. On the ESP32-S3 these buffers stay in internal
 * SRAM: the only larger memory there is PSRAM, which is too slow for LVGL's
 * pool and draw buffer (large buffers that may live in PSRAM are allocated by
 * the port, e.g. board_t.framebuffer).
 *
 * The memory is NOT zeroed at start-up and cannot have an initialiser:
 * the owner must fill it before use.
 */
#if defined(__GNUC__) && defined(PORT_HAS_LARGE_RAM_SECTION)
#define ATTR_LARGE_RAM __attribute__((section(".large_ram")))
#else
#define ATTR_LARGE_RAM
#endif

/*
 * ATTR_PRINTF(format_index, first_arg_index): lets the compiler check a
 * printf-style call against its format string (1-based parameter numbers).
 */
#if defined(__GNUC__)
#define ATTR_PRINTF(format_index, first_arg_index) \
    __attribute__((format(printf, format_index, first_arg_index)))
#else
#define ATTR_PRINTF(format_index, first_arg_index)
#endif

#endif /* PORT_ATTR_H */
