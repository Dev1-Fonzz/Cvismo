idf_component_register(SRCS "web.c" "auth.c" "api.c" "ota.c" "env.c" "diag.c" INCLUDE_DIRS "include"
    PRIV_REQUIRES csi app_update esp_app_format spi_flash esp_wifi esp_http_server json config net hub dsp radio esp_timer esp_hw_support
    EMBED_TXTFILES "www/index.html" "www/style.css" "www/i18n.js" "www/analysis.js" "www/charts.js" "www/model.js" "www/app.js" "www/views.js" "www/sessions.js" "www/lab.js" "www/sandbox.js" "www/boot.js")
