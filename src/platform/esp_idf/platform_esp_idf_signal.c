#include "platform/platform_signal.h"

void platform_signals_catch(void){}
int platform_signal_take(void) { return 0; }
const char *platform_signal_name(const int number) { UNUSED(number); return "no signal"; }