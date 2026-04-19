/**
 * @file epd_7in5_v2.c
 * @brief Waveshare 7.5-inch V2 e-ink display driver implementation.
 *
 * Ported from Waveshare EPD_7in5_V2 V3.0 (2023-12-18).
 * Key change: EPD_7IN5_V2_Display() no longer modifies the caller's buffer —
 * a stack-allocated line buffer is used to send the inverted second plane.
 */

#include "epd_7in5_v2.h"

/* ── Private helpers ────────────────────────────────────────────────────── */

static void EPD_Reset(void)
{
    DEV_Digital_Write(EPD_RST_PIN, 1);
    DEV_Delay_ms(20);
    DEV_Digital_Write(EPD_RST_PIN, 0);
    DEV_Delay_ms(2);
    DEV_Digital_Write(EPD_RST_PIN, 1);
    DEV_Delay_ms(20);
}

static void EPD_SendCommand(UBYTE reg)
{
    DEV_Digital_Write(EPD_DC_PIN, 0);
    DEV_Digital_Write(EPD_CS_PIN, 0);
    DEV_SPI_WriteByte(reg);
    DEV_Digital_Write(EPD_CS_PIN, 1);
}

static void EPD_SendData(UBYTE data)
{
    DEV_Digital_Write(EPD_DC_PIN, 1);
    DEV_Digital_Write(EPD_CS_PIN, 0);
    DEV_SPI_WriteByte(data);
    DEV_Digital_Write(EPD_CS_PIN, 1);
}

static void EPD_SendData2(const UBYTE *data, UDOUBLE len)
{
    DEV_Digital_Write(EPD_DC_PIN, 1);
    DEV_Digital_Write(EPD_CS_PIN, 0);
    DEV_SPI_Write_nByte(data, len);
    DEV_Digital_Write(EPD_CS_PIN, 1);
}

/**
 * @brief Block until the BUSY pin goes HIGH (panel is idle).
 *
 * Uses vTaskDelay internally, so other FreeRTOS tasks run during the wait.
 * A full refresh can take ~3 s; fast / partial refresh ~0.3 s.
 */
static void EPD_WaitUntilIdle(void)
{
    Debug("e-Paper busy\r\n");
    do {
        DEV_Delay_ms(5);
    } while (!DEV_Digital_Read(EPD_BUSY_PIN));
    DEV_Delay_ms(5);
    Debug("e-Paper busy release\r\n");
}

static void EPD_TurnOnDisplay(void)
{
    EPD_SendCommand(0x12); /* DISPLAY REFRESH */
    DEV_Delay_ms(100);
    EPD_WaitUntilIdle();
}

/* ── Initialisation modes ───────────────────────────────────────────────── */

UBYTE EPD_7IN5_V2_Init(void)
{
    EPD_Reset();

    EPD_SendCommand(0x01); /* POWER SETTING */
    EPD_SendData(0x07);
    EPD_SendData(0x07);    /* VGH=20V, VGL=-20V */
    EPD_SendData(0x3f);    /* VDH=15V  */
    EPD_SendData(0x3f);    /* VDL=-15V */

    EPD_SendCommand(0x06); /* Booster Soft Start */
    EPD_SendData(0x17);
    EPD_SendData(0x17);
    EPD_SendData(0x28);
    EPD_SendData(0x17);

    EPD_SendCommand(0x04); /* POWER ON */
    DEV_Delay_ms(100);
    EPD_WaitUntilIdle();

    EPD_SendCommand(0x00); /* PANEL SETTING */
    EPD_SendData(0x1F);    /* KW mode */

    EPD_SendCommand(0x61); /* Resolution */
    EPD_SendData(0x03);    /* source 800 */
    EPD_SendData(0x20);
    EPD_SendData(0x01);    /* gate 480 */
    EPD_SendData(0xE0);

    EPD_SendCommand(0x15);
    EPD_SendData(0x00);

    EPD_SendCommand(0x50); /* VCOM and data interval */
    EPD_SendData(0x10);
    EPD_SendData(0x07);

    EPD_SendCommand(0x60); /* TCON setting */
    EPD_SendData(0x22);

    return 0;
}

