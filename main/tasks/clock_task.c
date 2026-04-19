/**
 * @file clock_task.c
 * @brief Clock task — reads the system time and posts render events.
 *
 * Uses POSIX time() / localtime_r() which map to the ESP-IDF system clock.
 * For accurate wall-clock time, initialise SNTP before starting this task.
 * Without SNTP the epoch starts at 1970-01-01 00:00:00 UTC.
 *
 * An initial event is posted immediately on startup so the display shows
 * the time before the first full minute elapses.
 */

#include "clock_task.h"
#include "display_task.h"
#include "app_config.h"
#include "render_event.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include <time.h>

static const char *TAG = "clock_task";

/* ── Task body ──────────────────────────────────────────────────────────── */

/**
 * @brief Read the current time and post a RENDER_EVENT_CLOCK to the display.
 */
static void post_current_time(render_event_t *ev)
{
    time_t now = time(NULL);
    struct tm t;
    localtime_r(&now, &t);

    ev->clock.hour  = (uint8_t)t.tm_hour;
    ev->clock.min   = (uint8_t)t.tm_min;
    ev->clock.sec   = (uint8_t)t.tm_sec;
    ev->clock.wday  = (uint8_t)t.tm_wday;
    ev->clock.mday  = (uint8_t)t.tm_mday;
    ev->clock.month = (uint8_t)(t.tm_mon + 1);
    ev->clock.year  = (uint16_t)(t.tm_year + 1900);

    ESP_LOGD(TAG, "Posting %02d:%02d on %04d-%02d-%02d",
             ev->clock.hour, ev->clock.min,
             ev->clock.year, ev->clock.month, ev->clock.mday);
}

static void clock_task(void *arg)
{
    render_event_t ev = { .type = RENDER_EVENT_CLOCK };

    for (;;) {
        post_current_time(&ev);
        display_task_post_event(&ev);
        vTaskDelay(pdMS_TO_TICKS(CLOCK_REFRESH_MS));
    }
}

/* ── Public API ─────────────────────────────────────────────────────────── */

void clock_task_start(void)
{
    xTaskCreate(clock_task, "clock_task", 2048, NULL, 3, NULL);
    ESP_LOGI(TAG, "Started — interval %d ms", CLOCK_REFRESH_MS);
}
