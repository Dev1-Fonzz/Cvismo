set(page "www/index.html" "www/style.css" "www/i18n.js" "www/analysis.js" "www/charts.js" "www/model.js" "www/firmware.js" "www/fw.js" "www/experiments.js"
    "www/app.js" "www/views.js" "www/sessions.js" "www/lab.js" "www/sandbox.js" "www/boot.js")
# Public half of the release signing key. CVISMO_OTA_KEY overrides it for tests.
set(key "$ENV{CVISMO_OTA_KEY}")
if(NOT key)
    set(key "${CMAKE_CURRENT_LIST_DIR}/../../keys/ota_public.pem")
endif()
set(embed ${page})
if(EXISTS "${key}")
    # The symbol names in ota.c come from the file name, so any key is copied to that name.
    configure_file("${key}" "${CMAKE_CURRENT_BINARY_DIR}/ota_public.pem" COPYONLY)
    list(APPEND embed "${CMAKE_CURRENT_BINARY_DIR}/ota_public.pem")
endif()
idf_component_register(SRCS "web.c" "auth.c" "api.c" "ota.c" "env.c" "diag.c" "fwimage.c" "fwlog.c" INCLUDE_DIRS "include"
    PRIV_REQUIRES csi app_update esp_app_format spi_flash esp_wifi esp_http_server json config net hub dsp radio esp_timer esp_hw_support
        mbedtls nvs_flash
    EMBED_TXTFILES ${embed})
if(EXISTS "${key}")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE CVISMO_HAS_OTA_KEY=1)
endif()
