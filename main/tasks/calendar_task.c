/**
 * @file calendar_task.c
 * @brief Calendar task — fetches calendar events and posts render events.
 *
 * ## Current state
 * Posts stub events every CALENDAR_REFRESH_MS for layout verification.
 *
 * ## TODO — CalDAV / Google Calendar implementation
 * 1. Connect to WiFi (via the wifi_manager component, TBD).
 * 2. Authenticate with Google OAuth2 or a CalDAV server.
 * 3. Fetch today's events via HTTP GET (iCalendar or JSON).
 * 4. Parse events, sort by start time, fill @ref calendar_data_t.
 * 5. Post RENDER_EVENT_CALENDAR.
 *
 * Recommended library: iCalendar parser or Google Calendar REST API v3.
 */

#include "calendar_task.h"
#include "display_task.h"
#include "app_config.h"
#include "render_event.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include <string.h>

static const char *TAG = "calendar_task";

/* ── Stub data (replace with HTTP fetch) ───────────────────────────────── */

static void fetch_calendar(calendar_data_t *out)
{
    /* TODO: replace with CalDAV / Google Calendar fetch */
    out->count = 4;

    strncpy(out->events[0].time_str, "09:00", CALENDAR_TIME_MAX - 1);
    strncpy(out->events[0].title,    "Team standup",     CALENDAR_TITLE_MAX - 1);

    strncpy(out->events[1].time_str, "11:30", CALENDAR_TIME_MAX - 1);
    strncpy(out->events[1].title,    "Design review",    CALENDAR_TITLE_MAX - 1);

    strncpy(out->events[2].time_str, "13:00", CALENDAR_TIME_MAX - 1);
    strncpy(out->events[2].title,    "Lunch",            CALENDAR_TITLE_MAX - 1);

    strncpy(out->events[3].time_str, "15:30", CALENDAR_TIME_MAX - 1);
    strncpy(out->events[3].title,    "Code review",      CALENDAR_TITLE_MAX - 1);

    /* Null-terminate all strings defensively */
    for (int i = 0; i < out->count; i++) {
        out->events[i].time_str[CALENDAR_TIME_MAX  - 1] = '\0';
        out->events[i].title[CALENDAR_TITLE_MAX - 1]    = '\0';
    }
}

/* ── Task body ──────────────────────────────────────────────────────────── */

static void calendar_task(void *arg)
{
    render_event_t ev = { .type = RENDER_EVENT_CALENDAR };

    for (;;) {
        fetch_calendar(&ev.calendar);
        ESP_LOGD(TAG, "Posting %d events", ev.calendar.count);
        display_task_post_event(&ev);
        vTaskDelay(pdMS_TO_TICKS(CALENDAR_REFRESH_MS));
    }
}

/* ── Public API ─────────────────────────────────────────────────────────── */

void calendar_task_start(void)
{
    xTaskCreate(calendar_task, "calendar_task", 4096, NULL, 2, NULL);
    ESP_LOGI(TAG, "Started — interval %d ms", CALENDAR_REFRESH_MS);
}
