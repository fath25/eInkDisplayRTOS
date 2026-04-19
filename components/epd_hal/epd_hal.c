/**
 * @file epd_hal.c
 * @brief ESP32 implementation of the e-ink display HAL.
 *
 * Maps the Waveshare DEV_Config API onto ESP-IDF's spi_master and gpio drivers.
 * CS is managed manually (spics_io_num = -1) so the driver can toggle DC
 * between command and data bytes without re-arbitrating the bus.
 */

#include "epd_hal.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_check.h"

static const char *TAG = "epd_hal";

static spi_device_handle_t s_spi = NULL;

/* ── Private helpers ────────────────────────────────────────────────────── */

/**
 * @brief Configure output and input GPIOs for all display control signals.
 */
static esp_err_t gpio_setup(void)
{
    /* Output pins: CS, DC, RST */
    const gpio_config_t out_cfg = {
        .pin_bit_mask = (1ULL << EPD_CS_PIN)  |
                        (1ULL << EPD_DC_PIN)  |
                        (1ULL << EPD_RST_PIN),
        .mode         = GPIO_MODE_OUTPUT,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&out_cfg), TAG, "Output GPIO config failed");

    /* Input pin: BUSY */
    const gpio_config_t in_cfg = {
        .pin_bit_mask = (1ULL << EPD_BUSY_PIN),
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&in_cfg), TAG, "Input GPIO config failed");

    return ESP_OK;
}

/* ── Public API ─────────────────────────────────────────────────────────── */

esp_err_t epd_hal_init(void)
{
    ESP_RETURN_ON_ERROR(gpio_setup(), TAG, "GPIO setup failed");

    const spi_bus_config_t bus_cfg = {
        .mosi_io_num     = EPD_MOSI_PIN,
        .miso_io_num     = -1,           /* display is write-only */
        .sclk_io_num     = EPD_CLK_PIN,
        .quadwp_io_num   = -1,
        .quadhd_io_num   = -1,
        .max_transfer_sz = 48000,        /* full 800×480 framebuffer row */
    };
    ESP_RETURN_ON_ERROR(
        spi_bus_initialize(SPI2_HOST, &bus_cfg, SPI_DMA_CH_AUTO),
        TAG, "SPI bus init failed");

    const spi_device_interface_config_t dev_cfg = {
        .clock_speed_hz = 10 * 1000 * 1000, /* 10 MHz — safe for long cables */
        .mode           = 0,
        .spics_io_num   = -1,                /* CS toggled manually */
        .queue_size     = 1,
    };
    ESP_RETURN_ON_ERROR(
        spi_bus_add_device(SPI2_HOST, &dev_cfg, &s_spi),
        TAG, "SPI device add failed");

    ESP_LOGI(TAG, "Ready  MOSI=%d CLK=%d CS=%d DC=%d RST=%d BUSY=%d",
             EPD_MOSI_PIN, EPD_CLK_PIN, EPD_CS_PIN,
             EPD_DC_PIN,   EPD_RST_PIN, EPD_BUSY_PIN);
    return ESP_OK;
}

void epd_hal_deinit(void)
{
    if (s_spi) {
        spi_bus_remove_device(s_spi);
        s_spi = NULL;
    }
    spi_bus_free(SPI2_HOST);
}

/* ── GPIO ───────────────────────────────────────────────────────────────── */

void DEV_Digital_Write(UWORD pin, UBYTE value)
{
    gpio_set_level((gpio_num_t)pin, value);
}

UBYTE DEV_Digital_Read(UWORD pin)
{
    return (UBYTE)gpio_get_level((gpio_num_t)pin);
}

/* ── SPI ────────────────────────────────────────────────────────────────── */

void DEV_SPI_WriteByte(UBYTE data)
{
    spi_transaction_t t = {
        .length  = 8,
        .flags   = SPI_TRANS_USE_TXDATA,
        .tx_data = { data },
    };
    spi_device_polling_transmit(s_spi, &t);
}

void DEV_SPI_Write_nByte(const uint8_t *data, uint32_t len)
{
    if (len == 0) {
        return;
    }
    spi_transaction_t t = {
        .length    = len * 8,
        .tx_buffer = data,
    };
    spi_device_polling_transmit(s_spi, &t);
}

/* ── Timing ─────────────────────────────────────────────────────────────── */

void DEV_Delay_ms(UDOUBLE ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));
}
