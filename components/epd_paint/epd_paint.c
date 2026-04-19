/**
 * @file epd_paint.c
 * @brief Framebuffer graphics library for e-ink displays.
 *
 * Adapted from Waveshare GUI_Paint V3.2 (2020-07-10).
 * Platform-specific includes replaced with epd_paint.h (which pulls in
 * epd_hal.h for type aliases and the Debug macro).
 */

#include "epd_paint.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

PAINT      Paint;
PAINT_TIME sPaint_time;

/* ── Initialisation ─────────────────────────────────────────────────────── */

void Paint_NewImage(UBYTE *image, UWORD Width, UWORD Height,
                    UWORD Rotate, UWORD Color)
{
    Paint.Image       = image;
    Paint.WidthMemory = Width;
    Paint.HeightMemory = Height;
    Paint.Color       = Color;
    Paint.Scale       = 2;
    Paint.WidthByte   = (Width % 8 == 0) ? (Width / 8) : (Width / 8 + 1);
    Paint.HeightByte  = Height;
    Paint.Rotate      = Rotate;
    Paint.Mirror      = MIRROR_NONE;

    if (Rotate == ROTATE_0 || Rotate == ROTATE_180) {
        Paint.Width  = Width;
        Paint.Height = Height;
    } else {
        Paint.Width  = Height;
        Paint.Height = Width;
    }
}

void Paint_SelectImage(UBYTE *image)
{
    Paint.Image = image;
}

void Paint_SetRotate(UWORD Rotate)
{
    if (Rotate == ROTATE_0   || Rotate == ROTATE_90  ||
        Rotate == ROTATE_180 || Rotate == ROTATE_270) {
        Debug("Set rotate %d\r\n", Rotate);
        Paint.Rotate = Rotate;
    } else {
        Debug("Rotate must be 0, 90, 180 or 270\r\n");
    }
}

void Paint_SetMirroring(UBYTE mirror)
{
    if (mirror == MIRROR_NONE      || mirror == MIRROR_HORIZONTAL ||
        mirror == MIRROR_VERTICAL  || mirror == MIRROR_ORIGIN) {
        Paint.Mirror = mirror;
    } else {
        Debug("Invalid mirror value\r\n");
    }
}

void Paint_SetScale(UBYTE scale)
{
    if (scale == 2) {
        Paint.Scale     = scale;
        Paint.WidthByte = (Paint.WidthMemory % 8 == 0)
                        ? (Paint.WidthMemory / 8)
                        : (Paint.WidthMemory / 8 + 1);
    } else if (scale == 4) {
        Paint.Scale     = scale;
        Paint.WidthByte = (Paint.WidthMemory % 4 == 0)
                        ? (Paint.WidthMemory / 4)
                        : (Paint.WidthMemory / 4 + 1);
    } else {
        Debug("Scale must be 2 or 4\r\n");
    }
}

/* ── Pixel ──────────────────────────────────────────────────────────────── */

void Paint_SetPixel(UWORD Xpoint, UWORD Ypoint, UWORD Color)
{
    if (Xpoint > Paint.Width || Ypoint > Paint.Height) {
        Debug("Pixel (%d,%d) out of bounds\r\n", Xpoint, Ypoint);
        return;
    }

    UWORD X = Xpoint;
    UWORD Y = Ypoint;

    switch (Paint.Rotate) {
        case ROTATE_0:                                             break;
        case ROTATE_90:  X = Paint.WidthMemory - Ypoint - 1;
                         Y = Xpoint;                             break;
        case ROTATE_180: X = Paint.WidthMemory  - Xpoint - 1;
                         Y = Paint.HeightMemory - Ypoint - 1;   break;
        case ROTATE_270: X = Ypoint;
                         Y = Paint.HeightMemory - Xpoint - 1;   break;
        default:         return;
    }

    switch (Paint.Mirror) {
        case MIRROR_NONE:                                          break;
        case MIRROR_HORIZONTAL: X = Paint.WidthMemory  - X - 1; break;
        case MIRROR_VERTICAL:   Y = Paint.HeightMemory - Y - 1; break;
        case MIRROR_ORIGIN:     X = Paint.WidthMemory  - X - 1;
                                Y = Paint.HeightMemory - Y - 1; break;
        default:                return;
    }

    if (X >= Paint.WidthMemory || Y >= Paint.HeightMemory) {
        Debug("Transformed pixel (%d,%d) out of memory\r\n", X, Y);
        return;
    }

    if (Paint.Scale == 2) {
        UDOUBLE addr  = X / 8 + Y * Paint.WidthByte;
        UBYTE   rdata = Paint.Image[addr];
        Paint.Image[addr] = (Color == BLACK)
                          ? (rdata & ~(0x80 >> (X % 8)))
                          : (rdata |  (0x80 >> (X % 8)));
    } else if (Paint.Scale == 4) {
        UDOUBLE addr  = X / 4 + Y * Paint.WidthByte;
        UBYTE   c     = Color % 4;
        UBYTE   rdata = Paint.Image[addr];
        rdata &= ~(0xC0 >> ((X % 4) * 2));
        Paint.Image[addr] = rdata | ((c << 6) >> ((X % 4) * 2));
    }
}

