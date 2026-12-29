/**
 * @file    calculator.h
 * @brief   Calculator state machine, authentication, EXTI trig handler,
 *          and non-blocking buzzer manager.
 */

#ifndef CALCULATOR_H
#define CALCULATOR_H

#include <stdint.h>

/* Personal project parameters */
#define CALC_STUDENT_NAME     "Matin"
#define CALC_PASSWORD         "1793"
#define CALC_PASSWORD_LEN     4U

/* Non-blocking timing constants (milliseconds via HAL_GetTick()) */
#define CALC_SPLASH_MS        3000U
#define CALC_ERROR_MS         1500U
#define CALC_BEEP_MS          200U
#define CALC_TRIG_DEBOUNCE_MS 200U

/**
 * @brief Initialize GLCD, keypad, buzzer/LED outputs, and enter splash state.
 */
void Calc_Init(void);

/**
 * @brief Non-blocking main-loop tick handler.
 *
 * Updates buzzer timeout, state transitions, keypad input, and deferred
 * EXTI sine/cosine flags. Never calls HAL_Delay().
 */
void Calc_Update(void);

/**
 * @brief Lightweight ISR notification for Sine / Cosine EXTI pushbuttons.
 * @param gpio_pin Pin bitmask passed to HAL_GPIO_EXTI_Callback().
 *
 * Only performs HAL_GetTick() debouncing and sets volatile flags.
 */
void Calc_NotifyTrigInterrupt(uint16_t gpio_pin);

#endif /* CALCULATOR_H */
