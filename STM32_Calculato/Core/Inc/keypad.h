/**
 * @file    keypad.h
 * @brief   Non-blocking, software-debounced 4x4 matrix keypad driver.
 *
 * Uses active-low scanning on Port C:
 *   Outputs (vertical columns): R0..R3 (PC0..PC3)
 *   Inputs  (horizontal rows):  C0..C3 (PC4..PC7, internal pull-up)
 */

#ifndef KEYPAD_H
#define KEYPAD_H

#include <stdint.h>

/** Software debounce window in milliseconds (via HAL_GetTick()). */
#define KEYPAD_DEBOUNCE_MS 30U

/**
 * @brief Initialize keypad output lines to idle state (all HIGH).
 */
void Keypad_Init(void);

/**
 * @brief Non-blocking debounced scan.
 * @return Pressed key character ('0'-'9', '+', '-', '*', '/', '=', 'C'),
 *         or '\0' if no new press event occurred.
 *
 * Triggers once per physical key press (edge-detected after debounce).
 */
char Keypad_Scan(void);

#endif /* KEYPAD_H */
