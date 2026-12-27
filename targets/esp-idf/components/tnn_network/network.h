#ifndef NETWORK_H
#define NETWORK_H

#include "sdkconfig.h"

#include "base/base.h"

#if CONFIG_ETH_USE_OPENETH
#define NETWORK_BROKER_IP "10.0.2.2"
#elif __has_include("network_config.h")
#include "network_config.h"
#else
#error "no network_config.h: copy network_config.example.h to network_config.h and fill in your wifi credentials."
#endif

void network_use_low_power(void);

b32 network_start(void);

#endif