#include <esp_netif.h>

#include "test.h"

internal const TestCase test_cases[] = {
    TEST_LIST_PURE(TEST_CASE)
    TEST_LIST_PLATFORM(TEST_CASE)
};

void app_main(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    test_run(test_cases, (u32)ARRAY_COUNT(test_cases));
}