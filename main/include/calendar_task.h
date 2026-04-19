/**
 * @file calendar_task.h
 * @brief Calendar task public API.
 *
 * Fetches calendar events at a configurable interval and posts
 * RENDER_EVENT_CALENDAR to the display queue.
 *
 * @note WiFi and a CalDAV / Google Calendar client are not yet implemented.
 *       Stub data is posted until those are wired up.
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Spawn the calendar FreeRTOS task.
 *
 * Posts an initial event immediately, then repeats every CALENDAR_REFRESH_MS.
 */
void calendar_task_start(void);

#ifdef __cplusplus
}
#endif
