/**
 * @file nvs_config.c
 * @brief NVS configuration persistence with AES-XTS encryption.
 *
 * On first boot nvs_config_init() generates a random 64-byte AES-XTS key,
 * writes it to the dedicated @c nvs_keys flash partition, then initialises
 * the main NVS partition with that key.  All credential strings stored by
 * nvs_config_save() are therefore encrypted at rest.
 */

#include "nvs_config.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_partition.h"
#include "esp_log.h"
#include <string.h>

static const char *TAG       = "nvs_config";
static const char *NAMESPACE = "app_config";

/* ── NVS key names (max 15 chars each) ─────────────────────────────────── */

static const char *KEY_WIFI_SSID = "wifi_ssid";
static const char *KEY_WIFI_PASS = "wifi_pass";
static const char *KEY_GCAL_KEY  = "gcal_key";
static const char *KEY_GCAL_ID   = "gcal_id";

/* ── NVS encryption init ────────────────────────────────────────────────── */

esp_err_t nvs_config_init(void)
{
    const esp_partition_t *key_part = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS_KEYS, NULL);

    if (!key_part) {
        /* No nvs_keys partition in the table — fall back to unencrypted NVS */
        ESP_LOGW(TAG, "nvs_keys partition not found — using unencrypted NVS");
        esp_err_t err = nvs_flash_init();
        if (err == ESP_ERR_NVS_NO_FREE_PAGES ||
            err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
            ESP_ERROR_CHECK(nvs_flash_erase());
            err = nvs_flash_init();
        }
        return err;
    }

    nvs_sec_cfg_t sec_cfg;
    esp_err_t err = nvs_flash_read_security_cfg(key_part, &sec_cfg);

    if (err == ESP_ERR_NVS_KEYS_NOT_INITIALIZED ||
        err == ESP_ERR_NVS_CORRUPT_KEY_PART) {
        ESP_LOGI(TAG, "Generating new NVS encryption key");
        ESP_ERROR_CHECK(nvs_flash_generate_keys(key_part, &sec_cfg));
    } else {
        ESP_ERROR_CHECK(err);
    }

    err = nvs_flash_secure_init(&sec_cfg);
    if (err == ESP_ERR_NVS_NO_FREE_PAGES ||
        err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS page error — erasing and re-initialising");
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_secure_init(&sec_cfg);
    }

    if (err == ESP_OK) {
        ESP_LOGI(TAG, "NVS initialised with AES-XTS encryption");
    }
    return err;
}

/* ── Private helper ─────────────────────────────────────────────────────── */

/**
 * @brief Read an NVS string into @p dst, silently ignoring "not found".
 */
static void read_str(nvs_handle_t h, const char *key,
                     char *dst, size_t dst_len)
{
    size_t len = dst_len;
    esp_err_t err = nvs_get_str(h, key, dst, &len);
    if (err != ESP_OK && err != ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGW(TAG, "nvs_get_str(%s): %s", key, esp_err_to_name(err));
    }
}

/* ── Public API ─────────────────────────────────────────────────────────── */

bool nvs_config_load(app_config_t *out)
{
    memset(out, 0, sizeof(*out));

    nvs_handle_t h;
    esp_err_t err = nvs_open(NAMESPACE, NVS_READONLY, &h);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGI(TAG, "No config namespace — using defaults");
        return false;
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_open failed: %s", esp_err_to_name(err));
        return false;
    }

    read_str(h, KEY_WIFI_SSID, out->wifi_ssid, sizeof(out->wifi_ssid));
    read_str(h, KEY_WIFI_PASS, out->wifi_pass, sizeof(out->wifi_pass));
    read_str(h, KEY_GCAL_KEY,  out->gcal_key,  sizeof(out->gcal_key));
    read_str(h, KEY_GCAL_ID,   out->gcal_id,   sizeof(out->gcal_id));

    nvs_close(h);
    ESP_LOGI(TAG, "Loaded: ssid='%s' gcal_id='%s'",
             out->wifi_ssid, out->gcal_id);
    return true;
}

void nvs_config_save(const app_config_t *cfg)
{
    nvs_handle_t h;
    ESP_ERROR_CHECK(nvs_open(NAMESPACE, NVS_READWRITE, &h));
    ESP_ERROR_CHECK(nvs_set_str(h, KEY_WIFI_SSID, cfg->wifi_ssid));
    ESP_ERROR_CHECK(nvs_set_str(h, KEY_WIFI_PASS, cfg->wifi_pass));
    ESP_ERROR_CHECK(nvs_set_str(h, KEY_GCAL_KEY,  cfg->gcal_key));
    ESP_ERROR_CHECK(nvs_set_str(h, KEY_GCAL_ID,   cfg->gcal_id));
    ESP_ERROR_CHECK(nvs_commit(h));
    nvs_close(h);
    ESP_LOGI(TAG, "Saved: ssid='%s' gcal_id='%s'",
             cfg->wifi_ssid, cfg->gcal_id);
}

bool nvs_config_has_wifi(void)
{
    app_config_t cfg;
    nvs_config_load(&cfg);
    return cfg.wifi_ssid[0] != '\0';
}
