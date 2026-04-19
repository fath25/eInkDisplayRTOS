# eInk Digital Signage — ESP32-C3

A modular digital signage system for a **Waveshare 7.5-inch V2 e-ink display** running on an **ESP32-C3** with FreeRTOS.
The display shows a clock, weather conditions, and calendar events, each managed by an independent FreeRTOS task.

---

## Hardware

| Component | Details |
|---|---|
| MCU | ESP32-C3 |
| Display | Waveshare 7.5" V2 e-ink, 800×480 px, B&W |
| Interface | SPI (4-wire + DC + RST + BUSY) |

Default pin wiring (change via `idf.py menuconfig → EPD HAL`):

| Signal | GPIO |
|---|---|
| MOSI (DIN) | 7 |
| CLK (SCLK) | 6 |
| CS | 10 |
| DC | 4 |
| RST | 5 |
| BUSY | 9 |

---

## Project Structure

```
eInkDisplayRTOS/
├── components/
│   ├── epd_hal/            # Platform HAL: ESP-IDF SPI + GPIO → Waveshare DEV_* API
│   ├── epd_7in5_v2/        # Waveshare 7.5" V2 display driver (ported, const-safe)
│   └── epd_paint/          # Framebuffer graphics: lines, rectangles, text, bitmaps
│
├── main/
│   ├── include/            # Shared types and task prototypes
│   │   ├── app_config.h    # Layout zones, refresh intervals
│   │   ├── render_event.h  # render_event_t — the message type for the render queue
│   │   ├── nvs_config.h    # NVS credential storage API
│   │   ├── config_server_task.h
│   │   ├── display_task.h
│   │   ├── clock_task.h
│   │   ├── weather_task.h
│   │   └── calendar_task.h
│   ├── tasks/              # FreeRTOS task implementations
│   │   ├── nvs_config.c    # NVS init (AES-XTS encryption) + load/save
│   │   ├── config_server_task.c  # Wi-Fi AP + HTTP configuration server
│   │   ├── display_task.c  # Owns framebuffer + render queue, drives panel
│   │   ├── clock_task.c    # Posts time every minute
│   │   ├── weather_task.c  # Posts weather every 30 minutes (stub → HTTP)
│   │   └── calendar_task.c # Posts calendar events every 15 minutes (stub → HTTP)
│   └── main.c              # app_main: init + task startup only
│
├── partitions.csv          # Custom flash partition table (adds nvs_keys partition)
├── sdkconfig.defaults      # Enables NVS encryption + custom partition table
└── Doxyfile                # Doxygen configuration (output → docs/)
```

---

## Architecture

```
┌──────────────────────────────────────────────────────────────┐
│                          app_main                            │
│  nvs_config_init()  →  netif  →  epd_hal_init()             │
│  display_task_start()  →  config_server_run()  →  producers  │
└─────────────────────────┬────────────────────────────────────┘
                          │
           ┌──────────────▼──────────────┐
           │         display_task         │  Priority 5
           │  ┌────────────────────────┐ │
           │  │  48 KB framebuffer     │ │
           │  │  (heap-allocated)      │ │
           │  └────────────────────────┘ │
           │  Blocks on render queue;    │
           │  drains all pending events  │
           │  then calls Display()       │
           └──────────────▲──────────────┘
                          │  render_event_t queue (depth 8)
           ┌──────────────┴──────────────────────────┐
           │                                          │
    ┌──────┴──────┐  ┌──────────────┐  ┌─────────────┴──┐
    │ clock_task  │  │ weather_task │  │ calendar_task  │
    │  Prio 3     │  │  Prio 2      │  │  Prio 2        │
    │  every 1min │  │  every 30min │  │  every 15min   │
    └─────────────┘  └──────────────┘  └────────────────┘
```

### Key design decisions

**Single framebuffer owner** — only `display_task` reads or writes the 48 KB buffer and calls SPI functions. No locking needed.

