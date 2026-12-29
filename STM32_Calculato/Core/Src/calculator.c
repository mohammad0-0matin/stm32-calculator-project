/**
 * @file    calculator.c
 * @brief   Calculator state machine, password lock, fixed-point formatting,
 *          EXTI sine/cosine processing, and non-blocking buzzer control.
 */

#include "calculator.h"
#include "glcd.h"
#include "keypad.h"
#include "main.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define CALC_PI_F            3.14159265f
#define CALC_DEG_TO_RAD_F    (CALC_PI_F / 180.0f)
#define CALC_MAX_INPUT_LEN   9U   /* Fits cleanly inside int32_t and float */
#define CALC_SCREEN_CHARS    21U  /* 128 px / 6 px per glyph */
#define CALC_EXPR_BUF_SIZE   32U  /* Holds full op1 + op + op2 + NUL without truncation */
#define CALC_LINE_BUF_SIZE   22U  /* 21 visible chars + NUL */
#define CALC_MAX_FIXED_ABS   9999999.0f

/* GLCD layout (8 pages total: 0..7) */
#define PAGE_HEADER          0U
#define PAGE_SEP_TOP         1U
#define PAGE_EXPR            2U
#define PAGE_SEP_MID         4U
#define PAGE_RESULT          5U
#define PAGE_FOOTER          7U

typedef enum
{
    CALC_STATE_SPLASH = 0,
    CALC_STATE_PASSWORD,
    CALC_STATE_PWD_ERROR,
    CALC_STATE_CALC
} CalcState_t;

typedef enum
{
    INPUT_FIRST = 0,
    INPUT_SECOND,
    INPUT_RESULT
} CalcInputMode_t;

typedef enum
{
    TRIG_NONE = 0,
    TRIG_SIN,
    TRIG_COS
} CalcTrig_t;

/* Main state machine */
static CalcState_t s_state = CALC_STATE_SPLASH;
static uint32_t s_state_tick = 0U;

/* Non-blocking buzzer state */
static uint8_t s_buzzer_active = 0U;
static uint32_t s_buzzer_start_tick = 0U;

/* Password input state */
static char s_pwd_buf[CALC_PASSWORD_LEN + 1U];
static uint8_t s_pwd_len = 0U;

/* Calculator state */
static CalcInputMode_t s_input_mode = INPUT_FIRST;
static char s_num_buf[CALC_MAX_INPUT_LEN + 2U]; /* Optional '-' + digits + NUL */
static uint8_t s_num_len = 0U;
static float s_op1 = 0.0f;
static float s_last_result = 0.0f;
static char s_operator = '\0';
static uint8_t s_has_error = 0U;
static char s_expr_line[CALC_EXPR_BUF_SIZE];
static char s_result_line[CALC_LINE_BUF_SIZE];

/* Deferred EXTI flags (written in ISR, consumed in main loop) */
static volatile uint8_t s_sin_flag = 0U;
static volatile uint8_t s_cos_flag = 0U;
static volatile uint32_t s_sin_last_tick = 0U;
static volatile uint32_t s_cos_last_tick = 0U;

/* -------------------------------------------------------------------------- */
/* Non-blocking buzzer manager                                                */
/* -------------------------------------------------------------------------- */

static void calc_buzzer_beep(void)
{
    HAL_GPIO_WritePin(Buzzer_GPIO_Port, Buzzer_Pin, GPIO_PIN_SET);
    s_buzzer_active = 1U;
    s_buzzer_start_tick = HAL_GetTick();
}

static void calc_buzzer_update(void)
{
    if (s_buzzer_active != 0U && (HAL_GetTick() - s_buzzer_start_tick) >= CALC_BEEP_MS)
    {
        HAL_GPIO_WritePin(Buzzer_GPIO_Port, Buzzer_Pin, GPIO_PIN_RESET);
        s_buzzer_active = 0U;
    }
}

/* -------------------------------------------------------------------------- */
/* Number parsing and formatting (no sprintf "%f" dependency)                 */
/* -------------------------------------------------------------------------- */

/**
 * @brief Format a float with exactly 2 decimal places using integer scaling.
 *
 * Uses roundf(value * 100.0f) to avoid newlib-nano float printf issues.
 * Properly handles negative values (including -0.xx) and suppresses "-0.00".
 *
 * @return 1 on success, 0 if magnitude exceeds safe int32_t range.
 */
