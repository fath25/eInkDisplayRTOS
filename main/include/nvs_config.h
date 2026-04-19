/**
 * @file nvs_config.h
 * @brief Non-volatile storage helpers for application configuration.
 *
 * All credentials (WiFi, Google Calendar) are stored in the ESP-IDF NVS
 * partition under the namespace @c "app_config".
 *
 * ## Encryption
 * nvs_config_init() must be called once from app_main before any other
 * nvs_config_* function.  On first boot it generates a random AES-XTS key
 * and stores it in the @c nvs_keys partition.  All subsequent NVS reads and
 * writes are transparently encrypted using that key.  The key partition must
 * be defined in @c partitions.csv (subtype @c nvs_keys).
 */

#pragma once

#include <stdbool.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── Field size limits ──────────────────────────────────────────────────── */

#define NVS_WIFI_SSID_LEN    64   /**< Max WiFi SSID length.             */
#define NVS_WIFI_PASS_LEN    64   /**< Max WiFi password length.         */
#define NVS_GCAL_KEY_LEN    128   /**< Max Google Calendar API key.      */
#define NVS_GCAL_ID_LEN     128   /**< Max Google Calendar ID.           */

/* ── Config struct ──────────────────────────────────────────────────────── */

/**
 * @brief All persistable application settings.
 *
 * Fields are left empty (first byte = '\0') when not yet configured.
 */
typedef struct {
    char wifi_ssid [NVS_WIFI_SSID_LEN];  /**< WiFi network name.          */
    char wifi_pass [NVS_WIFI_PASS_LEN];  /**< WiFi password.              */
    char gcal_key  [NVS_GCAL_KEY_LEN];   /**< Google Calendar API key.    */
    char gcal_id   [NVS_GCAL_ID_LEN];    /**< Google Calendar ID.         */
} app_config_t;

/* ── API ────────────────────────────────────────────────────────────────── */

/**
 * @brief Initialise NVS flash with AES-XTS encryption.
 *
 * On the first call (empty @c nvs_keys partition) a new key pair is generated
 * and written to the @c nvs_keys partition.  On subsequent boots the stored
 * key is loaded and used automatically.
 *
 * Must be called before nvs_config_load(), nvs_config_save(), or any other
 * ESP-IDF component that uses NVS.
 *
 * @return ESP_OK on success, or an esp_err_t error code.
 */
esp_err_t nvs_config_init(void);

/**
 * @brief Load configuration from NVS into @p out.
 *
 * Fields that have never been written are left as empty strings.
 *
 * @param[out] out  Destination struct.
 * @return true  if the NVS namespace was found (even if some keys are absent).
 * @return false if NVS is uninitialised or the namespace does not exist.
 */
bool nvs_config_load(app_config_t *out);

/**
 * @brief Persist @p cfg to NVS.
 *
 * Overwrites all four keys atomically (commit after all writes).
 *
 * @param[in] cfg  Configuration to save.
 */
void nvs_config_save(const app_config_t *cfg);

/**
 * @brief Return true if WiFi credentials have been stored.
 *
 * Convenience helper used by the boot sequence to decide whether to
 * attempt a WiFi connection.
 */
bool nvs_config_has_wifi(void);

#ifdef __cplusplus
}
#endif
