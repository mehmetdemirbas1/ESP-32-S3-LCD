#include "lib/vehicle_data.h"

#include <stddef.h>

#include "port/hal_time.h"
#include "port/osal.h"

typedef struct {
    float    value;
    uint32_t updated_ms;
    uint32_t timeout_ms;
    bool     valid;
} slot_t;

typedef struct {
    const char *name;
    const char *unit;
} signal_info_t;

static const signal_info_t s_info[VEHICLE_SIGNAL_COUNT] = {
    [VEHICLE_SPEED]               = { "speed",          "km/h" },
    [VEHICLE_ENGINE_RPM]          = { "engine_rpm",     "1/min" },
    [VEHICLE_COOLANT_TEMP]        = { "coolant_temp",   "C" },
    [VEHICLE_FUEL_LEVEL]          = { "fuel_level",     "%" },
    [VEHICLE_GEAR]                = { "gear",           "" },
    [VEHICLE_ODOMETER]            = { "odometer",       "km" },
    [VEHICLE_OUTSIDE_TEMP]        = { "outside_temp",   "C" },
    [VEHICLE_BATTERY_VOLTAGE]     = { "battery_voltage", "V" },
    [VEHICLE_OIL_TEMP]            = { "oil_temp",       "C" },
    [VEHICLE_FUEL_CONSUMPTION]    = { "fuel_consumption", "L/100km" },
    [VEHICLE_FUEL_CONSUMPTION_AVG] = { "fuel_consumption_avg", "L/100km" },
    [VEHICLE_RANGE]               = { "range",          "km" },
    [VEHICLE_TRIP_A]              = { "trip_a",         "km" },
    [VEHICLE_TRIP_B]              = { "trip_b",         "km" },
    [VEHICLE_TIME_OF_DAY]         = { "time_of_day",    "min" },
    [VEHICLE_TURN_LEFT]           = { "turn_left",      "" },
    [VEHICLE_TURN_RIGHT]          = { "turn_right",     "" },
    [VEHICLE_LOW_BEAM]            = { "low_beam",       "" },
    [VEHICLE_HIGH_BEAM]           = { "high_beam",      "" },
    [VEHICLE_FOG_LIGHT]           = { "fog_light",      "" },
    [VEHICLE_CRUISE_ACTIVE]       = { "cruise_active",  "" },
    [VEHICLE_PARKING_BRAKE]       = { "parking_brake",  "" },
    [VEHICLE_DOOR_OPEN]           = { "door_open",      "" },
    [VEHICLE_SEATBELT_UNFASTENED] = { "seatbelt",       "" },
    [VEHICLE_WARN_OIL_PRESSURE]   = { "warn_oil",       "" },
    [VEHICLE_WARN_BATTERY]        = { "warn_battery",   "" },
    [VEHICLE_WARN_ENGINE]         = { "warn_engine",    "" },
    [VEHICLE_WARN_GLOW_PLUG]      = { "warn_glow_plug", "" },
    [VEHICLE_WARN_ABS]            = { "warn_abs",       "" },
    [VEHICLE_WARN_AIRBAG]         = { "warn_airbag",    "" },
};

static slot_t s_slots[VEHICLE_SIGNAL_COUNT];

static bool known(vehicle_signal_t signal)
{
    return (unsigned)signal < (unsigned)VEHICLE_SIGNAL_COUNT;
}

void vehicle_data_init(void)
{
    osal_critical_enter();
    for (size_t i = 0; i < (size_t)VEHICLE_SIGNAL_COUNT; i++) {
        s_slots[i].valid = false;
    }
    osal_critical_exit();
}

void vehicle_data_set(vehicle_signal_t signal, float value, uint32_t timeout_ms)
{
    uint32_t now = hal_time_ms();

    if (!known(signal)) {
        return;
    }
    osal_critical_enter();
    s_slots[signal].value = value;
    s_slots[signal].updated_ms = now;
    s_slots[signal].timeout_ms = timeout_ms;
    s_slots[signal].valid = true;
    osal_critical_exit();
}

void vehicle_data_invalidate(vehicle_signal_t signal)
{
    if (!known(signal)) {
        return;
    }
    osal_critical_enter();
    s_slots[signal].valid = false;
    osal_critical_exit();
}

status_t vehicle_data_get(vehicle_signal_t signal, float *value)
{
    uint32_t now = hal_time_ms();
    slot_t   slot;

    if (!known(signal) || value == NULL) {
        return STATUS_INVALID_ARG;
    }
    osal_critical_enter();
    slot = s_slots[signal];
    osal_critical_exit();

    if (!slot.valid) {
        return STATUS_NOT_READY;
    }
    *value = slot.value;
    if (slot.timeout_ms != 0u && (now - slot.updated_ms) > slot.timeout_ms) {
        return STATUS_TIMEOUT;
    }
    return STATUS_OK;
}

uint32_t vehicle_data_age_ms(vehicle_signal_t signal)
{
    uint32_t now = hal_time_ms();
    uint32_t updated;
    bool     valid;

    if (!known(signal)) {
        return UINT32_MAX;
    }
    osal_critical_enter();
    updated = s_slots[signal].updated_ms;
    valid = s_slots[signal].valid;
    osal_critical_exit();
    return valid ? (now - updated) : UINT32_MAX;
}

const char *vehicle_signal_name(vehicle_signal_t signal)
{
    return known(signal) ? s_info[signal].name : "?";
}

const char *vehicle_signal_unit(vehicle_signal_t signal)
{
    return known(signal) ? s_info[signal].unit : "?";
}
