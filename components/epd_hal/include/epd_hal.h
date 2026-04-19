/**
 * @file epd_hal.h
 * @brief Hardware Abstraction Layer for the e-ink display on ESP32.
 *
 * Provides the low-level GPIO and SPI primitives used by the display driver
 * (epd_7in5_v2).  All function names mirror the Waveshare DEV_Config API so
 * the upstream driver source can be ported with minimal changes.
 *
 * Configure pin assignments via `idf.py menuconfig` → EPD HAL.
 */

#pragma once

#include <stdint.h>
#include "esp_err.h"
#include "esp_log.h"
#include "sdkconfig.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── Type aliases (Waveshare convention) ────────────────────────────────── */

typedef uint8_t  UBYTE;   /**< Unsigned 8-bit  */
typedef uint16_t UWORD;   /**< Unsigned 16-bit */
typedef uint32_t UDOUBLE; /**< Unsigned 32-bit */

/* ── Pin assignments (from Kconfig) ────────────────────────────────────── */

#define EPD_MOSI_PIN  CONFIG_EPD_MOSI_PIN  /**< SPI MOSI  */
#define EPD_CLK_PIN   CONFIG_EPD_CLK_PIN   /**< SPI Clock */
#define EPD_CS_PIN    CONFIG_EPD_CS_PIN    /**< SPI CS (manual) */
#define EPD_DC_PIN    CONFIG_EPD_DC_PIN    /**< Data / Command select */
#define EPD_RST_PIN   CONFIG_EPD_RST_PIN   /**< Hardware reset (active LOW) */
#define EPD_BUSY_PIN  CONFIG_EPD_BUSY_PIN  /**< Busy signal (HIGH = busy) */

/* ── Debug logging ──────────────────────────────────────────────────────── */

/** Driver debug messages — visible only when log level is set to VERBOSE. */
#define Debug(fmt, ...) ESP_LOGV("EPD_DRV", fmt, ##__VA_ARGS__)

/* ── Lifecycle ──────────────────────────────────────────────────────────── */

/**
 * @brief Initialise the SPI bus and all display control GPIOs.
 *
 * Must be called once from app_main before any other display function.
 * Configures SPI2_HOST at 10 MHz with DMA enabled.
 *
 * @return ESP_OK on success, or an esp_err_t code on failure.
 */
esp_err_t epd_hal_init(void);

/**
 * @brief Release the SPI bus and device handle.
 *
 * Call this only if you need to reconfigure the SPI bus at runtime.
 */
void epd_hal_deinit(void);

/* ── GPIO ───────────────────────────────────────────────────────────────── */

/**
 * @brief Set a GPIO pin level.
 * @param pin   GPIO number.
 * @param value 0 = LOW, 1 = HIGH.
 */
void DEV_Digital_Write(UWORD pin, UBYTE value);

/**
 * @brief Read a GPIO pin level.
 * @param pin GPIO number.
 * @return 0 = LOW, 1 = HIGH.
 */
UBYTE DEV_Digital_Read(UWORD pin);

/* ── SPI ────────────────────────────────────────────────────────────────── */

/**
 * @brief Transmit a single byte over SPI.
 * @param data Byte to send.
 */
void DEV_SPI_WriteByte(UBYTE data);

/**
 * @brief Transmit a block of bytes over SPI (DMA-backed).
 * @param data Pointer to the data buffer.
 * @param len  Number of bytes to send.
 */
void DEV_SPI_Write_nByte(const uint8_t *data, uint32_t len);

/* ── Timing ─────────────────────────────────────────────────────────────── */

/**
 * @brief Delay for the given number of milliseconds.
 *
 * Calls vTaskDelay internally, so other FreeRTOS tasks can run during the wait.
 *
 * @param ms Milliseconds to delay.
 */
void DEV_Delay_ms(UDOUBLE ms);

#ifdef __cplusplus
}
#endif
