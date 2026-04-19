/**
 * @file epd_paint.h
 * @brief Framebuffer graphics library for e-ink displays.
 *
 * Provides a software framebuffer with drawing primitives, text rendering,
 * and rotation/mirroring support.  The buffer is always allocated externally
 * (by the display task) and passed to Paint_NewImage().
 *
 * Adapted from Waveshare GUI_Paint V3.2 (2020-07-10).
 * Changes: replaced DEV_Config.h with epd_hal.h (for UBYTE/UWORD/UDOUBLE
 * types and the Debug macro), removed BMP file I/O, removed Chinese font
 * support, added Doxygen documentation.
 */

#pragma once

#include "epd_hal.h"
#include "fonts.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @defgroup EPDPaint Framebuffer Graphics
 *  @{
 */

/* ── Paint context ──────────────────────────────────────────────────────── */

/**
 * @brief Internal state of the paint context.
 *
 * One global instance (@ref Paint) is used. Initialise it with
 * Paint_NewImage() before drawing.
 */
typedef struct {
    UBYTE *Image;        /**< Raw framebuffer pointer.                */
    UWORD  Width;        /**< Logical width  (after rotation).        */
    UWORD  Height;       /**< Logical height (after rotation).        */
    UWORD  WidthMemory;  /**< Physical memory width.                  */
    UWORD  HeightMemory; /**< Physical memory height.                 */
    UWORD  Color;        /**< Background colour used by Paint_Clear() */
    UWORD  Rotate;       /**< Current rotation angle (0/90/180/270).  */
    UWORD  Mirror;       /**< Mirror flags (@ref MIRROR_IMAGE).       */
    UWORD  WidthByte;    /**< Bytes per row = ceil(WidthMemory / 8).  */
    UWORD  HeightByte;   /**< Number of rows in memory.               */
    UWORD  Scale;        /**< Bits per pixel: 2 (B&W) or 4 (grey).   */
} PAINT;

extern PAINT Paint; /**< Global paint context — one per display. */

/* ── Rotation ───────────────────────────────────────────────────────────── */
#define ROTATE_0    0   /**< No rotation (landscape, default). */
#define ROTATE_90   90
#define ROTATE_180  180
#define ROTATE_270  270

/* ── Mirroring ──────────────────────────────────────────────────────────── */
typedef enum {
    MIRROR_NONE       = 0x00, /**< No mirroring.              */
    MIRROR_HORIZONTAL = 0x01, /**< Flip left ↔ right.         */
    MIRROR_VERTICAL   = 0x02, /**< Flip top ↔ bottom.         */
    MIRROR_ORIGIN     = 0x03, /**< Flip on both axes (180°).  */
} MIRROR_IMAGE;
#define MIRROR_IMAGE_DFT MIRROR_NONE

/* ── Colour constants (1-bit B&W) ───────────────────────────────────────── */
#define WHITE  0xFF /**< All pixels off (white on standard e-ink). */
#define BLACK  0x00 /**< All pixels on  (black). */

#define IMAGE_BACKGROUND  WHITE
#define FONT_FOREGROUND   BLACK
#define FONT_BACKGROUND   WHITE

/* ── 4-grey level constants ─────────────────────────────────────────────── */
#define GRAY1  0x03 /**< Darkest grey. */
#define GRAY2  0x02
#define GRAY3  0x01
#define GRAY4  0x00 /**< White (no ink). */

/* ── Dot pixel sizes ────────────────────────────────────────────────────── */
typedef enum {
    DOT_PIXEL_1X1 = 1, DOT_PIXEL_2X2, DOT_PIXEL_3X3, DOT_PIXEL_4X4,
    DOT_PIXEL_5X5,     DOT_PIXEL_6X6, DOT_PIXEL_7X7, DOT_PIXEL_8X8,
} DOT_PIXEL;
#define DOT_PIXEL_DFT  DOT_PIXEL_1X1

/* ── Dot fill style ─────────────────────────────────────────────────────── */
typedef enum {
    DOT_FILL_AROUND = 1, /**< Centre the dot on the coordinate. */
    DOT_FILL_RIGHTUP,    /**< Place dot to the right/up.        */
} DOT_STYLE;
#define DOT_STYLE_DFT  DOT_FILL_AROUND

/* ── Line style ─────────────────────────────────────────────────────────── */
typedef enum {
    LINE_STYLE_SOLID  = 0,
    LINE_STYLE_DOTTED,
} LINE_STYLE;

/* ── Fill mode ──────────────────────────────────────────────────────────── */
typedef enum {
    DRAW_FILL_EMPTY = 0, /**< Draw outline only. */
    DRAW_FILL_FULL,      /**< Fill the interior.  */
} DRAW_FILL;

/* ── Time structure for Paint_DrawTime() ────────────────────────────────── */
typedef struct {
    UWORD  Year;
    UBYTE  Month; /**< 1-12  */
    UBYTE  Day;   /**< 1-31  */
    UBYTE  Hour;  /**< 0-23  */
    UBYTE  Min;   /**< 0-59  */
    UBYTE  Sec;   /**< 0-59  */
} PAINT_TIME;
extern PAINT_TIME sPaint_time;

/* ── Initialisation ─────────────────────────────────────────────────────── */

/**
 * @brief Bind a framebuffer and set image geometry.
 * @param image   Pointer to an externally-allocated byte buffer.
 * @param Width   Physical pixel width of the display.
 * @param Height  Physical pixel height.
 * @param Rotate  Initial rotation (ROTATE_0 … ROTATE_270).
 * @param Color   Initial background colour (WHITE or BLACK).
 */
void Paint_NewImage(UBYTE *image, UWORD Width, UWORD Height,
                    UWORD Rotate, UWORD Color);

/** @brief Switch to a different framebuffer without changing geometry. */
void Paint_SelectImage(UBYTE *image);

/** @brief Change the rotation; call Paint_Clear() afterwards. */
void Paint_SetRotate(UWORD Rotate);

/** @brief Set mirroring mode. */
void Paint_SetMirroring(UBYTE mirror);

/** @brief Set bits-per-pixel scale (2 = B&W, 4 = 4-grey). */
void Paint_SetScale(UBYTE scale);

/** @brief Set an individual pixel in the framebuffer. */
void Paint_SetPixel(UWORD Xpoint, UWORD Ypoint, UWORD Color);

/* ── Clear ──────────────────────────────────────────────────────────────── */

/** @brief Fill the entire framebuffer with @p Color. */
void Paint_Clear(UWORD Color);

/**
 * @brief Fill a rectangular window with @p Color.
 * @param Xstart  Left edge of the window (pixels).
 * @param Ystart  Top edge of the window (pixels).
 * @param Xend    Right edge of the window, exclusive (pixels).
 * @param Yend    Bottom edge of the window, exclusive (pixels).
 * @param Color   Fill colour (WHITE or BLACK).
 */
void Paint_ClearWindows(UWORD Xstart, UWORD Ystart,
                        UWORD Xend,   UWORD Yend, UWORD Color);

/* ── Drawing primitives ─────────────────────────────────────────────────── */

void Paint_DrawPoint(UWORD Xpoint, UWORD Ypoint, UWORD Color,
                     DOT_PIXEL Dot_Pixel, DOT_STYLE Dot_FillWay);

void Paint_DrawLine(UWORD Xstart, UWORD Ystart, UWORD Xend, UWORD Yend,
                    UWORD Color, DOT_PIXEL Line_width, LINE_STYLE Line_Style);

void Paint_DrawRectangle(UWORD Xstart, UWORD Ystart, UWORD Xend, UWORD Yend,
                         UWORD Color, DOT_PIXEL Line_width, DRAW_FILL Draw_Fill);

void Paint_DrawCircle(UWORD X_Center, UWORD Y_Center, UWORD Radius,
                      UWORD Color, DOT_PIXEL Line_width, DRAW_FILL Draw_Fill);

/* ── Text rendering ─────────────────────────────────────────────────────── */

void Paint_DrawChar(UWORD Xstart, UWORD Ystart, const char Ascii_Char,
                    sFONT *Font, UWORD Color_Foreground, UWORD Color_Background);

void Paint_DrawString_EN(UWORD Xstart, UWORD Ystart, const char *pString,
                         sFONT *Font, UWORD Color_Foreground, UWORD Color_Background);

void Paint_DrawNum(UWORD Xpoint, UWORD Ypoint, int32_t Number,
                   sFONT *Font, UWORD Color_Foreground, UWORD Color_Background);

void Paint_DrawTime(UWORD Xstart, UWORD Ystart, PAINT_TIME *pTime,
                    sFONT *Font, UWORD Color_Foreground, UWORD Color_Background);

/* ── Bitmap ─────────────────────────────────────────────────────────────── */

/** @brief Copy a raw bitmap into the framebuffer. */
void Paint_DrawBitMap(const unsigned char *image_buffer);

/** @} */

#ifdef __cplusplus
}
#endif
