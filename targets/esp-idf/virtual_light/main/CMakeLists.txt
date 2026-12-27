set(TNN_ROOT ${CMAKE_CURRENT_LIST_DIR}/../../../..)
include(${TNN_ROOT}/cmake/tnn_modules.cmake)

set(light ${TNN_VIRTUAL_LIGHT_SOURCES})
list(TRANSFORM light PREPEND ${TNN_ROOT}/)
idf_component_register(SRCS virtual_light_main_esp.c ${light} REQUIRES tnn_core tnn_led tnn_network)