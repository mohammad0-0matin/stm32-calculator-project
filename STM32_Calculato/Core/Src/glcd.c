/**
 * @file    glcd.c
 * @brief   KS0108 (AMPIRE128X64) 128x64 monochrome GLCD driver.
 *
 * Non-contiguous data bus on GPIOB (PB6..PB10, PB12..PB14) is driven
 * bit-by-bit using exact CubeMX HAL macros from main.h.
 */

#include "glcd.h"
#include "font5x7.h"
#include "main.h"
#include <string.h>

/* KS0108 instruction opcodes */
#define KS0108_CMD_DISPLAY_OFF  0x3EU
#define KS0108_CMD_DISPLAY_ON   0x3FU
#define KS0108_CMD_SET_Y_ADDR   0x40U
#define KS0108_CMD_SET_PAGE     0xB8U
#define KS0108_CMD_START_LINE   0xC0U

/* Chip-select logical states according to GLCD_CS_ACTIVE_LOW */
#if GLCD_CS_ACTIVE_LOW
#define GLCD_CS_SELECTED   GPIO_PIN_RESET
#define GLCD_CS_DESELECTED GPIO_PIN_SET
#else
#define GLCD_CS_SELECTED   GPIO_PIN_SET
#define GLCD_CS_DESELECTED GPIO_PIN_RESET
#endif

typedef enum
{
    GLCD_CHIP_NONE = 0,
    GLCD_CHIP_LEFT,
    GLCD_CHIP_RIGHT,
    GLCD_CHIP_BOTH
} GlcdChip_t;

/**
 * @brief Calibrated microsecond NOP delay for 16 MHz HSI clock.
 *
 * Each iteration executes 4 NOPs plus loop overhead (~1 us or slightly more
 * depending on compiler optimization level), safely satisfying KS0108
 * tEW (>= 450 ns) and tCYC (>= 1 us) timing specs in both Debug and Release.
 */
static void glcd_delay_us(uint32_t us)
{
    while (us > 0U)
    {
        __NOP();
        __NOP();
        __NOP();
        __NOP();
        us--;
    }
}

static void glcd_select_chip(GlcdChip_t chip)
{
    GPIO_PinState cs1 = GLCD_CS_DESELECTED;
    GPIO_PinState cs2 = GLCD_CS_DESELECTED;

    if (chip == GLCD_CHIP_LEFT || chip == GLCD_CHIP_BOTH)
    {
        cs1 = GLCD_CS_SELECTED;
    }
    if (chip == GLCD_CHIP_RIGHT || chip == GLCD_CHIP_BOTH)
    {
        cs2 = GLCD_CS_SELECTED;
    }

    HAL_GPIO_WritePin(CS1_2_GPIO_Port, CS1_2_Pin, cs1);
    HAL_GPIO_WritePin(CS2_2_GPIO_Port, CS2_2_Pin, cs2);
}

