/*
 * Fiat Egea 1.3 Multijet 2022 (Fiat Tipo 356), C-CAN, 500 kbit/s, tapped at
 * the instrument cluster connector.
 *
 * No public message table exists for this car (doc/vehicle_fiat_egea.md).
 * Signals are added here as they are found in recorded drives (Faz 11),
 * each with the log it was confirmed in. Until then the table is empty:
 * frames are received and logged, nothing is decoded.
 */
#include "vehicles/vehicles.h"

#include <stddef.h>

const vehicle_def_t g_vehicle_fiat_egea = {
    .name         = "Fiat Egea 2022 C-CAN",
    .bitrate      = 500000u,
    .signals      = NULL,
    .signal_count = 0,
};
