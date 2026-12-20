#pragma once
#include <stdbool.h>

/* On-demand configuration link. The firmware starts NimBLE once, then keeps its radio quiet when disabled. */
void ble_set_enabled(bool on);
bool ble_is_enabled(void);
