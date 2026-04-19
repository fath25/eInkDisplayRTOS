/**
 * @file display_task.c
 * @brief Display task — owns the framebuffer and drives the e-ink panel.
 *
 * ## Design
 * - Allocates a 48 000-byte heap buffer (800×480 / 8) as the framebuffer.
 * - Creates a FreeRTOS queue that all producer tasks post render events to.
 * - Blocks on the queue; when the first event arrives it immediately drains
 *   every pending event before calling EPD_7IN5_V2_Display(), batching all
 *   concurrent updates into a single (~3 s) panel refresh cycle.
 *
 * ## Layout (800×480, ROTATE_0)
 * @verbatim
 *  y=0    ┌──────────────────���──────────────────────────┐
 *         │  HH:MM              Day Mon DD YYYY          │  Clock / Date
 *  y=70   ├─────────────────────────────────────────────┤
 *         │  <condition>  <temp>°C  feels <x>°C  <hum>% │  Weather
 *  y=140  ├─────────────────────────────────────────────┤
 *         │  HH:MM  Event title                         │  Calendar rows
 *         │  …                                          │
 *  y=480  └─────────────────────────────────────────────┘
 * @endverbatim
 */

#include "display_task.h"
#include "app_config.h"
#include "epd_hal.h"
#include "epd_7in5_v2.h"
#include "epd_paint.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"
#include "esp_check.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static const char *TAG = "display_task";

/** Framebuffer: 800×480 pixels, 1 bit per pixel = 48 000 bytes. */
static uint8_t *s_framebuf = NULL;

/** Render event queue shared with all producer tasks. */
static QueueHandle_t s_render_queue = NULL;

/* ── Static string tables ───────────────────────────────────────────────── */

