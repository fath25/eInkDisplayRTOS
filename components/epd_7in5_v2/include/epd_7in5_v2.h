/**
 * @file epd_7in5_v2.h
 * @brief Waveshare 7.5-inch V2 e-ink display driver.
 *
 * Ported from the Waveshare C library (EPD_7in5_V2 V3.0, 2023-12-18).
 * Changes from the original:
 *  - DEV_Config.h / Debug.h replaced by epd_hal.h
 *  - Display() and Display_Part() take `const UBYTE *` — the framebuffer
 *    is never modified in-place (a temporary line buffer is used instead).
 */

#pragma once

#include "epd_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @defgroup EPD7in5V2 Display Driver
 *  @{
 */

#define EPD_7IN5_V2_WIDTH   800  /**< Panel width  in pixels */
#define EPD_7IN5_V2_HEIGHT  480  /**< Panel height in pixels */

/**
 * @brief Full initialisation (normal refresh speed, ~3 s full refresh).
 * @return 0 on success.
 */
UBYTE EPD_7IN5_V2_Init(void);

/**
 * @brief Fast initialisation — shorter waveform, less contrast.
 * @return 0 on success.
 */
UBYTE EPD_7IN5_V2_Init_Fast(void);

/**
 * @brief Partial-update initialisation.
 * @return 0 on success.
 */
UBYTE EPD_7IN5_V2_Init_Part(void);

/**
 * @brief 4-grey initialisation (screens manufactured after 2023-10-24 only).
 * @return 0 on success.
 */
UBYTE EPD_7IN5_V2_Init_4Gray(void);

/** @brief Clear the panel to white. */
void EPD_7IN5_V2_Clear(void);

/** @brief Clear the panel to black. */
void EPD_7IN5_V2_ClearBlack(void);

/**
 * @brief Push a full framebuffer to the display and trigger a refresh.
 *
 * @param[in] blackimage  Pointer to a 48000-byte (800×480/8) bitmap buffer.
 *                        The buffer is NOT modified.
 */
void EPD_7IN5_V2_Display(const UBYTE *blackimage);

/**
 * @brief Push a rectangular region and trigger a partial refresh.
 *
 * @param[in] blackimage  Source bitmap (full-width stride, cropped region).
 * @param x_start   Left edge of the region (pixels, must be byte-aligned).
 * @param y_start   Top edge of the region.
 * @param x_end     Right edge (exclusive).
 * @param y_end     Bottom edge (exclusive).
 */
void EPD_7IN5_V2_Display_Part(const UBYTE *blackimage,
                               UDOUBLE x_start, UDOUBLE y_start,
                               UDOUBLE x_end,   UDOUBLE y_end);

/**
 * @brief Push a 4-grey framebuffer and trigger a refresh.
 * @param[in] Image  Pointer to the 4-grey encoded bitmap.
 */
void EPD_7IN5_V2_Display_4Gray(const UBYTE *Image);

/**
 * @brief Enter deep-sleep mode.
 *
 * The panel draws near-zero current in deep sleep.
 * Call EPD_7IN5_V2_Init() to wake it.
 */
void EPD_7IN5_V2_Sleep(void);

/** @} */

#ifdef __cplusplus
}
#endif