UBYTE EPD_7IN5_V2_Init_Fast(void)
{
    EPD_Reset();

    EPD_SendCommand(0x00);
    EPD_SendData(0x1F);

    EPD_SendCommand(0x50);
    EPD_SendData(0x10);
    EPD_SendData(0x07);

    EPD_SendCommand(0x04);
    DEV_Delay_ms(100);
    EPD_WaitUntilIdle();

    EPD_SendCommand(0x06);
    EPD_SendData(0x27);
    EPD_SendData(0x27);
    EPD_SendData(0x18);
    EPD_SendData(0x17);

    EPD_SendCommand(0xE0);
    EPD_SendData(0x02);
    EPD_SendCommand(0xE5);
    EPD_SendData(0x5A);

    return 0;
}

UBYTE EPD_7IN5_V2_Init_Part(void)
{
    EPD_Reset();

    EPD_SendCommand(0x00);
    EPD_SendData(0x1F);

    EPD_SendCommand(0x04);
    DEV_Delay_ms(100);
    EPD_WaitUntilIdle();

    EPD_SendCommand(0xE0);
    EPD_SendData(0x02);
    EPD_SendCommand(0xE5);
    EPD_SendData(0x6E);

    return 0;
}

UBYTE EPD_7IN5_V2_Init_4Gray(void)
{
    EPD_Reset();

    EPD_SendCommand(0x00);
    EPD_SendData(0x1F);

    EPD_SendCommand(0x50);
    EPD_SendData(0x10);
    EPD_SendData(0x07);

    EPD_SendCommand(0x04);
    DEV_Delay_ms(100);
    EPD_WaitUntilIdle();

    EPD_SendCommand(0x06);
    EPD_SendData(0x27);
    EPD_SendData(0x27);
    EPD_SendData(0x18);
    EPD_SendData(0x17);

    EPD_SendCommand(0xE0);
    EPD_SendData(0x02);
    EPD_SendCommand(0xE5);
    EPD_SendData(0x5F);

    return 0;
}

/* ── Clear ──────────────────────────────────────────────────────────────── */

void EPD_7IN5_V2_Clear(void)
{
    const UWORD stride = EPD_7IN5_V2_WIDTH / 8;
    UBYTE line[EPD_7IN5_V2_WIDTH / 8];

    EPD_SendCommand(0x10);
    for (UWORD i = 0; i < stride; i++) line[i] = 0xFF;
    for (UWORD y = 0; y < EPD_7IN5_V2_HEIGHT; y++) EPD_SendData2(line, stride);

    EPD_SendCommand(0x13);
    for (UWORD i = 0; i < stride; i++) line[i] = 0x00;
    for (UWORD y = 0; y < EPD_7IN5_V2_HEIGHT; y++) EPD_SendData2(line, stride);

    EPD_TurnOnDisplay();
}

void EPD_7IN5_V2_ClearBlack(void)
{
    const UWORD stride = EPD_7IN5_V2_WIDTH / 8;
    UBYTE line[EPD_7IN5_V2_WIDTH / 8];

    EPD_SendCommand(0x10);
    for (UWORD i = 0; i < stride; i++) line[i] = 0x00;
    for (UWORD y = 0; y < EPD_7IN5_V2_HEIGHT; y++) EPD_SendData2(line, stride);

    EPD_SendCommand(0x13);
    for (UWORD i = 0; i < stride; i++) line[i] = 0xFF;
    for (UWORD y = 0; y < EPD_7IN5_V2_HEIGHT; y++) EPD_SendData2(line, stride);

    EPD_TurnOnDisplay();
}

/* ── Display functions ──────────────────────────────────────────────────── */

