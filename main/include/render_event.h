/**
 * @file render_event.h
 * @brief Render event types shared between all producer tasks and the display task.
 *
 * Producer tasks (clock, weather, calendar) fill a @ref render_event_t and post
 * it via display_task_post_event().  The display task drains the queue and
 * renders each event into the framebuffer before pushing to the panel.
 */

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ── Buffer size constants ──────────────────────────────────────────────── */

#define CALENDAR_TITLE_MAX   64   /**< Max chars in a calendar event title. */
#define CALENDAR_TIME_MAX     8   /**< Max chars in an event time string.   */
#define WEATHER_CONDITION_MAX 32  /**< Max chars in a weather condition.    */
#define CALENDAR_ITEMS_MAX    7   /**< Max events per render event.         */
#define CONFIG_AP_SSID_MAX   32   /**< Max chars in the AP SSID string.     */
#define CONFIG_IP_MAX        16   /**< Max chars in an IP address string.   */

/* ── Widget data payloads ───────────────────────────────────────────────── */

/** @brief Data payload for the clock / date widget. */
typedef struct {
    uint8_t  hour;   /**< 0–23  */
    uint8_t  min;    /**< 0–59  */
    uint8_t  sec;    /**< 0–59  */
    uint8_t  wday;   /**< 0=Sunday … 6=Saturday */
    uint8_t  mday;   /**< Day of month 1–31 */
    uint8_t  month;  /**< 1–12  */
    uint16_t year;   /**< Full year, e.g. 2025 */
} clock_data_t;

/** @brief Data payload for the weather widget. */
typedef struct {
    int16_t temp_c;                          /**< Current temperature (°C). */
    int16_t feels_like_c;                    /**< Feels-like temperature.   */
    uint8_t humidity_pct;                    /**< Relative humidity (%).    */
    char    condition[WEATHER_CONDITION_MAX];/**< e.g. "Partly cloudy".     */
} weather_data_t;

/** @brief A single calendar event entry. */
typedef struct {
    char time_str[CALENDAR_TIME_MAX];   /**< e.g. "14:30" or "All day". */
    char title[CALENDAR_TITLE_MAX];     /**< Event title.               */
} calendar_event_t;

/** @brief Data payload for the calendar widget. */
typedef struct {
    calendar_event_t events[CALENDAR_ITEMS_MAX]; /**< Sorted by time. */
    uint8_t          count;                      /**< Number of valid entries. */
} calendar_data_t;

/** @brief Data payload shown during the configuration AP window. */
typedef struct {
    char ap_ssid[CONFIG_AP_SSID_MAX]; /**< SSID of the configuration AP.  */
    char ip_addr[CONFIG_IP_MAX];      /**< IP address to connect to.       */
} config_mode_data_t;

/* ── Event type tag ─────────────────────────────────────────────────────── */

/** @brief Identifies which widget a render event targets. */
typedef enum {
    RENDER_EVENT_CLOCK       = 0, /**< Update clock and date zones.        */
    RENDER_EVENT_WEATHER,         /**< Update weather zone.                */
    RENDER_EVENT_CALENDAR,        /**< Update calendar zone.               */
    RENDER_EVENT_FULL_REFRESH,    /**< Wipe framebuffer and full-refresh.  */
    RENDER_EVENT_CONFIG_MODE,     /**< Show config AP SSID and IP address. */
} render_event_type_t;

/* ── Render event ───────────────────────────────────────────────────────── */

/**
 * @brief Message posted to the display task render queue.
 *
 * The @p type field selects which union member is valid.
 */
typedef struct {
    render_event_type_t type; /**< Event type tag. */
    union {
        clock_data_t      clock;
        weather_data_t    weather;
        calendar_data_t   calendar;
        config_mode_data_t config;
    };
} render_event_t;

#ifdef __cplusplus
}
#endif
