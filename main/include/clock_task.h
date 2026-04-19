/**
 * @file clock_task.h
 * @brief Clock task public API.
 *
 * Reads the system clock once per minute and posts a RENDER_EVENT_CLOCK
 * to the display queue.
 *
 * @note For accurate time, configure SNTP before calling clock_task_start().
 *       Without SNTP the clock starts from the Unix epoch (1970-01-01 UTC).
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Spawn the clock FreeRTOS task.
 *
 * Posts an initial event immediately, then repeats every CLOCK_REFRESH_MS.
 */
void clock_task_start(void);

#ifdef __cplusplus
}
#endif
