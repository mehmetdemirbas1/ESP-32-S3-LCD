/*
 * Demo vehicle: a made-up message layout, NOT a real car. It exists so the
 * whole chain (CAN source -> decoder -> vehicle_data -> UI) can run in the
 * simulator and on the bench with the frame generator (lib/can_source.h).
 *
 *   0x0C0  engine     rpm (Motorola), coolant, glow plug / oil / engine lamps, oil temp
 *   0x0D0  speed      speed (Intel), gear (signed)
 *   0x2A0  body       lights, blinkers, doors, parking brake, seatbelt, lamps, cruise
 *   0x3B0  cluster    fuel, outside temperature, battery voltage
 *   0x3C0  trip computer: consumption, average, range
 *   0x3D0  clock      time of day
 *   0x18FF0010 (29-bit) odometer; 0x18FF0011 (29-bit) trip A, trip B
 */
#include "vehicles/vehicles.h"

#define FAST_MS  300u   /* frames sent every 100 ms */
#define SLOW_MS  3000u  /* frames sent every second */

#define BIT(sig, frame, bit) \
    { .signal = (sig), .id = (frame), .start_bit = (bit), .length = 1, \
      .byte_order = CAN_BYTE_ORDER_INTEL, .scale = 1.0f, .timeout_ms = FAST_MS }

static const can_signal_def_t s_signals[] = {
    /* 0x0C0 engine */
    { .signal = VEHICLE_ENGINE_RPM, .id = 0x0C0, .start_bit = 7, .length = 16,
      .byte_order = CAN_BYTE_ORDER_MOTOROLA, .scale = 0.25f, .timeout_ms = FAST_MS,
      .has_invalid = true, .invalid_raw = 0xFFFF },
    { .signal = VEHICLE_COOLANT_TEMP, .id = 0x0C0, .start_bit = 16, .length = 8,
      .byte_order = CAN_BYTE_ORDER_INTEL, .scale = 1.0f, .offset = -40.0f,
      .timeout_ms = FAST_MS, .has_invalid = true, .invalid_raw = 0xFF },
    BIT(VEHICLE_WARN_GLOW_PLUG, 0x0C0, 24),
    BIT(VEHICLE_WARN_OIL_PRESSURE, 0x0C0, 25),
    BIT(VEHICLE_WARN_ENGINE, 0x0C0, 26),
    { .signal = VEHICLE_OIL_TEMP, .id = 0x0C0, .start_bit = 32, .length = 8,
      .byte_order = CAN_BYTE_ORDER_INTEL, .scale = 1.0f, .offset = -40.0f,
      .timeout_ms = FAST_MS, .has_invalid = true, .invalid_raw = 0xFF },

    /* 0x0D0 speed */
    { .signal = VEHICLE_SPEED, .id = 0x0D0, .start_bit = 0, .length = 16,
      .byte_order = CAN_BYTE_ORDER_INTEL, .scale = 0.01f, .timeout_ms = FAST_MS },
    { .signal = VEHICLE_GEAR, .id = 0x0D0, .start_bit = 16, .length = 4,
      .byte_order = CAN_BYTE_ORDER_INTEL, .is_signed = true, .scale = 1.0f,
      .timeout_ms = FAST_MS },

    /* 0x2A0 body */
    BIT(VEHICLE_LOW_BEAM, 0x2A0, 0),
    BIT(VEHICLE_HIGH_BEAM, 0x2A0, 1),
    BIT(VEHICLE_TURN_LEFT, 0x2A0, 2),
    BIT(VEHICLE_TURN_RIGHT, 0x2A0, 3),
    BIT(VEHICLE_FOG_LIGHT, 0x2A0, 4),
    BIT(VEHICLE_CRUISE_ACTIVE, 0x2A0, 5),
    BIT(VEHICLE_DOOR_OPEN, 0x2A0, 8),
    BIT(VEHICLE_PARKING_BRAKE, 0x2A0, 9),
    BIT(VEHICLE_SEATBELT_UNFASTENED, 0x2A0, 10),
    BIT(VEHICLE_WARN_BATTERY, 0x2A0, 16),
    BIT(VEHICLE_WARN_ABS, 0x2A0, 17),
    BIT(VEHICLE_WARN_AIRBAG, 0x2A0, 18),

    /* 0x3B0 cluster */
    { .signal = VEHICLE_FUEL_LEVEL, .id = 0x3B0, .start_bit = 0, .length = 8,
      .byte_order = CAN_BYTE_ORDER_INTEL, .scale = 0.5f, .timeout_ms = SLOW_MS },
    { .signal = VEHICLE_OUTSIDE_TEMP, .id = 0x3B0, .start_bit = 15, .length = 8,
      .byte_order = CAN_BYTE_ORDER_MOTOROLA, .is_signed = true, .scale = 0.5f,
      .timeout_ms = SLOW_MS },
    { .signal = VEHICLE_BATTERY_VOLTAGE, .id = 0x3B0, .start_bit = 16, .length = 8,
      .byte_order = CAN_BYTE_ORDER_INTEL, .scale = 0.1f, .timeout_ms = SLOW_MS },

    /* 0x3C0 trip computer */
    { .signal = VEHICLE_FUEL_CONSUMPTION, .id = 0x3C0, .start_bit = 0, .length = 10,
      .byte_order = CAN_BYTE_ORDER_INTEL, .scale = 0.1f, .timeout_ms = SLOW_MS },
    { .signal = VEHICLE_FUEL_CONSUMPTION_AVG, .id = 0x3C0, .start_bit = 10, .length = 10,
      .byte_order = CAN_BYTE_ORDER_INTEL, .scale = 0.1f, .timeout_ms = SLOW_MS },
    { .signal = VEHICLE_RANGE, .id = 0x3C0, .start_bit = 20, .length = 12,
      .byte_order = CAN_BYTE_ORDER_INTEL, .scale = 1.0f, .timeout_ms = SLOW_MS },

    /* 0x3D0 clock */
    { .signal = VEHICLE_TIME_OF_DAY, .id = 0x3D0, .start_bit = 0, .length = 11,
      .byte_order = CAN_BYTE_ORDER_INTEL, .scale = 1.0f, .timeout_ms = SLOW_MS },

    /* 0x18FF0010 odometer, 0x18FF0011 trips; 29-bit identifiers */
    { .signal = VEHICLE_ODOMETER, .id = 0x18FF0010, .extended = true, .start_bit = 0,
      .length = 24, .byte_order = CAN_BYTE_ORDER_INTEL, .scale = 0.1f, .timeout_ms = SLOW_MS },
    { .signal = VEHICLE_TRIP_A, .id = 0x18FF0011, .extended = true, .start_bit = 0,
      .length = 24, .byte_order = CAN_BYTE_ORDER_INTEL, .scale = 0.1f, .timeout_ms = SLOW_MS },
    { .signal = VEHICLE_TRIP_B, .id = 0x18FF0011, .extended = true, .start_bit = 24,
      .length = 24, .byte_order = CAN_BYTE_ORDER_INTEL, .scale = 0.1f, .timeout_ms = SLOW_MS },
};

const vehicle_def_t g_vehicle_demo = {
    .name         = "demo (not a real car)",
    .bitrate      = 500000u,
    .signals      = s_signals,
    .signal_count = sizeof(s_signals) / sizeof(s_signals[0]),
};
