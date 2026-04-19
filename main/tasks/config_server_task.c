/**
 * @file config_server_task.c
 * @brief Wi-Fi AP + HTTP configuration server implementation.
 *
 * ## Request flow
 * @verbatim
 *   Browser                    ESP32
 *   ───────                    ─────
 *   GET  /          ──────►  Serve HTML form (pre-filled from NVS)
 *                             Reset timer to 15 min on first GET
 *   POST /save      ──────►  Parse body, save to NVS, serve "Saved" page
 *                             Call esp_restart()
 * @endverbatim
 *
 * ## Timer logic
 *  - `s_timer` starts at TIMEOUT_INITIAL_US (1 min).
 *  - First GET / resets it to TIMEOUT_EXTENDED_US (15 min).
 *  - On expiry the timer callback gives `s_done_sem`, unblocking
 *    config_server_run() which tears down the AP + HTTP server.
 */

#include "config_server_task.h"
#include "nvs_config.h"
#include "display_task.h"
#include "render_event.h"

#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_mac.h"
#include "esp_system.h"

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include <string.h>
#include <stdlib.h>
#include <stdio.h>

static const char *TAG = "config_server";

/* ── Configuration ──────────────────────────────────────────────────────── */

#define AP_SSID              "eInk-Config"
#define AP_CHANNEL           1
#define AP_MAX_CONNECTIONS   1

#define TIMEOUT_INITIAL_US   (  1ULL * 60 * 1000 * 1000)  /**< 1 minute  */
#define TIMEOUT_EXTENDED_US  ( 15ULL * 60 * 1000 * 1000)  /**< 15 minutes */

#define POST_BODY_MAX        768   /**< Max POST body size in bytes. */

/* ── Module state ───────────────────────────────────────────────────────── */

static SemaphoreHandle_t  s_done_sem      = NULL;
static esp_timer_handle_t s_timer         = NULL;
static httpd_handle_t     s_httpd         = NULL;
static bool               s_timer_extended = false;

/* ── HTML template ──────────────────────────────────────────────────────── */

/* Four %s placeholders: wifi_ssid, wifi_pass, gcal_key, gcal_id */
static const char *HTML_FORM =
    "<!DOCTYPE html><html lang='en'><head>"
    "<meta charset='UTF-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>eInk Display &mdash; Setup</title>"
    "<style>"
    "body{font-family:system-ui,sans-serif;max-width:460px;margin:40px auto;"
         "padding:0 20px;color:#222;}"
    "h1{font-size:1.4rem;margin-bottom:4px;}"
    "p.sub{color:#666;font-size:.85rem;margin-top:0;}"
    "fieldset{border:1px solid #ddd;border-radius:6px;padding:14px 16px;"
              "margin-top:18px;}"
    "legend{font-weight:600;font-size:.9rem;padding:0 6px;}"
    "label{display:block;margin-top:12px;font-size:.85rem;color:#444;}"
    "input{display:block;width:100%;padding:7px 9px;margin-top:3px;"
           "box-sizing:border-box;border:1px solid #bbb;border-radius:4px;"
           "font-size:.95rem;}"
    "input:focus{outline:none;border-color:#4a90e2;box-shadow:0 0 0 2px #c5daf6;}"
    "small{color:#888;font-size:.78rem;}"
    "button{display:block;width:100%%;padding:11px;margin-top:22px;"
            "background:#2c7be5;color:#fff;border:none;border-radius:5px;"
            "font-size:1rem;cursor:pointer;}"
    "button:hover{background:#1a5cb8;}"
    ".note{font-size:.8rem;color:#888;text-align:center;margin-top:10px;}"
    "</style></head><body>"
    "<h1>&#128444; eInk Display Setup</h1>"
    "<p class='sub'>Credentials are saved to flash and never leave the device.</p>"
    "<form method='POST' action='/save'>"
    "<fieldset><legend>WiFi</legend>"
    "<label>Network name (SSID)"
    "<input type='text' name='ssid' value='%s' required autocomplete='off'></label>"
    "<label>Password"
    "<input type='password' name='pass' value='%s' autocomplete='off'></label>"
    "</fieldset>"
    "<fieldset><legend>Google Calendar</legend>"
    "<label>API Key"
    "<input type='text' name='gcal_key' value='%s' autocomplete='off'>"
    "<small>Google Cloud Console &rarr; APIs &amp; Services &rarr; Credentials</small>"
    "</label>"
    "<label>Calendar ID"
    "<input type='text' name='gcal_id' value='%s' autocomplete='off'>"
    "<small>Calendar settings &rarr; Integrate calendar (e.g. you@gmail.com)</small>"
    "</label>"
    "</fieldset>"
    "<button type='submit'>Save &amp; Restart</button>"
    "</form>"
    "<p class='note'>Page auto-closes in ~1&thinsp;min &mdash; opening it extends to 15&thinsp;min.</p>"
    "</body></html>";

