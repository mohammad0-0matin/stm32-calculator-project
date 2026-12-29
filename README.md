# STM32F401RET6 Calculator Project

Microprocessor Lab final project implementing a password-protected scientific calculator on an **STM32F401RET6** (HSI 16 MHz, no PLL, simulated in Proteus `RIZ_Project_No1`).

## Features
- **KS0108 GLCD (`AMPIRE128X64`) Display (Bonus):** Custom 5×7 ASCII font and 2× scaled splash header with non-contiguous Port B data pin handling (`PB6..PB10`, `PB12..PB14`; `PB11` skipped).
- **Startup Screen:** Displays **`Matin`** centered on the GLCD for **3 seconds** (non-blocking via `HAL_GetTick()`).
- **Password Lock:** Prompts for a 4-digit PIN (**`1793`**).
  - Wrong PIN: displays error briefly (non-blocking), clears input, and stays locked.
  - Correct PIN: turns **LED** (`PA15`) ON, sounds a single non-blocking **Buzzer** beep (`PA14`, ~200 ms), and unlocks calculator mode.
- **4×4 Matrix Keypad:** Active-low scanning with non-blocking software debouncing (`HAL_GetTick()`).
- **Arithmetic Operations:** `+`, `-`, `*`, `/` with divide-by-zero handling, unary minus support, operator chaining, and trailing scroll for long expressions.
- **Sine & Cosine (Bonus):** Triggered via `EXTI11` (`PC11`) and `EXTI12` (`PC12`) pushbuttons. ISRs only debounce and set `volatile` flags; `sinf`/`cosf` and GLCD rendering execute in the main loop (input in degrees).
- **2-Decimal Formatting (no `sprintf("%f")`):** Uses integer scaling via `roundf(val * 100.0f)` for division, `sin`, and `cos`, correctly handling negative values (including `-0.xx`) and suppressing `-0.00`.
- **Clear (`ON/C`):** Resets expression, result, and calculator state.

## Hardware Pinout
| Peripheral | Signal | MCU Pin | Notes |
|------------|--------|---------|-------|
| **GLCD (`AMPIRE128X64`)** | `RS`, `RW`, `E`, `CS1`, `CS2`, `RST` | `PB0..PB5` | `RST` active-low |
| **GLCD Data Bus** | `D0..D4`, `D5..D7` | `PB6..PB10`, `PB12..PB14` | `PB11` skipped (no `GPIOB->ODR`) |
| **Keypad Outputs** | `R0..R3` | `PC0..PC3` | Vertical columns (active-low scan) |
| **Keypad Inputs** | `C0..C3` | `PC4..PC7` | Horizontal rows (internal pull-up) |
| **Trig Buttons** | `Sine`, `Cosine` | `PC11`, `PC12` | `EXTI15_10_IRQn`, falling-edge, pull-up |
| **Buzzer** | `Buzzer` | `PA14` | Active-high (Debug disabled) |
| **Status LED** | `LED` | `PA15` | Active-high (Debug disabled) |

### Keypad Layout
| | `R0 (PC0)` | `R1 (PC1)` | `R2 (PC2)` | `R3 (PC3)` |
|---|:---:|:---:|:---:|:---:|
| **`C0 (PC4)`** | `7` | `8` | `9` | `/` |
| **`C1 (PC5)`** | `4` | `5` | `6` | `*` |
| **`C2 (PC6)`** | `1` | `2` | `3` | `-` |
| **`C3 (PC7)`** | `ON/C` | `0` | `=` | `+` |

## Code Structure
All custom code lives under `STM32_Calculato/Core/` and keeps CubeMX-generated files safe by editing only `USER CODE` blocks in `main.c`.

- `Inc/font5x7.h` — Standard 5×7 column-major ASCII bitmap font (`0x20`–`0x7E`).
- `Inc/glcd.h`, `Src/glcd.c` — KS0108 driver with NOP-based microsecond delays calibrated for 16 MHz HSI.
- `Inc/keypad.h`, `Src/keypad.c` — Non-blocking, edge-triggered, debounced 4×4 matrix scanner.
- `Inc/calculator.h`, `Src/calculator.c` — State machine, authentication, arithmetic/trig evaluation, fixed-point formatter, EXTI flag handler, and non-blocking buzzer timer.
- `Src/main.c` — Calls `Calc_Init()`, `Calc_Update()`, `Calc_NotifyTrigInterrupt()` inside CubeMX `USER CODE` sections.

## Configuration Notes
- **Proteus GLCD CS Polarity:** If the left/right halves appear blank or swapped in Proteus `AMPIRE128X64`, flip `#define GLCD_CS_ACTIVE_LOW` in `STM32_Calculato/Core/Inc/glcd.h` between `0` (active-high, default) and `1` (active-low).
- **CubeMX `.ioc` Note:** `STM32_Calculato.ioc` currently leaves `PC11`/`PC12` (`Sine`/`Cosine`) at rising-edge / no-pull defaults. `main.c` safely reconfigures both to `GPIO_MODE_IT_FALLING` + `GPIO_PULLUP` inside `USER CODE BEGIN MX_GPIO_Init_2` (and clears any spurious pending EXTI flag). You may optionally update those two pins in CubeMX to match.

## Building & Simulation
1. Open `STM32_Calculato/` in **STM32CubeIDE**.
2. Build the project (`Debug` or `Release`; `.hex` output is already enabled in Debug).
3. Load the generated `STM32_Calculato/Debug/STM32_Calculato.hex` into the STM32F401RE component in `Proteus/RIZ_Project_No1.pdsprj`.
4. Run the simulation:
   - Wait 3 s for **`Matin`** splash screen.
   - Enter **`1793`** to unlock (LED turns ON, buzzer beeps once).
   - Perform arithmetic (`+`, `-`, `*`, `/`), `Sine`/`Cosine` (in degrees), and `ON/C` to clear.
