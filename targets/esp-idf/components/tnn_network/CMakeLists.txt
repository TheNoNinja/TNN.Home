if (CONFIG_ETH_USE_OPENETH)
    set(network network_ethernet.c)
else()
    set(network network_wifi.c)
endif()

idf_component_register(SRCS ${network} INCLUDE_DIRS . REQUIRES tnn_core PRIV_REQUIRES esp_eth esp_event esp_netif esp_wifi nvs_flash)
set_source_files_properties(${network} PROPERTIES COMPILE_OPTIONS -std=gnu17)