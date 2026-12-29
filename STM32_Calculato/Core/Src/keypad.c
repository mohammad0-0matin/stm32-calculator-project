/**
 * @file    keypad.c
 * @brief   Non-blocking, software-debounced 4x4 matrix keypad driver.
 *
 * Wiring map:
 *   R0 (PC0): 7, 4, 1, ON/C ('C')
 *   R1 (PC1): 8, 5, 2, 0
 *   R2 (PC2): 9, 6, 3, =
 *   R3 (PC3): /, *, -, +
 *
 *   C0 (PC4): 7, 8, 9, /
 *   C1 (PC5): 4, 5, 6, *
 *   C2 (PC6): 1, 2, 3, -
 *   C3 (PC7): ON/C, 0, =, +
 */

#include "keypad.h"
#include "main.h"

#define KEYPAD_SCAN_COUNT 4U
#define KEYPAD_READ_COUNT 4U

typedef struct
{
    GPIO_TypeDef *port;
    uint16_t pin;
} KeypadPin_t;

static const KeypadPin_t s_row_outputs[KEYPAD_SCAN_COUNT] = {
    { R0_GPIO_Port, R0_Pin },
    { R1_GPIO_Port, R1_Pin },
    { R2_GPIO_Port, R2_Pin },
    { R3_GPIO_Port, R3_Pin }
};

static const KeypadPin_t s_col_inputs[KEYPAD_READ_COUNT] = {
    { C0_GPIO_Port, C0_Pin },
    { C1_GPIO_Port, C1_Pin },
    { C2_GPIO_Port, C2_Pin },
    { C3_GPIO_Port, C3_Pin }
};

/* KEYPAD_MAP[R_index][C_index] */
static const char s_keymap[KEYPAD_SCAN_COUNT][KEYPAD_READ_COUNT] = {
    { '7', '4', '1', 'C' }, /* R0 (PC0) */
    { '8', '5', '2', '0' }, /* R1 (PC1) */
    { '9', '6', '3', '=' }, /* R2 (PC2) */
    { '/', '*', '-', '+' }  /* R3 (PC3) */
};

/* Non-blocking software debounce state (matches HAL_GetTick() style) */
static char s_last_raw_key = '\0';
static char s_stable_key = '\0';
static uint32_t s_last_change_tick = 0U;

static void keypad_settle_delay(void)
{
    volatile uint32_t i;
    for (i = 0U; i < 16U; i++)
    {
        __NOP();
    }
}

static char keypad_read_raw(void)
{
    uint8_t r;
    uint8_t c;
    uint8_t k;

    for (r = 0U; r < KEYPAD_SCAN_COUNT; r++)
    {
        /* Drive all output lines HIGH, then pull active line LOW */
        for (k = 0U; k < KEYPAD_SCAN_COUNT; k++)
        {
            HAL_GPIO_WritePin(s_row_outputs[k].port,
                              s_row_outputs[k].pin,
                              (k == r) ? GPIO_PIN_RESET : GPIO_PIN_SET);
        }

        keypad_settle_delay();

        for (c = 0U; c < KEYPAD_READ_COUNT; c++)
        {
            if (HAL_GPIO_ReadPin(s_col_inputs[c].port, s_col_inputs[c].pin) == GPIO_PIN_RESET)
            {
                /* Restore active line HIGH before returning */
                HAL_GPIO_WritePin(s_row_outputs[r].port, s_row_outputs[r].pin, GPIO_PIN_SET);
                return s_keymap[r][c];
            }
        }
    }

    /* Leave all output lines idle HIGH */
    for (k = 0U; k < KEYPAD_SCAN_COUNT; k++)
    {
        HAL_GPIO_WritePin(s_row_outputs[k].port, s_row_outputs[k].pin, GPIO_PIN_SET);
    }

    return '\0';
}

void Keypad_Init(void)
{
    uint8_t r;

    for (r = 0U; r < KEYPAD_SCAN_COUNT; r++)
    {
        HAL_GPIO_WritePin(s_row_outputs[r].port, s_row_outputs[r].pin, GPIO_PIN_SET);
    }

    s_last_raw_key = '\0';
    s_stable_key = '\0';
    s_last_change_tick = HAL_GetTick();
}

char Keypad_Scan(void)
{
    char raw_key = keypad_read_raw();
    uint32_t now = HAL_GetTick();

    if (raw_key != s_last_raw_key)
    {
        s_last_raw_key = raw_key;
        s_last_change_tick = now;
        return '\0';
    }

    if ((now - s_last_change_tick) >= KEYPAD_DEBOUNCE_MS && raw_key != s_stable_key)
    {
        s_stable_key = raw_key;
        if (s_stable_key != '\0')
        {
            return s_stable_key;
        }
    }

    return '\0';
}
