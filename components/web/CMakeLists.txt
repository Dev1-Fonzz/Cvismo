idf_component_register(SRCS "web.c" "auth.c" "api.c" INCLUDE_DIRS "include"
    PRIV_REQUIRES esp_http_server json config net hub dsp radio esp_timer esp_hw_support
    EMBED_TXTFILES "www/index.html" "www/style.css" "www/app.js" "www/scene.js")
