#ifndef PLATFORM_ESP_IDF_H
#define PLATFORM_ESP_IDF_H

#include "platform/platform_network.h"

int platform_esp_idf_fd(PlatformHandle h);
PlatformHandle platform_esp_idf_handle(int fd);
b32 platform_esp_idf_failed(void);

#endif