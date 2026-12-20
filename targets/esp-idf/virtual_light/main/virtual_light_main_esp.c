#include <stdio.h>
#include "sdkconfig.h"

void app_main(void)
{
    printf("%s: %s\n", CONFIG_VIRTUAL_LIGHT_ID, CONFIG_VIRTUAL_LIGHT_NAME);
}