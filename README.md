<div align="center">

# 🤖 DeskBuddy

**A compact, single-button ESP32-C3 desk companion packed with personality, 10 arcade mini-games, a Zen Koi pond, and iOS/Android BLE features.**
<br>

<!-- 10-second preview GIF (or delete this img tag and drag a short .mp4 here) -->
<img src="docs/demo.gif" width="520" alt="DeskBuddy 10-second preview">

</div>

> I built DeskBuddy to see how much charm and daily utility I could fit behind a single tactile button on a **0.96" SSD1306 OLED** and a **350 mAh LiPo**.  

---

## ✨ What It Does

- 🐟 **Zen Koi Pond** — 2 procedural Koi with a 12-segment IK spine (`0.20 rad` bend limit), dorsal scales, speed-reactive fins, separation steering, and 2 random lily pads. Press to drop food with ripples (zero UI clutter).
- 😄 **Mood Engine** — 12 animated expressions cycling through a non-repeating shuffle bag every `8 s`, each individually toggleable. Double-press for **Love Mode** (`6.5 s` heart eyes). Optional boot splash screen.
- 🎮 **10 Single-Button Mini-Games** — Full arcade lineup with a `1.3 s` dizzy KO animation on game over *(table below)*.
- 🎲 **Chance Mode** — Animated **Coin Flip**, **Dice Roller** (`1–6`), and **Magic 8-Ball** (`8` answers).
- 🛠️ **Desktop Utilities** — **Clock & Date** (compile-time fallback + BLE sync), **Stopwatch** (`MM:SS.cc`), and full-white **Screen Flashlight** (hides popups).
- 📲 **iOS & Android BLE (`BUDDY`)** — iOS ANCS notification popups (`4.5 s`), Apple CTS auto time sync, HID camera shutter & Reels/Shorts scroll, plus an Android UART RX service and NVS-saved privacy toggles.
- 💾 **Persistence & Stability** — `400 kHz` I2C with `30 ms` timeout, ~35 FPS pacing (`28 ms` budget), and NVS (`Preferences`) saving high scores, enabled emotions, boot screen, and BLE settings.

---

## 📸 Camera Mode (BLE Shutter)

<table>
  <tr>
    <td width="300" align="center" valign="middle">
      <img src="docs/kamera.jpeg" width="275" alt="DeskBuddy OLED in Camera Mode showing KAMERA, BAGLI, winking shutter animation, and [* CEKILDI! *]">
      <br>
      <sub>📸 Shutter triggered — <code>BAGLI</code> &amp; <code>[* CEKILDI! *]</code></sub>
    </td>
    <td valign="top">
      <p>In <strong>Camera Mode</strong>, DeskBuddy acts as a wireless BLE HID remote shutter (<code>0x1812</code>, Consumer Control Volume Up / <code>0xE9</code>). A single press snaps a photo straight from your phone.</p>
      <ul>
        <li><strong>Live link header:</strong> Displays <code>BAGLI</code> once paired and connected, or <code>BAGLANTI..</code> while waiting.</li>
        <li><strong>Shutter animation:</strong> Hardware-inverts the OLED for <code>40 ms</code>, winks one eye, sparks flash rays around the camera icon, and shows <code>[* CEKILDI! *]</code> for <code>250 ms</code>.</li>
        <li><strong>No companion app:</strong> Works directly with the native iOS and Android camera apps after pairing.</li>
      </ul>
    </td>
  </tr>
</table>

---

## 🎮 10 Single-Button Mini-Games

