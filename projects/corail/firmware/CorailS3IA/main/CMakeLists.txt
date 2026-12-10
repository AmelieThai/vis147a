idf_component_register(SRCS "corail_s3_ia.cpp"
    INCLUDE_DIRS "."
    REQUIRES esp-dl esp32-camera esp_driver_uart esp_timer esp_psram)

if(CORAIL_FRAME_DIAGNOSTIC)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE CORAIL_FRAME_DIAGNOSTIC=1)
endif()

target_add_binary_data(${COMPONENT_LIB} "${CMAKE_CURRENT_LIST_DIR}/../third_party/tinygesturessd/models/gesture_ssdlite_qat.espdl" BINARY)