/* ── Clear ──────────────────────────────────────────────────────────────── */

void Paint_Clear(UWORD Color)
{
    for (UWORD y = 0; y < Paint.HeightByte; y++) {
        for (UWORD x = 0; x < Paint.WidthByte; x++) {
            UDOUBLE addr = x + y * Paint.WidthByte;
            if (Paint.Scale == 2) {
                Paint.Image[addr] = Color;
            } else {
                Paint.Image[addr] = (Color << 6) | (Color << 4)
                                  | (Color << 2) |  Color;
            }
        }
    }
}

void Paint_ClearWindows(UWORD Xstart, UWORD Ystart,
                        UWORD Xend,   UWORD Yend, UWORD Color)
{
    for (UWORD y = Ystart; y < Yend; y++) {
        for (UWORD x = Xstart; x < Xend; x++) {
            Paint_SetPixel(x, y, Color);
        }
    }
}

/* ── Drawing primitives ─────────────────────────────────────────────────── */

void Paint_DrawPoint(UWORD Xpoint, UWORD Ypoint, UWORD Color,
                     DOT_PIXEL Dot_Pixel, DOT_STYLE Dot_Style)
{
    if (Xpoint > Paint.Width || Ypoint > Paint.Height) {
        Debug("DrawPoint out of range\r\n");
        return;
    }

    int16_t xd, yd;
    if (Dot_Style == DOT_FILL_AROUND) {
        for (xd = 0; xd < 2 * Dot_Pixel - 1; xd++) {
            for (yd = 0; yd < 2 * Dot_Pixel - 1; yd++) {
                if (Xpoint + xd - Dot_Pixel < 0 || Ypoint + yd - Dot_Pixel < 0) break;
                Paint_SetPixel(Xpoint + xd - Dot_Pixel,
                               Ypoint + yd - Dot_Pixel, Color);
            }
        }
    } else {
        for (xd = 0; xd < Dot_Pixel; xd++) {
            for (yd = 0; yd < Dot_Pixel; yd++) {
                Paint_SetPixel(Xpoint + xd - 1, Ypoint + yd - 1, Color);
            }
        }
    }
}

void Paint_DrawLine(UWORD Xstart, UWORD Ystart, UWORD Xend, UWORD Yend,
                    UWORD Color, DOT_PIXEL Line_width, LINE_STYLE Line_Style)
{
    if (Xstart > Paint.Width || Ystart > Paint.Height ||
        Xend   > Paint.Width || Yend   > Paint.Height) {
        Debug("DrawLine out of range\r\n");
        return;
    }

    UWORD xp = Xstart, yp = Ystart;
    int dx = (int)Xend - (int)Xstart >= 0 ? Xend - Xstart : Xstart - Xend;
    int dy = (int)Yend - (int)Ystart <= 0 ? Yend - Ystart : Ystart - Yend;
    int xstep = (Xstart < Xend) ? 1 : -1;
    int ystep = (Ystart < Yend) ? 1 : -1;
    int err   = dx + dy;
    char dot_count = 0;

    for (;;) {
        dot_count++;
        if (Line_Style == LINE_STYLE_DOTTED && dot_count % 3 == 0) {
            Paint_DrawPoint(xp, yp, IMAGE_BACKGROUND, Line_width, DOT_STYLE_DFT);
            dot_count = 0;
        } else {
            Paint_DrawPoint(xp, yp, Color, Line_width, DOT_STYLE_DFT);
        }
        if (2 * err >= dy) {
            if (xp == Xend) break;
            err += dy;
            xp  += xstep;
        }
        if (2 * err <= dx) {
            if (yp == Yend) break;
            err += dx;
            yp  += ystep;
        }
    }
}

