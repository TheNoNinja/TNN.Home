idf_component_register(SRCS network.c INCLUDE_DIRS . REQUIRES tnn_core PRIV_REQUIRES esp_eth esp_event esp_netif)
set_source_files_properties(network.c PROPERTIES COMPILE_OPTIONS -std=gnu17)