static const char *HTML_SAVED =
    "<!DOCTYPE html><html><head><meta charset='UTF-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>Saved</title>"
    "<style>body{font-family:system-ui,sans-serif;max-width:420px;margin:60px auto;"
    "padding:0 20px;text-align:center;}h1{color:#2a7;}p{color:#555;}</style>"
    "</head><body>"
    "<h1>&#10003; Credentials saved</h1>"
    "<p>The device is restarting. Reconnect to your WiFi network "
    "and wait a few seconds.</p>"
    "</body></html>";

/* ── URL decode ─────────────────────────────────────────────────────────── */

/**
 * @brief Decode a URL-encoded string in-place into @p dst.
 * @param dst     Output buffer.
 * @param src     URL-encoded source string.
 * @param dst_len Size of @p dst including null terminator.
 */
static void url_decode(char *dst, const char *src, size_t dst_len)
{
    size_t written = 0;
    while (*src && written < dst_len - 1) {
        if (*src == '%' && src[1] && src[2]) {
            char hex[3] = { src[1], src[2], '\0' };
            dst[written++] = (char)strtol(hex, NULL, 16);
            src += 3;
        } else if (*src == '+') {
            dst[written++] = ' ';
            src++;
        } else {
            dst[written++] = *src++;
        }
    }
    dst[written] = '\0';
}

/**
 * @brief Extract a URL-encoded form field from a POST body.
 *
 * @param body    Full POST body string (null-terminated).
 * @param key     Field name to look for.
 * @param out     Output buffer.
 * @param out_len Size of @p out.
 * @return true if the field was found, false otherwise.
 */
static bool form_field(const char *body, const char *key,
                       char *out, size_t out_len)
{
    char search[32];
    snprintf(search, sizeof(search), "%s=", key);
    const char *p = strstr(body, search);
    if (!p) {
        out[0] = '\0';
        return false;
    }
    p += strlen(search);
    const char *end = strchr(p, '&');
    size_t raw_len  = end ? (size_t)(end - p) : strlen(p);
    if (raw_len >= out_len) raw_len = out_len - 1;

    char raw[POST_BODY_MAX];
    if (raw_len >= sizeof(raw)) raw_len = sizeof(raw) - 1;
    memcpy(raw, p, raw_len);
    raw[raw_len] = '\0';
    url_decode(out, raw, out_len);
    return true;
}

/* ── Timer ──────────────────────────────────────────────────────────────── */

/**
 * @brief Timer expiry callback — unblocks config_server_run().
 */
static void timer_cb(void *arg)
{
    ESP_LOGI(TAG, "Config window expired");
    xSemaphoreGiveFromISR(s_done_sem, NULL);
}

/**
 * @brief (Re-)arm the timer. Called on first page access.
 */
static void extend_timer(void)
{
    if (!s_timer_extended) {
        s_timer_extended = true;
        esp_timer_stop(s_timer);
        esp_timer_start_once(s_timer, TIMEOUT_EXTENDED_US);
        ESP_LOGI(TAG, "Timer extended to 15 minutes");
    }
}

/* ── HTTP handlers ──────────────────────────────────────────────────────── */

/**
 * @brief GET / — serve the configuration form.
 */
static esp_err_t handle_get_root(httpd_req_t *req)
{
    extend_timer();

    /* Load current values to pre-fill the form */
    app_config_t cfg;
    nvs_config_load(&cfg);

    /* Render HTML — allocate on heap since it can be ~2 KB */
    char *page = malloc(4096);
    if (!page) {
        httpd_resp_send_500(req);
        return ESP_OK;
    }
    snprintf(page, 4096, HTML_FORM,
             cfg.wifi_ssid, cfg.wifi_pass, cfg.gcal_key, cfg.gcal_id);

    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, page, HTTPD_RESP_USE_STRLEN);
    free(page);
    return ESP_OK;
}

/**
 * @brief POST /save — parse form data, persist to NVS, restart.
 */
