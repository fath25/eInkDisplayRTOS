/**
 * @file main.c
 * @brief Application entry point.
 *
 * Initialises hardware and system services in the correct order, then starts
 * each FreeRTOS task.  No application logic lives here.
 *
 * ## Startup order
 * 1. nvs_config_init()        — encrypted NVS flash (must be first)
 * 2. esp_netif_init()         — TCP/IP stack (required for WiFi)
 * 3. esp_event_loop_create_default() — system event loop
 * 4. epd_hal_init()           — SPI bus + GPIO
 * 5. display_task_start()     — framebuffer, render queue, init panel
 * 6. config_server_run()      — blocking: WiFi AP + HTTP config (1–15 min)
 * 7. clock_task_start()       — posts time every minute
 * 8. weather_task_start()     — posts weather every 30 minutes
 * 9. calendar_task_start()    — posts calendar events every 15 minutes
 */

#include "esp_log.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "epd_hal.h"
#include "nvs_config.h"
#include "config_server_task.h"
#include "display_task.h"
#include "clock_task.h"
#include "weather_task.h"
#include "calendar_task.h"

static const char *TAG = "main";

void app_main(void)
{
    ESP_LOGI(TAG, "eInk Digital Signage — starting up");

    /* NVS must come first — everything that needs persistent storage depends on it */
    ESP_ERROR_CHECK(nvs_config_init());

    /* TCP/IP stack and event loop are required before starting the WiFi AP */
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    /* SPI bus + display control GPIOs */
    ESP_ERROR_CHECK(epd_hal_init());

    /* Display task must be running before config_server_run() posts its event */
    ESP_ERROR_CHECK(display_task_start());

    /* Open the configuration window — blocks until timeout or form submitted */
    config_server_run();

    /* Producer tasks start only after the config window closes */
    clock_task_start();
    weather_task_start();
    calendar_task_start();

    ESP_LOGI(TAG, "All tasks running");
}
