/*
 * Vehicle tables: which CAN bits carry which vehicle signal (lib/can_decode.h).
 * One file per car; the active one is chosen with APP_VEHICLE (app_config.h).
 */
#ifndef APP_VEHICLES_H
#define APP_VEHICLES_H

#include "lib/can_decode.h"

/*
 * Made-up layout covering every signal of the catalogue, both byte orders
 * and an extended ID. For the simulator and the bench (APP_CAN_SOURCE_SIM);
 * it matches no real car.
 */
extern const vehicle_def_t g_vehicle_demo;

/*
 * Fiat Egea 1.3 Multijet 2022, C-CAN at the instrument cluster connector.
 * Empty until the messages are found (doc/vehicle_fiat_egea.md, Faz 11).
 */
extern const vehicle_def_t g_vehicle_fiat_egea;

#endif /* APP_VEHICLES_H */
