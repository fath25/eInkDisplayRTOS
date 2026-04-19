/**
 * @file weather_task.h
 * @brief Weather task public API.
 *
 * Fetches weather data at a configurable interval and posts
 * RENDER_EVENT_WEATHER to the display queue.
 *
 * @note WiFi and an HTTP client are not yet implemented.
 *       Stub data is posted until those are wired up.
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Spawn the weather FreeRTOS task.
 *
 * Posts an initial event immediately, then repeats every WEATHER_REFRESH_MS.
 */
void weather_task_start(void);

#ifdef __cplusplus
}
#endif
