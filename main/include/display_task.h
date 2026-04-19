/**
 * @file display_task.h
 * @brief Display task public API.
 *
 * The display task owns the e-ink framebuffer and the render queue.
 * It must be started before any producer task calls display_task_post_event().
 */

#pragma once

#include "render_event.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Allocate the framebuffer, create the render queue, and start the task.
 *
 * Initialises the display panel (EPD_7IN5_V2_Init + EPD_7IN5_V2_Clear) and
 * spawns the display_task FreeRTOS task at priority 5.
 *
 * @return ESP_OK on success.
 * @return ESP_ERR_NO_MEM if framebuffer or queue allocation fails.
 */
esp_err_t display_task_start(void);

/**
 * @brief Post a render event to the display queue (thread-safe).
 *
 * Blocks indefinitely until a queue slot is available.
 * Safe to call from any FreeRTOS task or timer callback.
 *
 * @param[in] event  Render event to post.  Copied by value into the queue.
 */
void display_task_post_event(const render_event_t *event);

#ifdef __cplusplus
}
#endif
