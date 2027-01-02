idf_component_register(SRCS "radio.c" "replay.c" "nrf24.c" "packet.c" INCLUDE_DIRS "include" PRIV_REQUIRES driver mbedtls config hub esp_timer)