static uint8_t calc_format_fixed2(float value, char *buf, size_t buf_size)
{
    int32_t scaled;
    uint8_t is_neg = 0U;
    uint32_t abs_scaled;
    uint32_t int_part;
    uint32_t frac_part;

    if (fabsf(value) > CALC_MAX_FIXED_ABS || isnan(value) || isinf(value))
    {
        return 0U;
    }

    scaled = (int32_t)roundf(value * 100.0f);

    if (scaled < 0)
    {
        is_neg = 1U;
        abs_scaled = (uint32_t)(-scaled);
    }
    else
    {
        abs_scaled = (uint32_t)scaled;
    }

    int_part = abs_scaled / 100U;
    frac_part = abs_scaled % 100U;

    if (is_neg != 0U)
    {
        snprintf(buf, buf_size, "-%lu.%02lu",
                 (unsigned long)int_part, (unsigned long)frac_part);
    }
    else
    {
        snprintf(buf, buf_size, "%lu.%02lu",
                 (unsigned long)int_part, (unsigned long)frac_part);
    }

    return 1U;
}

/**
 * @brief Format operand/result cleanly: integer if exact, else 2 decimals.
 */
static uint8_t calc_format_compact(float value, char *buf, size_t buf_size)
{
    float rounded;

    if (fabsf(value) > CALC_MAX_FIXED_ABS || isnan(value) || isinf(value))
    {
        return 0U;
    }

    rounded = roundf(value);
    if (fabsf(value - rounded) < 0.0005f)
    {
        int32_t int_val = (int32_t)rounded;
        snprintf(buf, buf_size, "%ld", (long)int_val);
        return 1U;
    }

    return calc_format_fixed2(value, buf, buf_size);
}

static float calc_parse_buffer(const char *str)
{
    uint8_t is_neg = 0U;
    int32_t acc = 0;

    if (str == NULL || str[0] == '\0')
    {
        return 0.0f;
    }

    if (*str == '-')
    {
        is_neg = 1U;
        str++;
    }

    while (*str >= '0' && *str <= '9')
    {
        acc = (acc * 10) + (int32_t)(*str - '0');
        str++;
    }

    return (is_neg != 0U) ? (float)(-acc) : (float)acc;
}

static uint8_t calc_buffer_has_digits(void)
{
    if (s_num_len == 0U)
    {
        return 0U;
    }
    if (s_num_len == 1U && s_num_buf[0] == '-')
    {
        return 0U;
    }
    return 1U;
}

static void calc_clear_num_buf(void)
{
    s_num_buf[0] = '\0';
    s_num_len = 0U;
}

/* -------------------------------------------------------------------------- */
/* Screen rendering helpers                                                   */
/* -------------------------------------------------------------------------- */

static void calc_draw_splash_screen(void)
{
    GLCD_Clear();
    GLCD_DrawString2xCentered(2U, CALC_STUDENT_NAME);
    GLCD_DrawStringCentered(6U, "STM32 Calculator");
}

static void calc_draw_password_mask(void)
{
    char mask[16];
    uint8_t i;
    uint8_t pos = 0U;

    mask[pos++] = '[';
    mask[pos++] = ' ';
    for (i = 0U; i < CALC_PASSWORD_LEN; i++)
    {
        mask[pos++] = (i < s_pwd_len) ? '*' : '_';
        mask[pos++] = ' ';
    }
    mask[pos++] = ']';
    mask[pos] = '\0';

    GLCD_ClearPage(3U);
    GLCD_DrawStringCentered(3U, mask);
}

static void calc_enter_password_screen(void)
{
    s_pwd_len = 0U;
    s_pwd_buf[0] = '\0';
    s_state = CALC_STATE_PASSWORD;
    s_state_tick = HAL_GetTick();

    GLCD_Clear();
    GLCD_DrawStringCentered(1U, "Enter Password:");
    calc_draw_password_mask();
    GLCD_DrawStringCentered(6U, "ON/C: Clear");
}

static void calc_draw_calc_layout(void)
{
    GLCD_Clear();
    GLCD_DrawString(PAGE_HEADER, 0U, "Calculator");
    GLCD_DrawHLine(PAGE_SEP_TOP, 0x18U);
    GLCD_DrawHLine(PAGE_SEP_MID, 0x04U);
    GLCD_DrawStringCentered(PAGE_FOOTER, "ON/C:Clear SIN/COS");
}

