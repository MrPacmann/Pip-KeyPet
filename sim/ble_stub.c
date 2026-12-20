#include "ble_control.h"

static bool enabled;
void ble_set_enabled(bool on) { enabled = on; }
bool ble_is_enabled(void) { return enabled; }