static const char *const DAY_NAMES[]   = {"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
static const char *const MONTH_NAMES[] = {"","Jan","Feb","Mar","Apr","May","Jun",
                                           "Jul","Aug","Sep","Oct","Nov","Dec"};

/* ── Private rendering helpers ──────────────────────────────────────────── */

/**
 * @brief Render the clock and date widgets.
 * @param[in] d  Clock data from the clock task.
 */
static void render_clock(const clock_data_t *d)
{
    char time_buf[8];
    char date_buf[24];

    snprintf(time_buf, sizeof(time_buf), "%02d:%02d", d->hour, d->min);
    snprintf(date_buf, sizeof(date_buf), "%s %s %02d %04d",
             DAY_NAMES[d->wday % 7],
             MONTH_NAMES[d->month <= 12 ? d->month : 0],
             d->mday, d->year);

    Paint_ClearWindows(ZONE_CLOCK_X, ZONE_CLOCK_Y,
                       ZONE_CLOCK_X + ZONE_CLOCK_W,
                       ZONE_CLOCK_Y + ZONE_CLOCK_H, WHITE);
    Paint_DrawString_EN(ZONE_CLOCK_X, ZONE_CLOCK_Y,
                        time_buf, &Font24, BLACK, WHITE);

    Paint_ClearWindows(ZONE_DATE_X, ZONE_DATE_Y,
                       ZONE_DATE_X + ZONE_DATE_W,
                       ZONE_DATE_Y + ZONE_DATE_H, WHITE);
    Paint_DrawString_EN(ZONE_DATE_X, ZONE_DATE_Y,
                        date_buf, &Font20, BLACK, WHITE);
}

/**
 * @brief Render the weather widget.
 * @param[in] d  Weather data from the weather task.
 */
static void render_weather(const weather_data_t *d)
{
    char buf[80];
    snprintf(buf, sizeof(buf), "%s  %d C  feels %d C  hum %d%%",
             d->condition, d->temp_c, d->feels_like_c, d->humidity_pct);

    Paint_ClearWindows(ZONE_WEATHER_X, ZONE_WEATHER_Y,
                       ZONE_WEATHER_X + ZONE_WEATHER_W,
                       ZONE_WEATHER_Y + ZONE_WEATHER_H, WHITE);
    Paint_DrawString_EN(ZONE_WEATHER_X, ZONE_WEATHER_Y,
                        buf, &Font16, BLACK, WHITE);
}

/**
 * @brief Render the config-mode screen (AP SSID + IP address).
 * @param[in] d  Config mode data from config_server_task.
 */
static void render_config_mode(const config_mode_data_t *d)
{
    Paint_Clear(WHITE);
    Paint_DrawString_EN(10, 10,  "Setup mode", &Font24, BLACK, WHITE);
    Paint_DrawString_EN(10, 60,  "Connect to WiFi:", &Font16, BLACK, WHITE);
    Paint_DrawString_EN(10, 90,  d->ap_ssid, &Font20, BLACK, WHITE);
    Paint_DrawString_EN(10, 140, "Then open:", &Font16, BLACK, WHITE);

    char url[32];
    snprintf(url, sizeof(url), "http://%s", d->ip_addr);
    Paint_DrawString_EN(10, 170, url, &Font20, BLACK, WHITE);

    Paint_DrawString_EN(10, 230, "Timeout: 1 min (15 min if opened)", &Font16, BLACK, WHITE);
}

/**
 * @brief Render the calendar widget.
 * @param[in] d  Calendar data from the calendar task.
 */
static void render_calendar(const calendar_data_t *d)
{
    Paint_ClearWindows(ZONE_CALENDAR_X, ZONE_CALENDAR_Y,
                       ZONE_CALENDAR_X + ZONE_CALENDAR_W,
                       ZONE_CALENDAR_Y + ZONE_CALENDAR_H, WHITE);

    /* Horizontal separator */
    Paint_DrawLine(ZONE_CALENDAR_X,
                   ZONE_SEPARATOR_Y,
                   ZONE_CALENDAR_X + ZONE_CALENDAR_W,
                   ZONE_SEPARATOR_Y,
                   BLACK, DOT_PIXEL_1X1, LINE_STYLE_SOLID);

    uint8_t count = d->count < CALENDAR_MAX_EVENTS ? d->count : CALENDAR_MAX_EVENTS;
    for (uint8_t i = 0; i < count; i++) {
        char row[CALENDAR_TIME_MAX + CALENDAR_TITLE_MAX + 4];
        snprintf(row, sizeof(row), "%-7s %s",
                 d->events[i].time_str, d->events[i].title);
        Paint_DrawString_EN(ZONE_CALENDAR_X,
                            ZONE_CALENDAR_Y + i * CALENDAR_ROW_H,
                            row, &Font16, BLACK, WHITE);
    }
}

/* ── Task body ──────────────────────────────────────────────────────────── */

/**
 * @brief FreeRTOS task — event loop for the display.
 *
 * Blocks on the render queue with portMAX_DELAY until the first event arrives,
 * then drains all remaining events with a zero timeout before issuing a single
 * display refresh, minimising the number of slow refresh cycles.
 */
static void display_task(void *arg)
{
    render_event_t ev;
    bool dirty = false;

    EPD_7IN5_V2_Init();
    EPD_7IN5_V2_Clear();

    Paint_NewImage(s_framebuf,
                   EPD_7IN5_V2_WIDTH, EPD_7IN5_V2_HEIGHT,
                   ROTATE_0, WHITE);
    Paint_Clear(WHITE);

    ESP_LOGI(TAG, "Panel ready — %d x %d px",
             EPD_7IN5_V2_WIDTH, EPD_7IN5_V2_HEIGHT);

    for (;;) {
        /* Block until at least one event, then drain the rest without waiting */
        TickType_t wait = dirty ? 0 : portMAX_DELAY;

        while (xQueueReceive(s_render_queue, &ev, wait) == pdTRUE) {
            switch (ev.type) {
                case RENDER_EVENT_CLOCK:
                    render_clock(&ev.clock);
                    break;
                case RENDER_EVENT_WEATHER:
                    render_weather(&ev.weather);
                    break;
                case RENDER_EVENT_CALENDAR:
                    render_calendar(&ev.calendar);
                    break;
                case RENDER_EVENT_FULL_REFRESH:
                    Paint_Clear(WHITE);
                    break;
                case RENDER_EVENT_CONFIG_MODE:
                    render_config_mode(&ev.config);
                    break;
            }
            dirty = true;
            wait  = 0;
        }

        if (dirty) {
            ESP_LOGI(TAG, "Pushing framebuffer to display");
            EPD_7IN5_V2_Display(s_framebuf);
            dirty = false;
        }
    }
}

/* ── Public API ─────────────────────────────────────────────────────────── */

esp_err_t display_task_start(void)
{
    const size_t fb_size = EPD_7IN5_V2_WIDTH * EPD_7IN5_V2_HEIGHT / 8;

    s_framebuf = malloc(fb_size);
    if (!s_framebuf) {
        ESP_LOGE(TAG, "Framebuffer malloc failed (%u bytes)", (unsigned)fb_size);
        return ESP_ERR_NO_MEM;
    }

    s_render_queue = xQueueCreate(RENDER_QUEUE_DEPTH, sizeof(render_event_t));
    if (!s_render_queue) {
        free(s_framebuf);
        s_framebuf = NULL;
        ESP_LOGE(TAG, "Render queue creation failed");
        return ESP_ERR_NO_MEM;
    }

    xTaskCreate(display_task, "display_task", 8192, NULL, 5, NULL);
    ESP_LOGI(TAG, "Started — framebuf %u B, queue depth %d",
             (unsigned)fb_size, RENDER_QUEUE_DEPTH);
    return ESP_OK;
}

void display_task_post_event(const render_event_t *event)
{
    if (s_render_queue) {
        xQueueSend(s_render_queue, event, portMAX_DELAY);
    }
}