static void calc_render_calc_lines(void)
{
    size_t expr_len = strlen(s_expr_line);
    const char *visible_expr = s_expr_line;

    if (expr_len > CALC_SCREEN_CHARS)
    {
        visible_expr = &s_expr_line[expr_len - CALC_SCREEN_CHARS];
    }

    GLCD_ClearPage(PAGE_EXPR);
    GLCD_DrawString(PAGE_EXPR, 0U, visible_expr);

    GLCD_ClearPage(PAGE_RESULT);
    GLCD_DrawString(PAGE_RESULT, 0U, s_result_line);
}

static void calc_reset_expression(void)
{
    calc_clear_num_buf();
    s_input_mode = INPUT_FIRST;
    s_op1 = 0.0f;
    s_last_result = 0.0f;
    s_operator = '\0';
    s_has_error = 0U;
    snprintf(s_expr_line, sizeof(s_expr_line), "0");
    s_result_line[0] = '\0';
    calc_render_calc_lines();
}

static void calc_update_live_expr(void)
{
    char op1_str[16];

    if (s_input_mode == INPUT_FIRST)
    {
        if (s_num_len > 0U)
        {
            snprintf(s_expr_line, sizeof(s_expr_line), "%s", s_num_buf);
        }
        else
        {
            snprintf(s_expr_line, sizeof(s_expr_line), "0");
        }
        s_result_line[0] = '\0';
    }
    else if (s_input_mode == INPUT_SECOND)
    {
        if (calc_format_compact(s_op1, op1_str, sizeof(op1_str)) == 0U)
        {
            snprintf(op1_str, sizeof(op1_str), "ERR");
        }
        snprintf(s_expr_line, sizeof(s_expr_line), "%s%c%s",
                 op1_str, s_operator, s_num_buf);
        s_result_line[0] = '\0';
    }

    calc_render_calc_lines();
}

/* -------------------------------------------------------------------------- */
/* Arithmetic & trig evaluation                                               */
/* -------------------------------------------------------------------------- */

static void calc_evaluate_binary(void)
{
    float op2;
    float result = 0.0f;
    char op1_str[14];
    char op2_str[14];
    char res_str[16];
    uint8_t fmt_ok;

    op2 = calc_parse_buffer(s_num_buf);

    if (calc_format_compact(s_op1, op1_str, sizeof(op1_str)) == 0U)
    {
        snprintf(op1_str, sizeof(op1_str), "ERR");
    }
    if (calc_format_compact(op2, op2_str, sizeof(op2_str)) == 0U)
    {
        snprintf(op2_str, sizeof(op2_str), "ERR");
    }

    snprintf(s_expr_line, sizeof(s_expr_line), "%s%c%s",
             op1_str, s_operator, op2_str);

    if (s_operator == '/' && fabsf(op2) < 1e-6f)
    {
        snprintf(s_result_line, sizeof(s_result_line), "Err: Div by 0");
        s_has_error = 1U;
        s_input_mode = INPUT_RESULT;
        calc_clear_num_buf();
        calc_render_calc_lines();
        calc_buzzer_beep();
        return;
    }

    switch (s_operator)
    {
        case '+':
            result = s_op1 + op2;
            fmt_ok = calc_format_compact(result, res_str, sizeof(res_str));
            break;
        case '-':
            result = s_op1 - op2;
            fmt_ok = calc_format_compact(result, res_str, sizeof(res_str));
            break;
        case '*':
            result = s_op1 * op2;
            fmt_ok = calc_format_compact(result, res_str, sizeof(res_str));
            break;
        case '/':
            result = s_op1 / op2;
            fmt_ok = calc_format_fixed2(result, res_str, sizeof(res_str));
            break;
        default:
            return;
    }

    if (fmt_ok == 0U)
    {
        snprintf(s_result_line, sizeof(s_result_line), "Err: Overflow");
        s_has_error = 1U;
    }
    else
    {
        snprintf(s_result_line, sizeof(s_result_line), "= %s", res_str);
        s_last_result = result;
        s_has_error = 0U;
    }

    s_operator = '\0';
    s_input_mode = INPUT_RESULT;
    calc_clear_num_buf();
    calc_render_calc_lines();
    calc_buzzer_beep();
}

