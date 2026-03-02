# TMC2209 Driver Library

ESP-IDF component for controlling a TMC2209 stepper motor driver IC over UART.
Derived from [TMCStepper](https://github.com/teemuatlut/TMCStepper).

## Installation

Add to your project's `main/idf_component.yml`:

```yaml
dependencies:
  tmc2209:
    git: https://github.com/adamhoof/tmc2209.git
```

Then run `idf.py build` - the component manager downloads it automatically.

## Hardware Wiring (Single-Wire UART)

The TMC2209 uses a single PDN_UART pin for bidirectional communication.
Typical wiring with separate MCU TX/RX pins:

```
MCU TX ---[1K resistor]---+--- TMC2209 PDN_UART
                          |
MCU RX -------------------+
```

TX bytes echo back on RX because both lines share the PDN_UART wire.
The driver handles this automatically (flushes echo after writes, skips echo in read responses).

Up to 4 TMC2209 chips can share one UART bus using addresses 0-3
(set by MS1/MS2 pin strapping).

## Typical Usage

### Initialization Sequence

```cpp
// 1. Construct (caches default register values, no hardware access)
TMC2209 tmc(UART_NUM_1, GPIO_NUM_21, GPIO_NUM_22, /*addr=*/0);

// 2. Initialize UART and tell the chip to accept UART commands
tmc.begin(115200);

// 3. Verify the chip is alive (reads IOIN version, expects 0x21)
vTaskDelay(pdMS_TO_TICKS(100));  // let the chip boot
if (!tmc.test_connection()) {
    ESP_LOGE(TAG, "TMC2209 not responding!");
    return;
}

// 4. Configure motor parameters
tmc.rms_current(600);           // 600mA RMS (sets irun + ihold + vsense)
tmc.microsteps(16);             // 16 microsteps per full step
tmc.en_spreadCycle(false);      // use StealthChop (quiet)
tmc.pwm_autoscale(true);        // let the chip auto-tune PWM
```

### Moving the Motor via Step/Dir

Generate step pulses via GPIO while the TMC2209 handles current regulation:

```cpp
// Enable the motor (toff > 0 activates the chopper)
tmc.toff(5);
vTaskDelay(pdMS_TO_TICKS(10));  // let current regulation stabilize

// Set direction
tmc.shaft(false);  // false = forward, true = reverse

// Generate step pulses
for (int i = 0; i < 3200; i++) {  // 200 full steps * 16 microsteps
    gpio_set_level(STEP_PIN, 1);
    esp_rom_delay_us(160);
    gpio_set_level(STEP_PIN, 0);
    esp_rom_delay_us(160);
}

// Disable the motor (high-impedance, no holding torque, saves power)
tmc.toff(0);
```

### Moving the Motor via UART (Velocity Mode)

The TMC2209 can generate step pulses internally using the VACTUAL register,
no STEP/DIR pins needed:

```cpp
tmc.toff(5);                    // enable the motor

tmc.VACTUAL(50000);             // spin forward at velocity 50000
vTaskDelay(pdMS_TO_TICKS(2000));

tmc.VACTUAL(-50000);            // spin reverse
vTaskDelay(pdMS_TO_TICKS(2000));

tmc.VACTUAL(0);                 // stop
tmc.toff(0);                    // disable
```

Velocity units are in microsteps per time unit (higher = faster).
The sign controls direction. Set to 0 to stop.

### Reading Diagnostics

```cpp
// Check for driver errors
if (tmc.ot())    ESP_LOGE(TAG, "Overtemperature shutdown!");
if (tmc.otpw())  ESP_LOGW(TAG, "Overtemperature warning");
if (tmc.s2ga())  ESP_LOGE(TAG, "Short to ground on phase A");
if (tmc.s2gb())  ESP_LOGE(TAG, "Short to ground on phase B");
if (tmc.ola())   ESP_LOGW(TAG, "Open load on phase A");
if (tmc.olb())   ESP_LOGW(TAG, "Open load on phase B");

// Read actual current scale (5-bit, 0-31)
uint8_t cs = tmc.cs_actual();

// Check motor standstill
if (tmc.stst()) ESP_LOGI(TAG, "Motor is standing still");
```

---

## API Reference

### Construction & Setup

| Function | Description |
|---|---|
| `TMC2209(uart_port, tx_pin, rx_pin, addr=0)` | Constructor. Caches default register values. No hardware access yet. |
| `begin(baud_rate=115200)` | Installs UART driver, configures pins, enables UART commands on chip (`pdn_disable`, `mstep_reg_select`). |
| `defaults()` | Resets cached registers to power-on defaults. Called automatically by constructor. |
| `push()` | Writes ALL cached register values to the chip in one burst. Use after modifying register objects directly. |
| `test_connection()` | Reads the IOIN register version field. Returns `true` if the chip responds with `0x21` (TMC2209). |

### Motor Current

| Function | Description |
|---|---|
| `rms_current(mA)` | Set motor RMS current in milliamps. Automatically picks the best vsense range and sets both `irun` and `ihold` (hold = run * holdMultiplier). |
| `rms_current(mA, hold_mult)` | Same but also sets the hold multiplier (0.0-1.0). |
| `rms_current()` (getter) | Reads back the configured RMS current in mA (from `irun` register value). |
| `hold_multiplier(val)` | Set hold current as a fraction of run current (default 0.5). |
| `cs2rms(CS)` | Convert a raw Current Scale value (0-31) to milliamps. |

**How `rms_current` works internally:**
1. Calculates `CS = 32 * sqrt(2) * mA/1000 * (Rsense + 0.02) / Vfs - 1`
2. If CS < 16, switches to high-sensitivity mode (`vsense=true`, Vfs=180mV) for better resolution at low currents
3. If CS >= 16, uses normal mode (`vsense=false`, Vfs=325mV)
4. Clamps CS to 31 max
5. Writes `irun(CS)` and `ihold(CS * holdMultiplier)`

### Motor Enable/Disable

The motor is enabled/disabled via the `toff` register (chopper off-time):

| State | How | Effect |
|---|---|---|
| **Disabled** | `toff(0)` | Motor coils in high-impedance. No current, no holding torque, no heat. |
| **Enabled** | `toff(3)` to `toff(15)` | Chopper active. Motor holds position with `ihold` current. |

`isEnabled()` returns `true` when `toff > 0` AND the hardware ENN pin is not asserted.

### Microstep Resolution

| Function | Description |
|---|---|
| `microsteps(ms)` | Set microsteps per full step. Valid: 256, 128, 64, 32, 16, 8, 4, 2, 0 (fullstep). |
| `microsteps()` (getter) | Read back current microstep setting. |

Maps to the raw `mres` register: 0=256, 1=128, 2=64, 3=32, 4=16, 5=8, 6=4, 7=2, 8=fullstep.

### Direction

| Function | Description |
|---|---|
| `shaft(bool)` | Invert motor direction. `false` = default direction, `true` = inverted. |

---

## Register Reference

Every TMC2209 register is exposed as both a whole-register accessor and individual field accessors.
Setters write to the chip immediately. Getters marked **(R)** read from the chip via UART;
getters marked **(C)** return the locally cached value (no UART read).

### GCONF (0x00) - Global Configuration

| Field | Function | Description |
|---|---|---|
| whole | `GCONF(val)` / `GCONF()` | Raw register write/read |
| `i_scale_analog` | `I_scale_analog(bool)` | `true` = use VREF pin for current scaling. `false` = use internal 5VOUT reference. |
| `internal_rsense` | `internal_Rsense(bool)` | `true` = use internal sense resistors (not recommended). `false` = use external Rsense. |
| `en_spreadcycle` | `en_spreadCycle(bool)` | `false` = StealthChop (quiet, low speed). `true` = SpreadCycle (precise, higher speed). |
| `shaft` | `shaft(bool)` | Invert motor direction. |
| `index_otpw` | `index_otpw(bool)` | INDEX pin outputs overtemp warning when `true`. |
| `index_step` | `index_step(bool)` | INDEX pin outputs a step pulse when `true`. |
| `pdn_disable` | `pdn_disable(bool)` | **Must be `true` for UART.** Disables automatic powerdown via PDN_UART pin so it can be used for communication. |
| `mstep_reg_select` | `mstep_reg_select(bool)` | **Must be `true` for UART microstep control.** `true` = microstep resolution from MRES register. `false` = from MS1/MS2 pins. |
| `multistep_filt` | `multistep_filt(bool)` | Filter step pulses for StealthChop synch. Recommended `true` for step/dir mode. |

### GSTAT (0x01) - Global Status Flags (write-1-to-clear)

| Field | Function | Description |
|---|---|---|
| `reset` | `reset()` | **(R)** `true` if the IC has been reset since last read. |
| `drv_err` | `drv_err()` | **(R)** `true` if a driver error occurred (overtemp, short circuit). Check DRV_STATUS for details. |
| `uv_cp` | `uv_cp()` | **(R)** `true` if charge pump undervoltage occurred. |

Write `GSTAT(0x07)` to clear all flags.

### IFCNT (0x02) - Interface Transmit Counter

| Function | Description |
|---|---|
| `IFCNT()` | **(R)** 8-bit counter that increments on every successful UART write received by the chip. Wraps at 255. Useful for verifying writes actually reached the chip. |

### SLAVECONF (0x03) - UART Response Timing

| Field | Function | Description |
|---|---|---|
| `senddelay` | `senddelay(val)` | **(C)** Delay between read request and response (0-15). Each unit adds 8 bit-times. Default 0 = minimum delay. Increase if you get garbled responses. |

### IOIN (0x06) - Input Pin States (read-only)

| Field | Function | Description |
|---|---|---|
| `enn()` | **(R)** | Hardware enable pin state. `true` = motor disabled by pin. |
| `ms1()` / `ms2()` | **(R)** | MS1/MS2 pin levels (address strapping). |
| `diag()` | **(R)** | DIAG output pin state. |
| `pdn_uart()` | **(R)** | PDN_UART pin level. |
| `step()` / `dir()` | **(R)** | STEP/DIR pin levels. |
| `spread_en()` | **(R)** | SPREAD pin level. |
| `version()` | **(R)** | IC version. TMC2209 returns `0x21`. |

### IHOLD_IRUN (0x10) - Current Control

| Field | Function | Range | Description |
|---|---|---|---|
| `irun` | `irun(val)` | 0-31 | Run current scale (motor moving). Higher = more current. Normally set via `rms_current()`. |
| `ihold` | `ihold(val)` | 0-31 | Hold current scale (motor stopped). Normally set via `rms_current()`. |
| `iholddelay` | `iholddelay(val)` | 0-15 | Transition time from run to hold current after motor stops. 0 = instant. |

### TPOWERDOWN (0x11) - Power-Down Delay

| Function | Description |
|---|---|
| `TPOWERDOWN(val)` | **(C)** Time after last step pulse until motor current is reduced to hold level. In units of 2^18 clock cycles (~15ms per count at 12MHz). Default 20 (~300ms). |

### TSTEP (0x12) - Measured Step Time (read-only)

| Function | Description |
|---|---|
| `TSTEP()` | **(R)** Time between two step events, in clock cycles. Lower = faster motor. Used by the chip to auto-switch between StealthChop and SpreadCycle. |

### TPWMTHRS (0x13) - StealthChop Threshold

| Function | Description |
|---|---|
| `TPWMTHRS(val)` | **(C)** When TSTEP falls below this value (motor goes fast), switches from StealthChop to SpreadCycle (if `en_spreadCycle` is true). Set to 0 to disable threshold. |

### TCOOLTHRS (0x14) - CoolStep / StallGuard Threshold

| Function | Description |
|---|---|
| `TCOOLTHRS(val)` | **(C)** TSTEP must be below this value for CoolStep and StallGuard to be active. Set to `0xFFFFF` to enable them at all speeds. Set to 0 to disable. |

### VACTUAL (0x22) - Internal Velocity Mode

| Function | Description |
|---|---|
| `VACTUAL(val)` | **(C)** Set a target velocity for internal step generation (no STEP pin needed). `0` = disabled (use STEP pin). Non-zero = chip generates steps internally. Signed: positive = forward, negative = reverse. |

### SGTHRS (0x40) - StallGuard Threshold (TMC2209-specific)

| Function | Description |
|---|---|
| `SGTHRS(val)` | **(C)** Stall detection threshold (0-255). The DIAG pin goes high when `SG_RESULT` falls below `SGTHRS * 2`. Higher = more sensitive (triggers on lighter loads). |

### SG_RESULT (0x41) - StallGuard Result (read-only)

| Function | Description |
|---|---|
| `SG_RESULT()` | **(R)** 10-bit motor load indicator (0-1023). High values = low load (motor spinning freely). Low values = high load (near stall). Only valid when motor is moving and TCOOLTHRS is set. |

### COOLCONF (0x42) - CoolStep Current Regulation (TMC2209-specific)

CoolStep dynamically adjusts motor current based on load. Reduces power and heat when the motor has little load.

| Field | Function | Description |
|---|---|---|
| `semin(val)` | 0-15 | Minimum StallGuard value for CoolStep current increase. 0 = CoolStep disabled. |
| `seup(val)` | 0-3 | Current increment per measurement (1/2/4/8). |
| `semax(val)` | 0-15 | StallGuard hysteresis for current decrease. |
| `sedn(val)` | 0-3 | Number of measurements for current decrease (32/8/2/1). |
| `seimin(val)` | bool | Minimum CoolStep current: `false` = 1/2 CS, `true` = 1/4 CS. |

### MSCNT (0x6A) - Microstep Counter (read-only)

| Function | Description |
|---|---|
| `MSCNT()` | **(R)** Current position in the microstep table (0-1023). |

### MSCURACT (0x6B) - Actual Microstep Current (read-only)

| Field | Function | Description |
|---|---|---|
| `cur_a()` | **(R)** | Signed 9-bit actual current in coil A (-256 to 255). |
| `cur_b()` | **(R)** | Signed 9-bit actual current in coil B (-256 to 255). |

### CHOPCONF (0x6C) - Chopper Configuration

The chopper controls how the motor coils are driven. Most users only need `toff`, `mres`, and `vsense`.

| Field | Function | Description |
|---|---|---|
| whole | `CHOPCONF(val)` / `CHOPCONF()` | Raw register write/read (R). |
| `toff` | `toff(val)` | **Motor enable.** 0=disabled. 1-15=chopper off-time (affects ripple/noise). Typical: 3-5. |
| `hstrt` | `hstrt(val)` | Hysteresis start (0-7). Chopper tuning. |
| `hend` | `hend(val)` | Hysteresis end (0-15). Chopper tuning. |
| `tbl` | `tbl(val)` | Comparator blanking time (0-3). Raw register value. |
| `vsense` | `vsense(bool)` | Sense resistor voltage range. `false`=325mV (high current). `true`=180mV (low current, better resolution). Normally set automatically by `rms_current()`. |
| `mres` | `mres(val)` | Raw microstep resolution (0-8). Prefer `microsteps()` wrapper. |
| `intpol` | `intpol(bool)` | Interpolate to 256 microsteps internally. Smoother motion at lower mres settings. |
| `dedge` | `dedge(bool)` | Step on both rising and falling edge of STEP pin (doubles step rate). |
| `diss2g` | `diss2g(bool)` | Disable short-to-ground protection. |
| `diss2vs` | `diss2vs(bool)` | Disable short-to-supply protection. |

**Convenience wrappers:**

| Wrapper | Translates to | Description |
|---|---|---|
| `microsteps(16)` | `mres(4)` | Human-readable microstep config. |
| `blank_time(24)` | `tbl(0b01)` | Blanking time in clock cycles: 16, 24, 36, or 54. |
| `hysteresis_start(val)` | `hstrt(val - 1)` | 1-8 range instead of raw 0-7. |
| `hysteresis_end(val)` | `hend(val + 3)` | -3 to 12 range instead of raw 0-15. |

### DRV_STATUS (0x6F) - Driver Status (read-only)

Every getter performs a UART read. If you need multiple fields, read `DRV_STATUS()` once
and decode manually to avoid redundant UART traffic.

| Field | Function | Description |
|---|---|---|
| whole | `DRV_STATUS()` | **(R)** Raw 32-bit status register. |
| **Error flags** | | |
| `otpw()` | **(R)** | Overtemperature pre-warning (~120C). |
| `ot()` | **(R)** | Overtemperature shutdown (~150C). Motor disabled. |
| `s2ga()` / `s2gb()` | **(R)** | Short to ground detected on phase A / B. |
| `s2vsa()` / `s2vsb()` | **(R)** | Short to supply detected on phase A / B. |
| `ola()` / `olb()` | **(R)** | Open load (disconnected coil) on phase A / B. |
| **Temperature** | | |
| `t120()` | **(R)** | Temperature above 120C. |
| `t143()` | **(R)** | Temperature above 143C. |
| `t150()` | **(R)** | Temperature above 150C. |
| `t157()` | **(R)** | Temperature above 157C. |
| **State** | | |
| `cs_actual()` | **(R)** | Actual current scale being used (0-31). |
| `stealth()` | **(R)** | `true` = StealthChop is active. `false` = SpreadCycle. |
| `stst()` | **(R)** | `true` = motor is at standstill (no step pulses for a while). |

### PWMCONF (0x70) - StealthChop PWM Configuration

| Field | Function | Description |
|---|---|---|
| whole | `PWMCONF(val)` / `PWMCONF()` | Raw register write/read (R). |
| `pwm_ofs` | `pwm_ofs(val)` | PWM amplitude offset (0-255). |
| `pwm_grad` | `pwm_grad(val)` | PWM amplitude gradient (0-255). |
| `pwm_freq` | `pwm_freq(val)` | PWM frequency: 0=2/1024, 1=2/683, 2=2/512, 3=2/410 of fCLK. |
| `pwm_autoscale` | `pwm_autoscale(bool)` | **Recommended `true`.** Auto-adjusts PWM amplitude for optimal current regulation. |
| `pwm_autograd` | `pwm_autograd(bool)` | **Recommended `true`.** Auto-adjusts PWM gradient. |
| `freewheel` | `freewheel(val)` | Standstill mode: 0=normal, 1=freewheeling, 2=passive LS braking, 3=passive HS braking. |
| `pwm_reg` | `pwm_reg(val)` | PWM autoscale regulation speed (1-15). |
| `pwm_lim` | `pwm_lim(val)` | PWM autoscale gradient limit. |

### PWM_SCALE (0x71) - PWM Scaling (read-only)

| Field | Function | Description |
|---|---|---|
| `pwm_scale_sum()` | **(R)** | Actual PWM duty cycle (0-255). |
| `pwm_scale_auto()` | **(R)** | Signed 9-bit auto-scale amplitude result. |

### PWM_AUTO (0x72) - PWM Auto Values (read-only)

| Field | Function | Description |
|---|---|---|
| `pwm_ofs_auto()` | **(R)** | Auto-calculated PWM offset. |
| `pwm_grad_auto()` | **(R)** | Auto-calculated PWM gradient. |

---

## Internal Architecture

### Register Caching

The driver maintains local shadow copies of all writable registers (e.g. `CHOPCONF_register`, `PWMCONF_register`).

**Setters** (e.g. `toff(5)`) update the cached value, then write the entire register to the chip immediately.

**Getters** come in two flavors:
- **Read-from-chip (R):** Creates a temporary struct, fills it from a UART read, returns the field.
  Used for volatile registers like DRV_STATUS, IOIN, TSTEP.
- **Read-from-cache (C):** Returns the cached value directly.
  Used for write-only or rarely-changing registers like TPWMTHRS, SGTHRS.

### UART Protocol

```
Write datagram (8 bytes):
[0x05] [addr] [reg | 0x80] [data_B3] [data_B2] [data_B1] [data_B0] [CRC]

Read request (4 bytes):
[0x05] [addr] [reg] [CRC]

Read response (8 bytes, from chip):
[0x05] [0xFF] [reg] [data_B3] [data_B2] [data_B1] [data_B0] [CRC]
```

- **CRC:** CRC-8 with polynomial 0x07, initial value 0, bits processed LSB-first.
- **Read retries:** Up to 3 attempts with 10ms delay between. CRC-validated.
- **On failure:** `read()` returns 0 and logs an error.
- **Echo handling:** After writes, the driver flushes the RX buffer to discard echoed bytes. During reads, it searches the response buffer for the `[0x05, 0xFF, reg]` header to skip echo bytes.

### Default Register Values

Set by `defaults()`, matching TMC2209 power-on + TMCStepper conventions:

| Register | Default | Key settings |
|---|---|---|
| GCONF | `i_scale_analog=1, en_spreadcycle=0, multistep_filt=1` | StealthChop mode, external VREF |
| IHOLD_IRUN | `iholddelay=1` | Quick transition to hold current |
| TPOWERDOWN | `20` | ~300ms delay before power-down |
| CHOPCONF | `0x10000053` | toff=3, hstrt=5, hend=0, tbl=0, mres=0 (256), intpol=1 |
| PWMCONF | `0xC10D0024` | pwm_ofs=36, pwm_freq=1, autoscale=1, autograd=1, pwm_reg=1, pwm_lim=12 |

After `begin()`, the chip additionally has `pdn_disable=1` and `mstep_reg_select=1`.
Call `push()` to sync all other cached defaults to the chip.

## License

MIT - see [LICENSE](LICENSE).
