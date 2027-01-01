idf_component_register(SRCS "main.c" INCLUDE_DIRS "."
    PRIV_REQUIRES app_update config hub web esp_eth esp_netif esp_event esp_timer
    EMBED_FILES "../../data/capture-node1.bin")
