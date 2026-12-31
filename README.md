# DeskBuddy

DeskBuddy is a compact, battery-powered desk companion I built around an **ESP32-C3 Super Mini** and a **0.96" SSD1306 I2C OLED display**. I wanted to see how much personality and utility I could fit behind a single push button—so I packed procedural animations, a mood engine, 10 arcade mini-games, daily desktop tools, and iPhone BLE integration (ANCS notifications + HID controls) into one small build.

## What It Does

- **Zen Koi Pond:** A procedural swimming animation driven by inverse kinematics.
- **Mood Engine:** 12 animated faces and expressions, with the active mood persisted in NVS across reboots.
- **10 Single-Button Mini-Games:**
1. Snake
2. Geometry Dash
3. Flappy Bird
4. Reflex Tennis (Pong)
5. Dino Runner
6. Speed Test
7. Tower Stack
8. Lock Breaker
9. Traffic Dodge
10. Space Defense
- **Desktop Utilities:** Clock, stopwatch, flashlight screen mode, and toggleable Pomodoro focus timer infrastructure.
- **iPhone BLE Integration (NimBLE):**
  - **ANCS:** Displays incoming iOS notifications and call alerts directly on the OLED.
  - **HID Profile:** Acts as a remote camera shutter and scroll/media controller.
- **Reliability & Persistence:**
  - 4-second hardware Watchdog Timer (WDT).
  - Automatic I2C bus lockup recovery.
  - Non-Volatile Storage (NVS) for high scores, mood selection, Bluetooth state, and notification settings.
- **Direct Boot:** Powers straight into the active mode without a splash sequence.

## Hardware Setup

These are the components in my current build:

| Component | Specification | Role in Build |
| --- | --- | --- |
| Microcontroller | ESP32-C3 Super Mini | Main board with native USB CDC serial |
| Display | 0.96" 128x64 OLED (SSD1306) | 4-pin I2C (`0x3C`) |
| Input | Momentary tactile push button | Single-button control |
| Battery | 3.7 V 350 mAh 1S LiPo | Pouch cell |
| Charger Module | TP4056 LiPo charger | `R_PROG` modified to `10 kΩ` |
| Power Switch | Miniature slide switch | Inline on `OUT+` |
| Resistor | `10 kΩ` (replaced stock `1.2 kΩ`) | Limits charge current to ~120 mA |

*The current revision has no buzzer or speaker.*

## Wiring & Design Notes

### ESP32-C3 Super Mini Pinout

| Peripheral | Pin | ESP32-C3 Super Mini | Notes |
| --- | --- | --- | --- |
| SSD1306 OLED | `VCC` | `3V3` | 3.3 V logic/power |
| SSD1306 OLED | `GND` | `GND` | Common ground |
| SSD1306 OLED | `SDA` | `GPIO 5` | I2C data |
| SSD1306 OLED | `SCL` | `GPIO 9` | I2C clock (see note below) |
| Tactile Button | Pin 1 | `GPIO 6` | `INPUT_PULLUP` (active LOW) |
| Tactile Button | Pin 2 | `GND` | Common ground |

### Power Path

```text
3.7 V 350 mAh LiPo (+) ──> TP4056 B+
3.7 V 350 mAh LiPo (-) ──> TP4056 B-

TP4056 OUT+ ──> Slide Switch ──> ESP32-C3 5V
TP4056 OUT- ───────────────────> ESP32-C3 GND
```

**Design trade-offs and caveats:**
- **`GPIO 9` strapping pin:** On the ESP32-C3, `GPIO 9` doubles as the `BOOT` strapping pin. In normal operation the I2C pull-ups keep `SCL` HIGH during reset so the board boots normally, though holding `SCL` LOW at power-up would send it into download mode.
- **Supply voltage:** Feeding a single-cell LiPo (`3.7–4.2 V`) into the `5V` pin relies on the onboard 3.3 V LDO dropout margin. I routed power through the TP4056's protected `OUT+`/`OUT-` pads to guard against over-discharging the cell.

## TP4056 Charge Current Mod

<table>
  <tr>
    <td valign="top">
      <p>Off-the-shelf TP4056 boards come with a <strong><code>1.2 kΩ</code></strong> resistor on <code>R_PROG</code>, setting the constant-current charge rate to <strong>1000 mA</strong>—roughly <strong>2.86C</strong> for a <code>350 mAh</code> cell, which is far too aggressive.</p>
      <p>I swapped the stock <code>1.2 kΩ</code> resistor for a <strong><code>10 kΩ</code></strong> through-hole resistor and secured it with hot glue for strain relief and insulation:</p>
      <pre><code>I_BAT (mA) ≈ 1200 / R_PROG (kΩ)</code></pre>
      <p>With <code>10 kΩ</code>, <code>I_BAT = 1200 / 10 = 120 mA</code>, which keeps charging cooler and gentler—around 3.5–4 hours from empty including the CV taper phase.</p>
    </td>
    <td width="250" align="center" valign="middle">
      <img src="docs/tp4056-10k-mod.jpg" width="220" alt="Modified TP4056 board with a 10 kΩ through-hole resistor secured in hot glue">
      <br>
      <sub>10 kΩ through-hole R_PROG mod</sub>
    </td>
  </tr>
</table>

| `R_PROG` | Approx. Charge Current | Rate for 350 mAh LiPo | Status |
| --- | --- | --- | --- |
| `1.2 kΩ` | ~1000 mA | ~2.86C | Stock (unsafe for 350 mAh) |
| `3.0 kΩ` | ~400 mA | ~1.14C | High |
| `4.0 kΩ` | ~300 mA | ~0.86C | Safe |
| `4.7 kΩ` | ~255 mA | ~0.73C | Safe |
| **`10 kΩ`** | **~120 mA** | **~0.34C** | **Installed** |
## Single-Button Controls

Since everything lives on one tactile button wired to `GPIO 6`, I split interactions by press gesture:

| Gesture | Action |
| --- | --- |
| Single press | Navigate menu items / trigger gameplay action |
| Double press | Enter Love Mode |
| Long press (`> 450 ms`) | Open main menu / switch operating mode |

## Firmware & Toolchain

I developed the firmware with **PlatformIO** in **VS Code**, built on three main libraries configured in `platformio.ini`:

- `Adafruit SSD1306`
- `Adafruit GFX Library`
- `NimBLE-Arduino`

A few implementation details from my setup:
- **Flashing & Serial:** I pinned `upload_speed` to `115200` for stable flashing on hand-wired and breadboard prototypes, and used native USB CDC at `115200` baud for serial logging.
- **iPhone Pairing:** With Bluetooth enabled from DeskBuddy's settings menu, it pairs directly in iOS as **DeskBuddy**. With **Share System Notifications** granted, ANCS feeds notifications and call alerts onto the OLED alongside the HID shutter/media profile.

## Project Structure

```text
DeskBuddy/
├── docs/
│   └── tp4056-10k-mod.jpg  # Modified TP4056 board (10 kΩ R_PROG)
├── include/
│   └── config.h            # Hardware pins, timings, and WDT settings
├── src/
│   └── main.cpp            # Main loop and modular subsystem files
├── .gitignore
├── LICENSE
├── platformio.ini
└── README.md
```