| # | Game | One-Button Twist |
| --- | --- | --- |
| 1 | 🦖 **Dino Runner** | Jump over cacti with scrolling clouds and rising speed |
| 2 | 🐦 **Flappy Bird** | Classic flap-and-gravity run through random pipes |
| 3 | 🏓 **Reflex Tennis (Pong)** | Flip paddle direction as ball speed climbs |
| 4 | ⚡ **Speed Test** | Millisecond reaction timer with rating tiers & early-press catch |
| 5 | 🧱 **Tower Stack** | Drop & trim moving blocks across a 6-layer tower |
| 6 | 🔒 **Lock Breaker** | Tap on the dot; each hit reverses rotation & speeds up |
| 7 | 🏍️ **Traffic Dodge** | Switch lanes on a motorcycle with wheel & exhaust animation |
| 8 | 🚀 **Space Defense** | Auto-sweeping ship firing up to 4 shots at escalating waves |
| 9 | 🐍 **Snake** | 30×12 grid where each tap turns 90° clockwise |
| 10 | 🔺 **Geometry Dash** | 4 difficulties, separate high scores, `180 ms` jump buffer & gravity-flip portals |

---

## 🧰 Hardware Setup

| Component | Spec | Role in Build |
| --- | --- | --- |
| 🧠 MCU | **ESP32-C3 Super Mini** | Main controller (native USB CDC) |
| 🖥️ Display | **0.96" 128×64 SSD1306** | Dual-color yellow/blue 4-pin I2C OLED (`0x3C`) |
| 🔘 Input | **Momentary push button** | Single-button control |
| 🔋 Battery | **3.7 V 350 mAh 1S LiPo** | Pouch cell |
| 🔌 Charger | **TP4056 module** | `R_PROG` modded to **`10 kΩ`** |
| 🎚️ Switch | **Slide switch** | Inline power switch on `OUT+` |
| Ω Resistor | **`10 kΩ` through-hole** | Replaces stock `1.2 kΩ` (~120 mA charge) |

*No buzzer or speaker is used in the current build.*

---

## 🔌 Wiring & Pinout

| Peripheral | Pin | ESP32-C3 Pin | Notes |
| --- | --- | --- | --- |
| SSD1306 OLED | `VCC` | `3V3` | 3.3 V power |
| SSD1306 OLED | `GND` | `GND` | Common ground |
| SSD1306 OLED | `SDA` | `GPIO 5` | I2C data (`400 kHz`) |
| SSD1306 OLED | `SCL` | `GPIO 9` | I2C clock *(strapping pin note below)* |
| Tactile Button | Pin 1 | `GPIO 6` | `INPUT_PULLUP` (active LOW) |
| Tactile Button | Pin 2 | `GND` | Common ground |

```text
3.7 V 350 mAh LiPo (+) ──> TP4056 B+
3.7 V 350 mAh LiPo (-) ──> TP4056 B-

TP4056 OUT+ ──> Slide Switch ──> ESP32-C3 5V
TP4056 OUT- ───────────────────> ESP32-C3 GND
```

> **⚠️ Quick Hardware Notes**
> - **`GPIO 9` strapping pin:** Doubles as `BOOT` on the ESP32-C3. Normal I2C pull-ups keep `SCL` HIGH at reset so it boots normally; holding it LOW on power-up enters download mode.
> - **Supply path:** Feeding a single LiPo (`3.7–4.2 V`) into `5V` leans on the onboard 3.3 V LDO dropout margin. Routing through TP4056's protected `OUT+`/`OUT-` pads protects against over-discharge.

---

## ⚡ TP4056 Charge Current Mod

<table>
  <tr>
    <td valign="top">
      <p>Stock TP4056 boards ship with <strong><code>1.2 kΩ</code></strong> on <code>R_PROG</code>, pushing <strong>1000 mA</strong> (~<strong>2.86C</strong> for a <code>350 mAh</code> LiPo)—way too hot and aggressive.</p>
      <p>I swapped it for a <strong><code>10 kΩ</code></strong> through-hole resistor locked down in hot glue for strain relief and insulation:</p>
      <pre><code>I_BAT (mA) ≈ 1200 / R_PROG (kΩ)</code></pre>
      <p>That drops charge current to <strong>~120 mA (~0.34C)</strong>—cooler, gentler, and roughly 3.5–4 hours from empty including CV taper.</p>
    </td>
    <td width="250" align="center" valign="middle">
      <img src="docs/tp4056-10k-mod.jpg" width="220" alt="Modified TP4056 board with a 10 kΩ through-hole resistor secured in hot glue">
      <br>
      <sub>🔧 10 kΩ through-hole R_PROG mod</sub>
    </td>
  </tr>