static esp_err_t handle_post_save(httpd_req_t *req)
{
    /* Read POST body */
    int content_len = req->content_len;
    if (content_len <= 0 || content_len >= POST_BODY_MAX) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Body too large");
        return ESP_OK;
    }
    char *body = malloc(content_len + 1);
    if (!body) {
        httpd_resp_send_500(req);
        return ESP_OK;
    }
    int received = httpd_req_recv(req, body, content_len);
    if (received <= 0) {
        free(body);
        httpd_resp_send_500(req);
        return ESP_OK;
    }
    body[received] = '\0';

    /* Parse and save */
    app_config_t cfg;
    nvs_config_load(&cfg);  /* keep any fields not present in the form */
    form_field(body, "ssid",     cfg.wifi_ssid, sizeof(cfg.wifi_ssid));
    form_field(body, "pass",     cfg.wifi_pass, sizeof(cfg.wifi_pass));
    form_field(body, "gcal_key", cfg.gcal_key,  sizeof(cfg.gcal_key));
    form_field(body, "gcal_id",  cfg.gcal_id,   sizeof(cfg.gcal_id));
    free(body);

    nvs_config_save(&cfg);

    /* Respond before restarting */
    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, HTML_SAVED, HTTPD_RESP_USE_STRLEN);

    /* Small delay so the browser receives the response */
    vTaskDelay(pdMS_TO_TICKS(1500));
    esp_restart();

    return ESP_OK; /* unreachable */
}

static const httpd_uri_t URI_GET_ROOT = {
    .uri      = "/",
    .method   = HTTP_GET,
    .handler  = handle_get_root,
};

static const httpd_uri_t URI_POST_SAVE = {
    .uri      = "/save",
    .method   = HTTP_POST,
    .handler  = handle_post_save,
};

/* ── WiFi AP ────────────────────────────────────────────────────────────── */

static void wifi_ap_start(void)
{
    esp_netif_create_default_wifi_ap();

    wifi_init_config_t init_cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init_cfg));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));

    wifi_config_t ap_cfg = {
        .ap = {
            .ssid           = AP_SSID,
            .ssid_len       = sizeof(AP_SSID) - 1,
            .channel        = AP_CHANNEL,
            .authmode       = WIFI_AUTH_OPEN,
            .max_connection = AP_MAX_CONNECTIONS,
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap_cfg));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "AP started — SSID: %s  IP: 192.168.4.1", AP_SSID);
}

static void wifi_ap_stop(void)
{
    esp_wifi_stop();
    esp_wifi_deinit();
}

/* ── HTTP server ────────────────────────────────────────────────────────── */

static void httpd_start_server(void)
{
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.lru_purge_enable = true;

    ESP_ERROR_CHECK(httpd_start(&s_httpd, &cfg));
    httpd_register_uri_handler(s_httpd, &URI_GET_ROOT);
    httpd_register_uri_handler(s_httpd, &URI_POST_SAVE);
    ESP_LOGI(TAG, "HTTP server up on port %d", cfg.server_port);
}

static void httpd_stop_server(void)
{
    if (s_httpd) {
        httpd_stop(s_httpd);
        s_httpd = NULL;
    }
}

/* ── Display notification ───────────────────────────────────────────────── */

/**
 * @brief Post a config-mode screen to the display task.
 */
static void notify_display(void)
{
    render_event_t ev = { .type = RENDER_EVENT_CONFIG_MODE };
    snprintf(ev.config.ap_ssid, sizeof(ev.config.ap_ssid), "%s", AP_SSID);
    snprintf(ev.config.ip_addr, sizeof(ev.config.ip_addr), "192.168.4.1");
    display_task_post_event(&ev);
}

/* ── Public API ─────────────────────────────────────────────────────────── */

void config_server_run(void)
{
    s_done_sem        = xSemaphoreCreateBinary();
    s_timer_extended  = false;

    /* Timer fires when the config window closes */
    const esp_timer_create_args_t timer_args = {
        .callback = timer_cb,
        .name     = "cfg_timer",
    };
    ESP_ERROR_CHECK(esp_timer_create(&timer_args, &s_timer));
    ESP_ERROR_CHECK(esp_timer_start_once(s_timer, TIMEOUT_INITIAL_US));

    wifi_ap_start();
    httpd_start_server();
    notify_display();

    ESP_LOGI(TAG, "Config window open for 1 min — http://192.168.4.1");

    /* Block until the timer fires (or esp_restart() is called on save) */
    xSemaphoreTake(s_done_sem, portMAX_DELAY);

    ESP_LOGI(TAG, "Config window closed — resuming normal boot");
    httpd_stop_server();
    wifi_ap_stop();
    esp_timer_delete(s_timer);
    vSemaphoreDelete(s_done_sem);
    s_timer    = NULL;
    s_done_sem = NULL;
}