static void calc_evaluate_trig(CalcTrig_t trig)
{
    float deg = 0.0f;
    float rad;
    float result;
    char deg_str[14];
    char res_str[16];
    const char *fn_name = (trig == TRIG_SIN) ? "sin" : "cos";

    if (s_input_mode == INPUT_RESULT && s_has_error == 0U)
    {
        deg = s_last_result;
    }
    else if (calc_buffer_has_digits() != 0U)
    {
        deg = calc_parse_buffer(s_num_buf);
    }
    else
    {
        deg = 0.0f;
    }

    rad = deg * CALC_DEG_TO_RAD_F;
    result = (trig == TRIG_SIN) ? sinf(rad) : cosf(rad);

    if (calc_format_compact(deg, deg_str, sizeof(deg_str)) == 0U)
    {
        snprintf(deg_str, sizeof(deg_str), "ERR");
    }
    snprintf(s_expr_line, sizeof(s_expr_line), "%s(%s)", fn_name, deg_str);

    if (calc_format_fixed2(result, res_str, sizeof(res_str)) == 0U)
    {
        snprintf(s_result_line, sizeof(s_result_line), "Err: Overflow");
        s_has_error = 1U;
    }
    else
    {
        snprintf(s_result_line, sizeof(s_result_line), "= %s", res_str);
        s_last_result = result;
        s_has_error = 0U;
    }

    s_operator = '\0';
    s_input_mode = INPUT_RESULT;
    calc_clear_num_buf();
    calc_render_calc_lines();
    calc_buzzer_beep();
}

/* -------------------------------------------------------------------------- */
/* Key handlers                                                               */
/* -------------------------------------------------------------------------- */

static void calc_handle_password_key(char key)
{
    if (key == 'C')
    {
        s_pwd_len = 0U;
        s_pwd_buf[0] = '\0';
        calc_draw_password_mask();
        return;
    }

    if (key >= '0' && key <= '9' && s_pwd_len < CALC_PASSWORD_LEN)
    {
        s_pwd_buf[s_pwd_len++] = key;
        s_pwd_buf[s_pwd_len] = '\0';
        calc_draw_password_mask();

        if (s_pwd_len == CALC_PASSWORD_LEN)
        {
            if (strcmp(s_pwd_buf, CALC_PASSWORD) == 0)
            {
                /* Access granted: LED ON, single non-blocking beep */
                HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, GPIO_PIN_SET);
                calc_buzzer_beep();
                s_state = CALC_STATE_CALC;
                calc_draw_calc_layout();
                calc_reset_expression();
            }
            else
            {
                /* Access denied: clear input and remain locked */
                s_pwd_len = 0U;
                s_pwd_buf[0] = '\0';
                s_state = CALC_STATE_PWD_ERROR;
                s_state_tick = HAL_GetTick();

                GLCD_Clear();
                GLCD_DrawStringCentered(2U, "Wrong Password!");
                GLCD_DrawStringCentered(4U, "Access Denied");
            }
        }
    }
}