</table>

| `R_PROG` | Charge Current | Rate (350 mAh) | Verdict |
| --- | --- | --- | --- |
| `1.2 kΩ` | ~1000 mA | ~2.86C | ❌ Stock (unsafe) |
| `3.0 kΩ` | ~400 mA | ~1.14C | ⚠️ High |
| `4.0 kΩ` | ~300 mA | ~0.86C | ✅ Safe |
| `4.7 kΩ` | ~255 mA | ~0.73C | ✅ Safe |
| **`10 kΩ`** | **~120 mA** | **~0.34C** | **⭐ Installed** |

---

## 🕹️ Single-Button Controls

One button on `GPIO 6` (`35 ms` debounce) runs the entire device:

| Gesture | Action |
| --- | --- |
| **Single press** | Next emotion / navigate menu / play / feed Koi / camera & scroll / close popup / exit Clock & Flashlight |
| **Double press** (`< 320 ms`) | Trigger **Love Mode** (from Buddy screen) |
| **Long press** (`≥ 550 ms`) | Open Main Menu / select or toggle item / go back |

---

## 📡 BLE, Firmware & Details

<details>
<summary><b>Click to expand BLE specs, Android UART commands & PlatformIO notes</b></summary>

### BLE Integration (`BUDDY` · `ESP_PWR_LVL_N3` · Bonded)
- **iOS ANCS:** 4.5-second OLED alerts for incoming calls, WhatsApp, SMS, and general notifications.
- **Apple CTS (`0x1805` / `0x2A2B`):** Automatic clock sync on bonded connect.
- **HID Profile (`0x1812`):** Remote camera shutter (Consumer Control Volume Up + screen-invert flash) and vertical scroll for Reels/Shorts/TikTok.
- **Android UART RX Commands:**
  - `SETTIME:H:M:S:D:M:Y` — Set clock directly
  - `EPOCH:<unix>` — Set clock from Unix timestamp
  - `CALL:<text>` — Incoming call popup
  - `NOTIF:<title>:<msg>` *(or `NOTIF:<msg>`)* — Notification popup
- **Privacy Menu:** Toggle BLE radio power and notification popups separately (saved in NVS).

### Firmware & Build Config
- Written as a single self-contained `src/main.cpp` in **PlatformIO** (VS Code).
- **Libraries:** `Adafruit SSD1306`, `Adafruit GFX Library`, `NimBLE-Arduino` *(2.x `NimBLEConnInfo&` API)*.
- **Serial & USB:** `upload_speed` / `monitor_speed` pinned to `115200` with `ARDUINO_USB_MODE=1` and `ARDUINO_USB_CDC_ON_BOOT=1`.
- **NVS (`"buddy"`):** 12 high-score slots across 9 games (4 separate scores for Geometry Dash), 12 emotion flags, boot screen flag, BT state, and notification state.

</details>

---

## 📂 Project Structure

```text
DeskBuddy/
├── docs/
│   ├── demo.gif            # 10-second looping preview
│   ├── kamera.jpeg         # Camera mode in action (BLE shutter)
│   └── tp4056-10k-mod.jpg  # Modified TP4056 board (10 kΩ R_PROG)
├── src/
│   └── main.cpp            # Complete firmware (UI, games, Koi pond, BLE)
├── .gitignore
├── LICENSE
├── platformio.ini
└── README.md
```

---

## 🎬 Full Demo Video (YouTube)

<!-- Remove comment markers after replacing VIDEO_ID with your YouTube video ID -->
<!-- [![DeskBuddy Full Demo Video](https://img.youtube.com/vi/VIDEO_ID/hqdefault.jpg)](https://www.youtube.com/watch?v=VIDEO_ID) -->
