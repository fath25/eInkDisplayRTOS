/**
 * @file weather_task.c
 * @brief Weather task — fetches weather data and posts render events.
 *
 * ## Current state
 * Posts stub data every WEATHER_REFRESH_MS for layout verification.
 *
 * ## TODO — WiFi + HTTP implementation
 * 1. Connect to WiFi (via the wifi_manager component, TBD).
 * 2. Perform an HTTP GET to a weather API (e.g. Open-Meteo — no API key needed).
 * 3. Parse the JSON response with cJSON (bundled in ESP-IDF).
 * 4. Fill the @ref weather_data_t struct and post the event.
 *
 * Suggested endpoint (Open-Meteo):
 * @code
 * https://api.open-meteo.com/v1/forecast?latitude=<LAT>&longitude=<LON>
 *   &current=temperature_2m,apparent_temperature,relative_humidity_2m,weathercode
 *   &temperature_unit=celsius
 * @endcode
 */

#include "weather_task.h"
#include "display_task.h"
#include "app_config.h"
#include "render_event.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include <string.h>

static const char *TAG = "weather_task";

/* ── Stub data (replace with HTTP fetch) ───────────────────────────────── */

static void fetch_weather(weather_data_t *out)
{
    /* TODO: replace body with HTTP GET + JSON parse */
    out->temp_c       = 22;
    out->feels_like_c = 20;
    out->humidity_pct = 65;
    strncpy(out->condition, "Partly cloudy", WEATHER_CONDITION_MAX - 1);
    out->condition[WEATHER_CONDITION_MAX - 1] = '\0';
}

/* ── Task body ──────────────────────────────────────────────────────────── */

static void weather_task(void *arg)
{
    render_event_t ev = { .type = RENDER_EVENT_WEATHER };

    for (;;) {
        fetch_weather(&ev.weather);
        ESP_LOGD(TAG, "Posting: %d C, %s",
                 ev.weather.temp_c, ev.weather.condition);
        display_task_post_event(&ev);
        vTaskDelay(pdMS_TO_TICKS(WEATHER_REFRESH_MS));
    }
}

/* ── Public API ─────────────────────────────────────────────────────────── */

void weather_task_start(void)
{
    xTaskCreate(weather_task, "weather_task", 4096, NULL, 2, NULL);
    ESP_LOGI(TAG, "Started — interval %d ms", WEATHER_REFRESH_MS);
}