void Paint_DrawRectangle(UWORD Xstart, UWORD Ystart, UWORD Xend, UWORD Yend,
                         UWORD Color, DOT_PIXEL Line_width, DRAW_FILL Draw_Fill)
{
    if (Xstart > Paint.Width || Ystart > Paint.Height ||
        Xend   > Paint.Width || Yend   > Paint.Height) {
        Debug("DrawRectangle out of range\r\n");
        return;
    }

    if (Draw_Fill == DRAW_FILL_FULL) {
        for (UWORD y = Ystart; y < Yend; y++) {
            Paint_DrawLine(Xstart, y, Xend, y, Color, Line_width, LINE_STYLE_SOLID);
        }
    } else {
        Paint_DrawLine(Xstart, Ystart, Xend,   Ystart, Color, Line_width, LINE_STYLE_SOLID);
        Paint_DrawLine(Xstart, Ystart, Xstart, Yend,   Color, Line_width, LINE_STYLE_SOLID);
        Paint_DrawLine(Xend,   Yend,   Xend,   Ystart, Color, Line_width, LINE_STYLE_SOLID);
        Paint_DrawLine(Xend,   Yend,   Xstart, Yend,   Color, Line_width, LINE_STYLE_SOLID);
    }
}

void Paint_DrawCircle(UWORD Xc, UWORD Yc, UWORD Radius,
                      UWORD Color, DOT_PIXEL Line_width, DRAW_FILL Draw_Fill)
{
    if (Xc > Paint.Width || Yc > Paint.Height) {
        Debug("DrawCircle centre out of range\r\n");
        return;
    }

    int16_t x = 0, y = (int16_t)Radius;
    int16_t esp = 3 - ((int16_t)Radius << 1);

    if (Draw_Fill == DRAW_FILL_FULL) {
        while (x <= y) {
            for (int16_t s = x; s <= y; s++) {
                Paint_DrawPoint(Xc + x, Yc + s, Color, DOT_PIXEL_DFT, DOT_STYLE_DFT);
                Paint_DrawPoint(Xc - x, Yc + s, Color, DOT_PIXEL_DFT, DOT_STYLE_DFT);
                Paint_DrawPoint(Xc - s, Yc + x, Color, DOT_PIXEL_DFT, DOT_STYLE_DFT);
                Paint_DrawPoint(Xc - s, Yc - x, Color, DOT_PIXEL_DFT, DOT_STYLE_DFT);
                Paint_DrawPoint(Xc - x, Yc - s, Color, DOT_PIXEL_DFT, DOT_STYLE_DFT);
                Paint_DrawPoint(Xc + x, Yc - s, Color, DOT_PIXEL_DFT, DOT_STYLE_DFT);
                Paint_DrawPoint(Xc + s, Yc - x, Color, DOT_PIXEL_DFT, DOT_STYLE_DFT);
                Paint_DrawPoint(Xc + s, Yc + x, Color, DOT_PIXEL_DFT, DOT_STYLE_DFT);
            }
            esp += (esp < 0) ? 4 * x + 6 : 10 + 4 * (x - y--);
            x++;
        }
    } else {
        while (x <= y) {
            Paint_DrawPoint(Xc + x, Yc + y, Color, Line_width, DOT_STYLE_DFT);
            Paint_DrawPoint(Xc - x, Yc + y, Color, Line_width, DOT_STYLE_DFT);
            Paint_DrawPoint(Xc - y, Yc + x, Color, Line_width, DOT_STYLE_DFT);
            Paint_DrawPoint(Xc - y, Yc - x, Color, Line_width, DOT_STYLE_DFT);
            Paint_DrawPoint(Xc - x, Yc - y, Color, Line_width, DOT_STYLE_DFT);
            Paint_DrawPoint(Xc + x, Yc - y, Color, Line_width, DOT_STYLE_DFT);
            Paint_DrawPoint(Xc + y, Yc - x, Color, Line_width, DOT_STYLE_DFT);
            Paint_DrawPoint(Xc + y, Yc + x, Color, Line_width, DOT_STYLE_DFT);
            esp += (esp < 0) ? 4 * x + 6 : 10 + 4 * (x - y--);
            x++;
        }
    }
}

/* ── Text rendering ─────────────────────────────────────────────────────── */

