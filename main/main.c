#include "config.h"
#include "net.h"
#include "csi.h"
#include "hub.h"
#include "radio.h"
#include "web.h"
#include "driver/gpio.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define BOOT_BUTTON GPIO_NUM_0

/* Hold BOOT for 5 s while running to erase all settings. */
static void reset_button_task(void *arg)
{
    int held = 0;
    gpio_set_direction(BOOT_BUTTON, GPIO_MODE_INPUT);
    gpio_set_pull_mode(BOOT_BUTTON, GPIO_PULLUP_ONLY);
    for (;;) {
        held = gpio_get_level(BOOT_BUTTON) == 0 ? held + 1 : 0;
        if (held >= 50) {
            config_factory_reset();
            esp_restart();
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

void app_main(void)
{
    config_init();
    const cv_config_t *cfg = config_get();
    xTaskCreate(reset_button_task, "reset", 3072, NULL, 2, NULL);

    if (!cfg->provisioned) {
        net_start_setup_ap();
        web_start();
        return;
    }
    hub_init();
    net_start_station(cfg->ssid, cfg->wifi_pass);
    csi_start();
    radio_start(cfg->role == CV_ROLE_GATEWAY);
    web_start();
}
