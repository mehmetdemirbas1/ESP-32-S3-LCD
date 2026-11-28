/* Application settings: what is shown, display layer layout, tasks. */
#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include "port/osal.h"

/* --- What the UI task shows ------------------------------------------------ */

#define APP_SCREEN_TEST_PATTERN 0 /* wiring check: colour cycle + 32 bars (bringup/display_test.h) */
#define APP_SCREEN_LAYER_DEMO   1 /* background image + moving box (bringup/layer_demo.h) */
#define APP_SCREEN_GAUGE_DEMO   2 /* LVGL: needles and text over the background (bringup/gauge_demo.h) */
#define APP_SCREEN_CLUSTER      3 /* the instrument cluster (ui/cluster_screen.h) */

/* Overridable from the build: cmake -DAPP_SCREEN=0 (CMake cache, src/app/CMakeLists.txt). */
#ifndef APP_SCREEN
#define APP_SCREEN APP_SCREEN_CLUSTER
#endif

/* --- Display layers (doc/display_layers.md) ------------------------------ */

#define APP_LAYER_BACKGROUND 0u /* full-screen image read from Flash */
#define APP_LAYER_UI         1u /* 8-bit window in RAM, drawn at run time */

/*
 * UI window inside the 1024x600 active area. width * height bytes must fit
 * in board_t.framebuffer (384 KB on the Nucleo port): 1024 * 384 = 393216,
 * the full width below the car of the cluster layout
 * (tools/make_cluster_background.py, assets/cluster_layout.h).
 */
#define APP_UI_WINDOW_X      0u
#define APP_UI_WINDOW_Y      216u
#define APP_UI_WINDOW_WIDTH  1024u
#define APP_UI_WINDOW_HEIGHT 384u

/*
 * How the UI layer lets the background through:
 *   COLOR_KEY  L8, 255 colours, a pixel is either opaque or transparent
 *   AL44       16 colours, 16 alpha levels per pixel
 */
#define APP_UI_TRANSPARENCY_COLOR_KEY 0
#define APP_UI_TRANSPARENCY_AL44      1

#define APP_UI_TRANSPARENCY APP_UI_TRANSPARENCY_COLOR_KEY

/* --- CAN (doc/can.md) ----------------------------------------------------- */

/*
 * Where frames come from. The bus is only ever listened to.
 *   BOARD   board_t.can: the bxCAN controller on the target; in the PC
 *           simulator a candump log file (SIM_CAN_REPLAY, doc/simulator.md)
 *   SIM     frame generator: a drive cycle encoded with the vehicle table
 *   REPLAY  a candump log built into Flash (APP_CAN_REPLAY_LOG, CMake)
 */
#define APP_CAN_SOURCE_BOARD  0
#define APP_CAN_SOURCE_SIM    1
#define APP_CAN_SOURCE_REPLAY 2

#ifndef APP_CAN_SOURCE
#define APP_CAN_SOURCE APP_CAN_SOURCE_SIM
#endif

/*
 * Vehicle table (src/app/vehicles/vehicles.h): g_vehicle_demo goes with the
 * frame generator, g_vehicle_fiat_egea with the car and its logs.
 */
#define APP_VEHICLE g_vehicle_demo

/* Bus bit rate; 0 = the one the vehicle table names. */
#define APP_CAN_BITRATE 0u

/* Frame generator: every message of the table once per period. */
#define APP_CAN_SIM_PERIOD_MS 100u

/*
 * 1: every received frame also goes to the console as a candump line, for
 * tools/can_record.py. At 500 kbit/s a busy bus needs a faster console
 * than 115200 baud (APP_CONSOLE_BAUDRATE, doc/can.md).
 */
#ifndef APP_CAN_LOG
#define APP_CAN_LOG 0
#endif
#define APP_CAN_LOG_IFACE        "can0"
#define APP_CAN_LOG_QUEUE_LENGTH 64u

/* --- Console --------------------------------------------------------------- */

#ifndef APP_CONSOLE_BAUDRATE
#define APP_CONSOLE_BAUDRATE 115200u
#endif

/* --- Tasks (doc/rtos.md) -------------------------------------------------- */

#define APP_UI_TASK_STACK_BYTES      12288u /* LVGL rendering nests deeply */
#define APP_UI_TASK_PRIO             OSAL_PRIO_NORMAL

#define APP_CAN_RX_TASK_STACK_BYTES  1536u
#define APP_CAN_RX_TASK_PRIO         OSAL_PRIO_HIGH

#define APP_CAN_LOG_TASK_STACK_BYTES 1024u
#define APP_CAN_LOG_TASK_PRIO        OSAL_PRIO_LOW

#define APP_MONITOR_TASK_STACK_BYTES 2048u
#define APP_MONITOR_TASK_PRIO        OSAL_PRIO_LOW
#define APP_MONITOR_PERIOD_MS        5000u

#endif /* APP_CONFIG_H */