void EPD_7IN5_V2_Display(const UBYTE *blackimage)
{
    const UDOUBLE stride = EPD_7IN5_V2_WIDTH / 8;
    UBYTE inv_line[EPD_7IN5_V2_WIDTH / 8];

    /* First plane: normal image */
    EPD_SendCommand(0x10);
    for (UDOUBLE y = 0; y < EPD_7IN5_V2_HEIGHT; y++) {
        EPD_SendData2(blackimage + y * stride, stride);
    }

    /* Second plane: inverted image — use a temporary line buffer so the
       caller's framebuffer is never modified. */
    EPD_SendCommand(0x13);
    for (UDOUBLE y = 0; y < EPD_7IN5_V2_HEIGHT; y++) {
        for (UDOUBLE x = 0; x < stride; x++) {
            inv_line[x] = ~blackimage[x + y * stride];
        }
        EPD_SendData2(inv_line, stride);
    }

    EPD_TurnOnDisplay();
}

void EPD_7IN5_V2_Display_Part(const UBYTE *blackimage,
                               UDOUBLE x_start, UDOUBLE y_start,
                               UDOUBLE x_end,   UDOUBLE y_end)
{
    const UDOUBLE stride = ((x_end - x_start) % 8 == 0)
                         ? ((x_end - x_start) / 8)
                         : ((x_end - x_start) / 8 + 1);

    EPD_SendCommand(0x50);
    EPD_SendData(0xA9);
    EPD_SendData(0x07);

    EPD_SendCommand(0x91); /* Enter partial mode */
    EPD_SendCommand(0x90); /* Resolution setting */
    EPD_SendData(x_start / 256);
    EPD_SendData(x_start % 256);
    EPD_SendData(x_end   / 256);
    EPD_SendData(x_end   % 256 - 1);
    EPD_SendData(y_start / 256);
    EPD_SendData(y_start % 256);
    EPD_SendData(y_end   / 256);
    EPD_SendData(y_end   % 256 - 1);
    EPD_SendData(0x01);

    EPD_SendCommand(0x13);
    for (UDOUBLE y = 0; y < (y_end - y_start); y++) {
        EPD_SendData2(blackimage + y * stride, stride);
    }

    EPD_TurnOnDisplay();
}

void EPD_7IN5_V2_Display_4Gray(const UBYTE *Image)
{
    UBYTE temp1, temp2, temp3;

    EPD_SendCommand(0x10);
    for (UDOUBLE i = 0; i < 48000; i++) {
        temp3 = 0;
        for (int j = 0; j < 2; j++) {
            temp1 = Image[i * 2 + j];
            for (int k = 0; k < 2; k++) {
                temp2 = temp1 & 0xC0;
                temp3 |= (temp2 == 0x00 || temp2 == 0x80) ? 0x01 : 0x00;
                if (!(j == 1 && k == 1)) temp3 <<= 1;
                temp1 <<= 2;
            }
        }
        EPD_SendData(temp3);
    }

    EPD_SendCommand(0x13);
    for (UDOUBLE i = 0; i < 48000; i++) {
        temp3 = 0;
        for (int j = 0; j < 2; j++) {
            temp1 = Image[i * 2 + j];
            for (int k = 0; k < 2; k++) {
                temp2 = temp1 & 0xC0;
                if      (temp2 == 0xC0) temp3 |= 0x00; /* white */
                else if (temp2 == 0x00) temp3 |= 0x01; /* black */
                else if (temp2 == 0x80) temp3 |= 0x00; /* grey 1 */
                else                    temp3 |= 0x01; /* grey 2 */
                if (!(j == 1 && k == 1)) temp3 <<= 1;
                temp1 <<= 2;
            }
        }
        EPD_SendData(temp3);
    }

    EPD_TurnOnDisplay();
}

/* ── Sleep ──────────────────────────────────────────────────────────────── */

void EPD_7IN5_V2_Sleep(void)
{
    EPD_SendCommand(0x50);
    EPD_SendData(0xF7);
    EPD_SendCommand(0x02); /* Power off */
    EPD_WaitUntilIdle();
    EPD_SendCommand(0x07); /* Deep sleep */
    EPD_SendData(0xA5);
}
