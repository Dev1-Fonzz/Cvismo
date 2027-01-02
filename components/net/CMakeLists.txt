idf_component_register(SRCS "net.c" "dns.c" INCLUDE_DIRS "include" PRIV_REQUIRES config hub esp_wifi esp_netif esp_event lwip)
