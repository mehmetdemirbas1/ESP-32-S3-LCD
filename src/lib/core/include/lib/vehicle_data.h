/*
 * Latest known vehicle state, independent of any car model.
 *
 * The CAN side (can_decode) writes values as frames arrive; the UI reads
 * them. Every value carries its arrival time: a signal that has not been
 * refreshed within its timeout reads as stale, so the UI never shows an old
 * value as if it were current.
 *
 * Safe to call from any task (short critical sections), not from interrupts.
 */
#ifndef LIB_VEHICLE_DATA_H
#define LIB_VEHICLE_DATA_H

#include <stdbool.h>
#include <stdint.h>

#include "port/status.h"

/* Car-independent signal catalogue. A vehicle table maps CAN bits onto these. */
typedef enum {
    VEHICLE_SPEED = 0,        /* km/h */
    VEHICLE_ENGINE_RPM,       /* 1/min */
    VEHICLE_COOLANT_TEMP,     /* deg C */
    VEHICLE_FUEL_LEVEL,       /* % of tank */
    VEHICLE_GEAR,             /* 0 = neutral, -1 = reverse, 1.. forward */
    VEHICLE_ODOMETER,         /* km */
    VEHICLE_OUTSIDE_TEMP,     /* deg C */
    VEHICLE_BATTERY_VOLTAGE,  /* V */
    VEHICLE_OIL_TEMP,         /* deg C */
    VEHICLE_FUEL_CONSUMPTION, /* L/100 km, instantaneous */
    VEHICLE_FUEL_CONSUMPTION_AVG, /* L/100 km, trip average */
    VEHICLE_RANGE,            /* km left on the fuel in the tank */
    VEHICLE_TRIP_A,           /* km */
    VEHICLE_TRIP_B,           /* km */
    VEHICLE_TIME_OF_DAY,      /* minutes since midnight (car clock) */
    /* On/off signals: 0 = off, 1 = on */
    VEHICLE_TURN_LEFT,
    VEHICLE_TURN_RIGHT,
    VEHICLE_LOW_BEAM,
    VEHICLE_HIGH_BEAM,
    VEHICLE_FOG_LIGHT,
    VEHICLE_CRUISE_ACTIVE,
    VEHICLE_PARKING_BRAKE,
    VEHICLE_DOOR_OPEN,        /* any door */
    VEHICLE_SEATBELT_UNFASTENED,
    VEHICLE_WARN_OIL_PRESSURE,
    VEHICLE_WARN_BATTERY,
    VEHICLE_WARN_ENGINE,      /* check engine / MIL */
    VEHICLE_WARN_GLOW_PLUG,   /* diesel pre-heat */
    VEHICLE_WARN_ABS,
    VEHICLE_WARN_AIRBAG,
    VEHICLE_SIGNAL_COUNT
} vehicle_signal_t;

/* Forgets every value (start-up). */
void vehicle_data_init(void);

/* Stores a fresh value; it goes stale timeout_ms later (0 = never). */
void vehicle_data_set(vehicle_signal_t signal, float value, uint32_t timeout_ms);

/* Marks a signal as not available (e.g. the car reported "invalid"). */
void vehicle_data_invalidate(vehicle_signal_t signal);

/*
 * STATUS_OK          fresh value in *value
 * STATUS_TIMEOUT     stale: *value holds the last value received
 * STATUS_NOT_READY   never received, or invalidated (*value untouched)
 * STATUS_INVALID_ARG unknown signal or NULL
 */
status_t vehicle_data_get(vehicle_signal_t signal, float *value);

/* Milliseconds since the last update (UINT32_MAX when never received). */
uint32_t vehicle_data_age_ms(vehicle_signal_t signal);

/* For logs and the simulator; "?" for an unknown signal. */
const char *vehicle_signal_name(vehicle_signal_t signal);
const char *vehicle_signal_unit(vehicle_signal_t signal);

#endif /* LIB_VEHICLE_DATA_H */
