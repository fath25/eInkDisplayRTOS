/**
 * @file config_server_task.h
 * @brief Wi-Fi AP + HTTP configuration server.
 *
 * ## Behaviour
 * On every boot the configuration server is available for a short window so
 * the user can update credentials without re-flashing the device.
 *
 *  - **1-minute window** starts automatically.
 *  - If the page is **opened in a browser**, the timer resets to **15 minutes**.
 *  - When the user **submits the form**, credentials are written to NVS and
 *    the device **restarts** immediately.
 *  - If the timer expires without interaction, config_server_run() returns
 *    and the normal application loop begins.
 *
 * ## Access
 * Connect to the open WiFi network **"eInk-Config"**, then navigate to
 * `http://192.168.4.1` in any browser.
 *
 * ## Integration
 * Call config_server_run() from app_main **after** display_task_start() and
 * **before** starting the producer tasks.  The call is blocking.
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Start the configuration AP + HTTP server and block until done.
 *
 * Internally this function:
 *  1. Starts a WiFi Access Point ("eInk-Config", no password).
 *  2. Starts an HTTP server on port 80.
 *  3. Posts a @c RENDER_EVENT_CONFIG_MODE event so the e-ink panel shows
 *     the AP name and IP address.
 *  4. Blocks until the 1-minute (or 15-minute) timeout expires.
 *  5. Tears down the AP and HTTP server before returning.
 *
 * If the user saves credentials (POST /save), the device restarts via
 * esp_restart() — this function never returns in that case.
 */
void config_server_run(void);

#ifdef __cplusplus
}
#endif
