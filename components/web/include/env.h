/* SPDX-License-Identifier: MIT
   User-drawn room for the 3D sandbox. Pure C + cJSON so it is tested on the host. */
#pragma once
#include <stddef.h>

#define ENV_MAX_BYTES   6144
#define ENV_MAX_OBJECTS 32

/* Returns a newly allocated JSON string holding only the known, range-checked
   fields, or NULL when the input is invalid. The caller frees it. */
char *env_sanitise(const char *json);

/* False when brackets nest too deep. cJSON recurses once per level, so this is
   checked before parsing anything received from the network. */
int json_shallow(const char *json);
