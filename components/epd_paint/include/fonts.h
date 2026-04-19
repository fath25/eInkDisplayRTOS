/**
 * @file fonts.h
 * @brief ASCII bitmap font declarations for the epd_paint library.
 *
 * Fonts are pre-rendered bitmaps, one byte per column, MSB first.
 * Available sizes: Font8 (5×8), Font12 (7×12), Font16 (11×16),
 *                  Font20 (14×20), Font24 (17×24).
 *
 * Original source: STMicroelectronics (MIT-licensed).
 */

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @defgroup Fonts Bitmap Font Data
 *  @{
 */

/** Descriptor for a single ASCII bitmap font. */
typedef struct {
    const uint8_t *table;  /**< Glyph bitmap data, packed MSB-first. */
    uint16_t       Width;  /**< Glyph width  in pixels.              */
    uint16_t       Height; /**< Glyph height in pixels.              */
} sFONT;

extern sFONT Font8;   /**<  5 ×  8 px — status labels   */
extern sFONT Font12;  /**<  7 × 12 px — compact text    */
extern sFONT Font16;  /**< 11 × 16 px — body text       */
extern sFONT Font20;  /**< 14 × 20 px — weather info    */
extern sFONT Font24;  /**< 17 × 24 px — clock display   */

/** @} */

#ifdef __cplusplus
}
#endif