**Batched refresh** — the display task drains the entire render queue before calling `EPD_7IN5_V2_Display()`, so if clock + weather arrive at the same tick only one ~3 s refresh cycle happens.

**Non-destructive Display()** — the ported driver uses a stack line buffer to send the inverted second SPI plane; the caller's framebuffer is never modified.

---

## Configuration Server

On every boot the device starts a temporary WiFi Access Point and HTTP server so you can update credentials without re-flashing.

| Item | Value |
|---|---|
| WiFi network | `eInk-Config` (open, no password) |
| Configuration URL | `http://192.168.4.1` |
| Initial timeout | 1 minute |
| Extended timeout | 15 minutes (resets on first page load) |

**What you can configure:**
- WiFi SSID and password
- Google Calendar API key
- Google Calendar ID

On form submission the credentials are saved to encrypted NVS flash and the device restarts automatically.  
The config window closes silently if you do nothing — normal operation begins after the timeout.

---

## NVS Encryption

All credentials (WiFi password, Google Calendar API key) are encrypted at rest using **AES-XTS** via ESP-IDF's built-in NVS encryption.

**How it works:**
1. A dedicated `nvs_keys` flash partition stores a 64-byte AES-XTS key pair.
2. On **first boot** `nvs_config_init()` generates a random key with `nvs_flash_generate_keys()` and writes it to `nvs_keys`.
3. On **every subsequent boot** the stored key is loaded and `nvs_flash_secure_init()` initialises NVS with transparent encryption.
4. All `nvs_set_str()` / `nvs_get_str()` calls are automatically encrypted — no application code changes needed.

Enabled via `sdkconfig.defaults`:
```
CONFIG_NVS_ENCRYPTION=y
CONFIG_PARTITION_TABLE_CUSTOM=y
CONFIG_PARTITION_TABLE_CUSTOM_FILENAME="partitions.csv"
```

---

## Display Layout

```
 y=0   ┌─────────────────────────────────────────────────────┐
       │  HH:MM (Font24)        Day Mon DD YYYY (Font20)     │
 y=70  ├─────────────────────────────────────────────────────┤
       │  <condition>  <temp>°C  feels <x>°C  hum<x>% (F16) │
 y=140 ├─────────────────────────────────────────────────────┤
       │  HH:MM  Event title (Font16)                        │
       │  HH:MM  Event title                                 │
       │  …  (up to 7 rows × 40 px each)                    │
 y=480 └─────────────────────────────────────────────────────┘
```

Adjust all zone coordinates in `main/include/app_config.h`.

---

## Build & Flash

**Prerequisites:** ESP-IDF v5.4.0 — source it first:
```bash
source ~/esp/v5.4/esp-idf/export.sh
```

```bash
idf.py menuconfig        # configure pin numbers under "EPD HAL"
idf.py build
idf.py flash monitor
idf.py fullclean         # wipe build artefacts (required after sdkconfig.defaults changes)
```

> **Note:** Run `idf.py fullclean` before the first build to ensure `sdkconfig.defaults`
> (NVS encryption + custom partition table) is applied correctly.

---

## Adding a New Widget

1. Define a data struct in `main/include/render_event.h` and add a tag to `render_event_type_t`.
2. Create `main/tasks/my_widget_task.c` + `main/include/my_widget_task.h`.
3. Add a `static void render_my_widget()` in `display_task.c` and call it in the `switch`.
4. Register the new `.c` file in `main/CMakeLists.txt` under `SRCS`.
5. Call `my_widget_task_start()` from `main.c`.

---

## API Documentation

Generate HTML docs locally with:

```bash
doxygen Doxyfile
open docs/html/index.html
```

---

## Roadmap

- [ ] SNTP time sync
- [ ] Weather — Open-Meteo HTTP GET + cJSON parser
- [ ] Calendar — Google Calendar REST API v3
- [ ] Partial refresh for clock-only updates (reduce flicker)
