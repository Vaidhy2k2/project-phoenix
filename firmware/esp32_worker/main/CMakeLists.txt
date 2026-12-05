
set(PHOENIX_PROTOCOL_DIR
    "${CMAKE_CURRENT_LIST_DIR}/../../../protocol"
)

idf_component_register(
    SRCS
        "esp32_worker.c"
        "${PHOENIX_PROTOCOL_DIR}/phoenix_protocol.c"
        "${PHOENIX_PROTOCOL_DIR}/phoenix_parser.c"

    INCLUDE_DIRS
        "."
        "${PHOENIX_PROTOCOL_DIR}"

    PRIV_REQUIRES
        esp_driver_uart
)
