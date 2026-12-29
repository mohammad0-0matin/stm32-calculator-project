/**
 * @file    glcd.h
 * @brief   KS0108 (AMPIRE128X64) 128x64 monochrome GLCD driver.
 *
 * Uses exact CubeMX GPIO macros from main.h. Data pins D0..D7 are
 * non-contiguous on Port B (PB6..PB10, PB12..PB14; PB11 is skipped),
 * so GPIOB->ODR is never written directly.
 */

#ifndef GLCD_H
#define GLCD_H

#include <stdint.h>

/* Display geometry */
#define GLCD_WIDTH         128U
#define GLCD_HEIGHT        64U
#define GLCD_HALF_WIDTH    64U
#define GLCD_PAGES         8U
#define GLCD_CHAR_WIDTH    6U   /* 5 px glyph + 1 px spacing */
#define GLCD_CHAR_WIDTH_2X 12U  /* 2x scaled glyph + 2 px spacing */

/**
 * @brief Chip-select (CS1 / CS2) polarity selection.
 *
 * Set to 0 for active-high CS1/CS2 (standard KS0108B).
 * Set to 1 if Proteus AMPIRE128X64 expects active-low CS1/CS2.
 */
#define GLCD_CS_ACTIVE_LOW 1

void GLCD_Init(void);
void GLCD_Clear(void);
void GLCD_ClearPage(uint8_t page);
void GLCD_DrawHLine(uint8_t page, uint8_t bit_mask);
void GLCD_DrawChar(uint8_t page, uint8_t x, char ch);
void GLCD_DrawString(uint8_t page, uint8_t x, const char *str);
void GLCD_DrawStringCentered(uint8_t page, const char *str);
void GLCD_DrawChar2x(uint8_t page, uint8_t x, char ch);
void GLCD_DrawString2xCentered(uint8_t page, const char *str);

#endif /* GLCD_H */
