set(TNN_ROOT ${CMAKE_CURRENT_LIST_DIR}/../../../..)
include (${TNN_ROOT}/cmake/tnn_modules.cmake)

set(sources
    ${TNN_BASE_SOURCES}
    ${TNN_BENCH_SOURCES}
    ${TNN_DEVICE_SOURCES}
    ${TNN_HISTOGRAM_SOURCES}
    ${TNN_HOMIE_SOURCES}
    ${TNN_HTTP_SOURCES}
    ${TNN_JSON_SOURCES}
    ${TNN_LOOP_SOURCES}
    ${TNN_MQTT_CORE_SOURCES}
    ${TNN_MQTT_SOURCES}
    ${TNN_PLATFORM_ESP_IDF_SOURCES}
)
list(TRANSFORM sources PREPEND ${TNN_ROOT}/)
idf_component_register(SRCS ${sources} INCLUDE_DIRS ${TNN_ROOT}/src PRIV_REQUIRES lwip)

target_compile_options(${COMPONENT_LIB} PUBLIC
    -std=c17
    -Wall -Wextra -Wshadow -Werror
    -Wunused-parameter -Wsign-compare
    -Werror=unused-function -Werror=unused-variable -Werror=unused-but-set-variable
)

set_source_files_properties(${TNN_ROOT}/src/platform/esp_idf/platform_esp_idf_network.c PROPERTIES COMPILE_OPTIONS -std=gnu17)