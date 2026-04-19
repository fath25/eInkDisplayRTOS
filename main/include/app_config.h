/**
 * @file app_config.h
 * @brief Global application configuration — layout zones, task timing.
 *
 * All display coordinates assume ROTATE_0 (landscape, 800×480).
 * Change zone definitions here to adjust the layout without touching task code.
 */

#pragma once

/* ── Task update intervals ──────────────────────────────────────────────── */

#define CLOCK_REFRESH_MS      (60  * 1000)        /**< Clock: every minute.       */
#define WEATHER_REFRESH_MS    (30  * 60 * 1000)   /**< Weather: every 30 minutes. */
#define CALENDAR_REFRESH_MS   (15  * 60 * 1000)   /**< Calendar: every 15 minutes.*/

/* ── Render queue ───────────────────────────────────────────────────────── */

#define RENDER_QUEUE_DEPTH    8   /**< Max pending render events. */

/* ── Display layout zones (pixels) ─────────────────────────────────────── */
/*
 *  ┌──────────────────────────────────────────────────────┐  y=0
 *  │  CLOCK (HH:MM)              DATE (Day Mon DD YYYY)   │  y=0..64
 *  ├──────────────────────────────────────────────────────┤  y=70
 *  │  WEATHER  (condition  temp  feels-like  humidity)    │  y=70..134
 *  ├──────────────────────────────────────────────────────┤  y=140
 *  │  CALENDAR EVENT 0                                    │  y=145
 *  │  CALENDAR EVENT 1                                    │  y=185
 *  │  …  (up to CALENDAR_MAX_EVENTS rows)                 │
 *  └──────────────────────────────────────────────────────┘  y=480
 */

#define ZONE_CLOCK_X          10
#define ZONE_CLOCK_Y          10
#define ZONE_CLOCK_W          300
#define ZONE_CLOCK_H          54

#define ZONE_DATE_X           320
#define ZONE_DATE_Y           10
#define ZONE_DATE_W           470
#define ZONE_DATE_H           54

#define ZONE_WEATHER_X        10
#define ZONE_WEATHER_Y        75
#define ZONE_WEATHER_W        780
#define ZONE_WEATHER_H        55

#define ZONE_SEPARATOR_Y      138  /**< Y position of the horizontal divider. */

#define ZONE_CALENDAR_X       10
#define ZONE_CALENDAR_Y       145
#define ZONE_CALENDAR_W       780
#define ZONE_CALENDAR_H       330

#define CALENDAR_ROW_H        40   /**< Pixels per calendar row. */
#define CALENDAR_MAX_EVENTS   7    /**< Maximum rows rendered.   */