static void glcd_write_data_bus(uint8_t value)
{
    HAL_GPIO_WritePin(D0_2_GPIO_Port, D0_2_Pin, (value & 0x01U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(D1_2_GPIO_Port, D1_2_Pin, (value & 0x02U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(D2_2_GPIO_Port, D2_2_Pin, (value & 0x04U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(D3_2_GPIO_Port, D3_2_Pin, (value & 0x08U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(D4_2_GPIO_Port, D4_2_Pin, (value & 0x10U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(D5_2_GPIO_Port, D5_2_Pin, (value & 0x20U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(D6_2_GPIO_Port, D6_2_Pin, (value & 0x40U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(D7_2_GPIO_Port, D7_2_Pin, (value & 0x80U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static void glcd_strobe_enable(void)
{
    HAL_GPIO_WritePin(E_2_GPIO_Port, E_2_Pin, GPIO_PIN_SET);
    glcd_delay_us(2U);
    HAL_GPIO_WritePin(E_2_GPIO_Port, E_2_Pin, GPIO_PIN_RESET);
    glcd_delay_us(2U);
}

static void glcd_send_command(GlcdChip_t chip, uint8_t cmd)
{
    glcd_select_chip(chip);
    HAL_GPIO_WritePin(RS_2_GPIO_Port, RS_2_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(RW_2_GPIO_Port, RW_2_Pin, GPIO_PIN_RESET);
    glcd_write_data_bus(cmd);
    glcd_delay_us(1U);
    glcd_strobe_enable();
}

static void glcd_write_data(GlcdChip_t chip, uint8_t data)
{
    glcd_select_chip(chip);
    HAL_GPIO_WritePin(RS_2_GPIO_Port, RS_2_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(RW_2_GPIO_Port, RW_2_Pin, GPIO_PIN_RESET);
    glcd_write_data_bus(data);
    glcd_delay_us(1U);
    glcd_strobe_enable();
}

static void glcd_write_column_byte(uint8_t page, uint8_t x, uint8_t data)
{
    GlcdChip_t chip;
    uint8_t col;

    if (page >= GLCD_PAGES || x >= GLCD_WIDTH)
    {
        return;
    }

    if (x < GLCD_HALF_WIDTH)
    {
        chip = GLCD_CHIP_LEFT;
        col = x;
    }
    else
    {
        chip = GLCD_CHIP_RIGHT;
        col = (uint8_t)(x - GLCD_HALF_WIDTH);
    }

    glcd_send_command(chip, (uint8_t)(KS0108_CMD_SET_PAGE | page));
    glcd_send_command(chip, (uint8_t)(KS0108_CMD_SET_Y_ADDR | col));
    glcd_write_data(chip, data);
}

static const uint8_t *glcd_get_glyph(char ch)
{
    uint8_t code = (uint8_t)ch;

    if (code < FONT5X7_FIRST_CHAR || code > FONT5X7_LAST_CHAR)
    {
        code = (uint8_t)' ';
    }

    return FONT5X7_DATA[code - FONT5X7_FIRST_CHAR];
}

static void glcd_expand_byte_2x(uint8_t src, uint8_t *low_out, uint8_t *high_out)
{
    uint8_t low = 0U;
    uint8_t high = 0U;
    uint8_t i;

    for (i = 0U; i < 4U; i++)
    {
        if ((src & (uint8_t)(1U << i)) != 0U)
        {
            low |= (uint8_t)(0x03U << (i * 2U));
        }
        if ((src & (uint8_t)(1U << (i + 4U))) != 0U)
        {
            high |= (uint8_t)(0x03U << (i * 2U));
        }
    }

    *low_out = low;
    *high_out = high;
}

void GLCD_Init(void)
{
    /* Idle control lines */
    glcd_select_chip(GLCD_CHIP_NONE);
    HAL_GPIO_WritePin(RS_2_GPIO_Port, RS_2_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(RW_2_GPIO_Port, RW_2_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(E_2_GPIO_Port, E_2_Pin, GPIO_PIN_RESET);

    /* Hardware reset pulse (active-low RST_2) */
    HAL_GPIO_WritePin(RST_2_GPIO_Port, RST_2_Pin, GPIO_PIN_RESET);
    glcd_delay_us(2000U);
    HAL_GPIO_WritePin(RST_2_GPIO_Port, RST_2_Pin, GPIO_PIN_SET);
    glcd_delay_us(2000U);

    /* Turn both KS0108 halves ON and reset start line to 0 */
    glcd_send_command(GLCD_CHIP_BOTH, KS0108_CMD_DISPLAY_OFF);
    glcd_send_command(GLCD_CHIP_BOTH, KS0108_CMD_START_LINE);
    glcd_send_command(GLCD_CHIP_BOTH, KS0108_CMD_DISPLAY_ON);

    GLCD_Clear();
}

void GLCD_ClearPage(uint8_t page)
{
    uint8_t col;

    if (page >= GLCD_PAGES)
    {
        return;
    }

    glcd_send_command(GLCD_CHIP_BOTH, (uint8_t)(KS0108_CMD_SET_PAGE | page));
    glcd_send_command(GLCD_CHIP_BOTH, KS0108_CMD_SET_Y_ADDR);

    for (col = 0U; col < GLCD_HALF_WIDTH; col++)
    {
        glcd_write_data(GLCD_CHIP_BOTH, 0x00U);
    }

    glcd_select_chip(GLCD_CHIP_NONE);
}

void GLCD_Clear(void)
{
    uint8_t page;

    for (page = 0U; page < GLCD_PAGES; page++)
    {
        GLCD_ClearPage(page);
    }
}

void GLCD_DrawHLine(uint8_t page, uint8_t bit_mask)
{
    uint8_t col;

    if (page >= GLCD_PAGES)
    {
        return;
    }

    glcd_send_command(GLCD_CHIP_BOTH, (uint8_t)(KS0108_CMD_SET_PAGE | page));
    glcd_send_command(GLCD_CHIP_BOTH, KS0108_CMD_SET_Y_ADDR);

    for (col = 0U; col < GLCD_HALF_WIDTH; col++)
    {
        glcd_write_data(GLCD_CHIP_BOTH, bit_mask);
    }

    glcd_select_chip(GLCD_CHIP_NONE);
}

void GLCD_DrawChar(uint8_t page, uint8_t x, char ch)
{
    const uint8_t *glyph;
    uint8_t i;

    if (page >= GLCD_PAGES || x >= GLCD_WIDTH)
    {
        return;
    }

    glyph = glcd_get_glyph(ch);

    for (i = 0U; i < FONT5X7_WIDTH; i++)
    {
        if ((uint8_t)(x + i) < GLCD_WIDTH)
        {
            glcd_write_column_byte(page, (uint8_t)(x + i), glyph[i]);
        }
    }

    /* 1-pixel inter-character spacing column */
    if ((uint8_t)(x + FONT5X7_WIDTH) < GLCD_WIDTH)
    {
        glcd_write_column_byte(page, (uint8_t)(x + FONT5X7_WIDTH), 0x00U);
    }

    glcd_select_chip(GLCD_CHIP_NONE);
}

void GLCD_DrawString(uint8_t page, uint8_t x, const char *str)
{
    if (str == NULL || page >= GLCD_PAGES)
    {
        return;
    }

    while (*str != '\0' && x < GLCD_WIDTH)
    {
        GLCD_DrawChar(page, x, *str);
        x = (uint8_t)(x + GLCD_CHAR_WIDTH);
        str++;
    }
}

void GLCD_DrawStringCentered(uint8_t page, const char *str)
{
    size_t len;
    uint16_t text_width;
    uint8_t x = 0U;

    if (str == NULL || page >= GLCD_PAGES)
    {
        return;
    }

    len = strlen(str);
    if (len == 0U)
    {
        return;
    }

    text_width = (uint16_t)(len * GLCD_CHAR_WIDTH - 1U);
    if (text_width < GLCD_WIDTH)
    {
        x = (uint8_t)((GLCD_WIDTH - text_width) / 2U);
    }

    GLCD_DrawString(page, x, str);
}

void GLCD_DrawChar2x(uint8_t page, uint8_t x, char ch)
{
    const uint8_t *glyph;
    uint8_t i;
    uint8_t low_byte;
    uint8_t high_byte;
    uint8_t col_x;

    if ((uint8_t)(page + 1U) >= GLCD_PAGES || x >= GLCD_WIDTH)
    {
        return;
    }

    glyph = glcd_get_glyph(ch);

    for (i = 0U; i < FONT5X7_WIDTH; i++)
    {
        glcd_expand_byte_2x(glyph[i], &low_byte, &high_byte);
        col_x = (uint8_t)(x + i * 2U);

        if (col_x < GLCD_WIDTH)
        {
            glcd_write_column_byte(page, col_x, low_byte);
            glcd_write_column_byte((uint8_t)(page + 1U), col_x, high_byte);
        }
        if ((uint8_t)(col_x + 1U) < GLCD_WIDTH)
        {
            glcd_write_column_byte(page, (uint8_t)(col_x + 1U), low_byte);
            glcd_write_column_byte((uint8_t)(page + 1U), (uint8_t)(col_x + 1U), high_byte);
        }
    }

    /* 2-pixel inter-character spacing */
    for (i = 0U; i < 2U; i++)
    {
        col_x = (uint8_t)(x + FONT5X7_WIDTH * 2U + i);
        if (col_x < GLCD_WIDTH)
        {
            glcd_write_column_byte(page, col_x, 0x00U);
            glcd_write_column_byte((uint8_t)(page + 1U), col_x, 0x00U);
        }
    }

    glcd_select_chip(GLCD_CHIP_NONE);
}

void GLCD_DrawString2xCentered(uint8_t page, const char *str)
{
    size_t len;
    uint16_t text_width;
    uint8_t x = 0U;

    if (str == NULL || (uint8_t)(page + 1U) >= GLCD_PAGES)
    {
        return;
    }

    len = strlen(str);
    if (len == 0U)
    {
        return;
    }

    text_width = (uint16_t)(len * GLCD_CHAR_WIDTH_2X - 2U);
    if (text_width < GLCD_WIDTH)
    {
        x = (uint8_t)((GLCD_WIDTH - text_width) / 2U);
    }

    while (*str != '\0' && x < GLCD_WIDTH)
    {
        GLCD_DrawChar2x(page, x, *str);
        x = (uint8_t)(x + GLCD_CHAR_WIDTH_2X);
        str++;
    }
}