static void calc_handle_calc_key(char key)
{
    if (key == 'C')
    {
        calc_reset_expression();
        return;
    }

    /* Digits */
    if (key >= '0' && key <= '9')
    {
        uint8_t digit_count;

        if (s_input_mode == INPUT_RESULT)
        {
            calc_reset_expression();
        }

        digit_count = (s_num_len > 0U && s_num_buf[0] == '-')
                      ? (uint8_t)(s_num_len - 1U)
                      : s_num_len;

        /* Avoid accumulating leading zeros like "000" */
        if (digit_count == 1U && s_num_buf[s_num_len - 1U] == '0')
        {
            s_num_buf[s_num_len - 1U] = key;
            calc_update_live_expr();
            return;
        }

        if (digit_count < CALC_MAX_INPUT_LEN)
        {
            s_num_buf[s_num_len++] = key;
            s_num_buf[s_num_len] = '\0';
            calc_update_live_expr();
        }
        return;
    }

    /* Binary operators */
    if (key == '+' || key == '-' || key == '*' || key == '/')
    {
        /* Support unary minus when starting a fresh operand */
        if (key == '-' && s_num_len == 0U && s_input_mode != INPUT_RESULT)
        {
            s_num_buf[0] = '-';
            s_num_buf[1] = '\0';
            s_num_len = 1U;
            calc_update_live_expr();
            return;
        }

        if (s_input_mode == INPUT_RESULT)
        {
            if (s_has_error != 0U)
            {
                return;
            }
            s_op1 = s_last_result;
            s_operator = key;
            s_input_mode = INPUT_SECOND;
            calc_clear_num_buf();
            calc_update_live_expr();
        }
        else if (s_input_mode == INPUT_FIRST)
        {
            s_op1 = (calc_buffer_has_digits() != 0U) ? calc_parse_buffer(s_num_buf) : 0.0f;
            s_operator = key;
            s_input_mode = INPUT_SECOND;
            calc_clear_num_buf();
            calc_update_live_expr();
        }
        else /* INPUT_SECOND */
        {
            if (calc_buffer_has_digits() != 0U)
            {
                /* Chain calculation: evaluate pending op, then set new op */
                calc_evaluate_binary();
                if (s_has_error == 0U)
                {
                    s_op1 = s_last_result;
                    s_operator = key;
                    s_input_mode = INPUT_SECOND;
                    calc_clear_num_buf();
                    calc_update_live_expr();
                }
            }
            else
            {
                /* Replace pending operator */
                s_operator = key;
                calc_update_live_expr();
            }
        }
        return;
    }

    /* Equals */
    if (key == '=')
    {
        if (s_input_mode == INPUT_SECOND && calc_buffer_has_digits() != 0U)
        {
            calc_evaluate_binary();
        }
        else if (s_input_mode == INPUT_FIRST && calc_buffer_has_digits() != 0U)
        {
            float val = calc_parse_buffer(s_num_buf);
            char val_str[16];

            if (calc_format_compact(val, val_str, sizeof(val_str)) != 0U)
            {
                snprintf(s_expr_line, sizeof(s_expr_line), "%s", val_str);
                snprintf(s_result_line, sizeof(s_result_line), "= %s", val_str);
                s_last_result = val;
                s_has_error = 0U;
                s_input_mode = INPUT_RESULT;
                calc_clear_num_buf();
                calc_render_calc_lines();
                calc_buzzer_beep();
            }
        }
    }
}

/* -------------------------------------------------------------------------- */
/* Public API                                                                 */
/* -------------------------------------------------------------------------- */

void Calc_Init(void)
{
    HAL_GPIO_WritePin(Buzzer_GPIO_Port, Buzzer_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, GPIO_PIN_RESET);
    s_buzzer_active = 0U;
    s_sin_flag = 0U;
    s_cos_flag = 0U;

    Keypad_Init();
    GLCD_Init();

    s_state = CALC_STATE_SPLASH;
    s_state_tick = HAL_GetTick();
    calc_draw_splash_screen();
}

void Calc_NotifyTrigInterrupt(uint16_t gpio_pin)
{
    uint32_t now = HAL_GetTick();

    if (gpio_pin == Sine_Pin)
    {
        if ((now - s_sin_last_tick) >= CALC_TRIG_DEBOUNCE_MS)
        {
            s_sin_last_tick = now;
            s_sin_flag = 1U;
        }
    }
    else if (gpio_pin == Cosine_Pin)
    {
        if ((now - s_cos_last_tick) >= CALC_TRIG_DEBOUNCE_MS)
        {
            s_cos_last_tick = now;
            s_cos_flag = 1U;
        }
    }
}

void Calc_Update(void)
{
    char key;
    uint8_t do_sin;
    uint8_t do_cos;

    calc_buzzer_update();

    /* Safely latch and clear EXTI flags */
    __disable_irq();
    do_sin = s_sin_flag;
    do_cos = s_cos_flag;
    s_sin_flag = 0U;
    s_cos_flag = 0U;
    __enable_irq();

    key = Keypad_Scan();

    switch (s_state)
    {
        case CALC_STATE_SPLASH:
            if ((HAL_GetTick() - s_state_tick) >= CALC_SPLASH_MS)
            {
                calc_enter_password_screen();
            }
            break;

        case CALC_STATE_PASSWORD:
            if (key != '\0')
            {
                calc_handle_password_key(key);
            }
            break;

        case CALC_STATE_PWD_ERROR:
            if (key == 'C' || (HAL_GetTick() - s_state_tick) >= CALC_ERROR_MS)
            {
                calc_enter_password_screen();
            }
            break;

        case CALC_STATE_CALC:
            if (key != '\0')
            {
                calc_handle_calc_key(key);
            }
            if (do_sin != 0U)
            {
                calc_evaluate_trig(TRIG_SIN);
            }
            else if (do_cos != 0U)
            {
                calc_evaluate_trig(TRIG_COS);
            }
            break;

        default:
            s_state = CALC_STATE_SPLASH;
            s_state_tick = HAL_GetTick();
            calc_draw_splash_screen();
            break;
    }
}