void Paint_DrawChar(UWORD Xstart, UWORD Ystart, const char Ascii_Char,
                    sFONT *Font, UWORD Color_Foreground, UWORD Color_Background)
{
    if (Xstart > Paint.Width || Ystart > Paint.Height) {
        Debug("DrawChar out of range\r\n");
        return;
    }

    uint32_t offset = (Ascii_Char - ' ') * Font->Height
                    * (Font->Width / 8 + (Font->Width % 8 ? 1 : 0));
    const unsigned char *ptr = &Font->table[offset];

    for (UWORD page = 0; page < Font->Height; page++) {
        for (UWORD col = 0; col < Font->Width; col++) {
            if (FONT_BACKGROUND == Color_Background) {
                if (*ptr & (0x80 >> (col % 8)))
                    Paint_SetPixel(Xstart + col, Ystart + page, Color_Foreground);
            } else {
                if (*ptr & (0x80 >> (col % 8)))
                    Paint_SetPixel(Xstart + col, Ystart + page, Color_Foreground);
                else
                    Paint_SetPixel(Xstart + col, Ystart + page, Color_Background);
            }
            if (col % 8 == 7) ptr++;
        }
        if (Font->Width % 8 != 0) ptr++;
    }
}

void Paint_DrawString_EN(UWORD Xstart, UWORD Ystart, const char *pString,
                         sFONT *Font, UWORD Color_Foreground, UWORD Color_Background)
{
    if (Xstart > Paint.Width || Ystart > Paint.Height) {
        Debug("DrawString_EN out of range\r\n");
        return;
    }

    UWORD xp = Xstart, yp = Ystart;

    while (*pString != '\0') {
        if (xp + Font->Width > Paint.Width) {
            xp  = Xstart;
            yp += Font->Height;
        }
        if (yp + Font->Height > Paint.Height) {
            xp = Xstart;
            yp = Ystart;
        }
        Paint_DrawChar(xp, yp, *pString, Font, Color_Foreground, Color_Background);
        pString++;
        xp += Font->Width;
    }
}

void Paint_DrawNum(UWORD Xpoint, UWORD Ypoint, int32_t Number,
                   sFONT *Font, UWORD Color_Foreground, UWORD Color_Background)
{
    #define NUM_BUF_LEN 12
    char str[NUM_BUF_LEN] = {0};
    char rev[NUM_BUF_LEN] = {0};
    int  i = 0, j = 0;
    int32_t n = Number;

    if (n < 0) { str[j++] = '-'; n = -n; }
    do { rev[i++] = (char)('0' + n % 10); n /= 10; } while (n);
    while (i-- > 0) str[j++] = rev[i + 1]; /* un-reverse */

    Paint_DrawString_EN(Xpoint, Ypoint, str, Font, Color_Foreground, Color_Background);
    #undef NUM_BUF_LEN
}

void Paint_DrawTime(UWORD Xstart, UWORD Ystart, PAINT_TIME *pTime,
                    sFONT *Font, UWORD Color_Foreground, UWORD Color_Background)
{
    const uint8_t digits[] = {'0','1','2','3','4','5','6','7','8','9'};
    UWORD dx = Font->Width;

    Paint_DrawChar(Xstart,                         Ystart, digits[pTime->Hour / 10], Font, Color_Background, Color_Foreground);
    Paint_DrawChar(Xstart + dx,                    Ystart, digits[pTime->Hour % 10], Font, Color_Background, Color_Foreground);
    Paint_DrawChar(Xstart + dx + dx/4 + dx/2,      Ystart, ':',                      Font, Color_Background, Color_Foreground);
    Paint_DrawChar(Xstart + dx*2 + dx/2,           Ystart, digits[pTime->Min / 10],  Font, Color_Background, Color_Foreground);
    Paint_DrawChar(Xstart + dx*3 + dx/2,           Ystart, digits[pTime->Min % 10],  Font, Color_Background, Color_Foreground);
    Paint_DrawChar(Xstart + dx*4 + dx/2 - dx/4,   Ystart, ':',                      Font, Color_Background, Color_Foreground);
    Paint_DrawChar(Xstart + dx*5,                  Ystart, digits[pTime->Sec / 10],  Font, Color_Background, Color_Foreground);
    Paint_DrawChar(Xstart + dx*6,                  Ystart, digits[pTime->Sec % 10],  Font, Color_Background, Color_Foreground);
}

/* ── Bitmap ─────────────────────────────────────────────────────────────── */

void Paint_DrawBitMap(const unsigned char *image_buffer)
{
    for (UWORD y = 0; y < Paint.HeightByte; y++) {
        for (UWORD x = 0; x < Paint.WidthByte; x++) {
            UDOUBLE addr = x + y * Paint.WidthByte;
            Paint.Image[addr] = image_buffer[addr];
        }
    }
}
