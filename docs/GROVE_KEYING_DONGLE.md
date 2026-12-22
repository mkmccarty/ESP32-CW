# Cardputer-ADV Grove 2-Pin Paddle & Rig Keying Dongle

This dongle connects **both iambic paddles (or a straight key)** and an **optically isolated transceiver keying output** to the Cardputer-ADV's **Grove HY2.0-4P port (`GPIO 1` & `GPIO 2`)**, leaving the entire 14-pin EXT header 100% free for the **Cap LoRa-1262 + GPS** module.

> **3.3V Logic Safety Warning**
> - **Leave the Grove Red (`5V`) wire disconnected (insulated/taped off).** ESP32-S3 GPIOs are **3.3 V only** and are **not 5 V tolerant**.
> - **Never connect your transceiver's keying jack directly to `GPIO 2`.** Always use the optocoupler / Solid-State Relay (`TLP222A`, `PC817`, or `LTV-817`) to isolate rig voltage and RF from the Cardputer-ADV.

---

## Wiring Diagram

```mermaid
flowchart LR
    subgraph GROVE["Cardputer-ADV Grove Port (HY2.0-4P)"]
        G1["White — GPIO 1 (ADC + internal 3.3V pull-up)"]
        G2["Yellow — GPIO 2 (Digital TX Key Out)"]
        GND["Black — GND"]
        V5["Red — 5V (DO NOT CONNECT)"]
    end

    subgraph PADDLE["3.5mm TRS Paddle Jack (Input)"]
        R_DIT["22 kΩ (1/4W, 1% or 5%)"]
        R_DAH["47 kΩ (1/4W, 1% or 5%)"]
        P_TIP["Tip — DIT (or Straight Key)"]
        P_RING["Ring — DAH"]
        P_SLV["Sleeve — Common GND"]
    end

    subgraph RIG["Isolated Rig Keying Stage (Output)"]
        R_LED["330 Ω (1/4W)"]
        OPTO["SSR / Optocoupler (TLP222A / PC817 / LTV-817)"]
        K_TIP["3.5mm TRS Tip — Rig Key (+)"]
        K_SLV["3.5mm TRS Sleeve — Rig GND (-)"]
    end

    G1 --> R_DIT --> P_TIP
    G1 --> R_DAH --> P_RING
    P_SLV --> GND

    G2 --> R_LED -->|"LED Anode (+)"| OPTO
    OPTO -->|"LED Cathode (-)"| GND
    OPTO -. "Optical Isolation" .-> K_TIP
    OPTO -. "Optical Isolation" .-> K_SLV
```

---

## ASCII Schematic

```text
Cardputer-ADV Grove Port (HY2.0-4P)
====================================
  [Red]    5V   ──── X  (NOT CONNECTED — insulate wire end!)

                                      3.5mm Stereo Jack (Paddles)
                                      ┌─────────────────────────┐
  [White]  G1   ──┬──[ 22 kΩ ]────────┤ Tip    (DIT)            │
  (internal ~45k  │                   │                         │
   pull-up 3.3V)  └──[ 47 kΩ ]────────┤ Ring   (DAH)            │
                                      │                         │
  [Black]  GND  ──┬───────────────────┤ Sleeve (Common)         │
                  │                   └─────────────────────────┘
                  │
                  │                   Optocoupler / SSR (e.g. TLP222A)
                  │                   ┌───────────────┐   3.5mm Jack (Rig Key)
  [Yellow] G2   ──┼──[ 330 Ω ]────────┤ 1 (+)   4 (D) ├───► Tip    (Rig Key)
                  │                   │   LED   MOSFET│
                  └───────────────────┤ 2 (-)   3 (S) ├───► Sleeve (Rig GND)
                                      └───────────────┘
```

> **Note on Polarity:**
> - A **photo-MOS Solid-State Relay (`TLP222A` / `AQY212EH`)** is **non-polarized** on the output (pins 3 & 4) — works with both modern positive-keyed rigs and negative-keyed vintage/QRP rigs!
> - A standard transistor optocoupler (`PC817` / `LTV-817`) is polarized on the output: connect **Collector (pin 4)** to **Rig Tip (+)** and **Emitter (pin 3)** to **Rig Sleeve (GND)**.

---

## Bill of Materials (BOM)

| Qty | Component | Value / Part | Purpose |
| :---: | :--- | :--- | :--- |
| 1 | Grove Cable | HY2.0-4P pigtail | Connects to Cardputer-ADV Grove port |
| 1 | Resistor | **22 kΩ** (1/4 W, 1% or 5%) | DIT paddle leg on `GPIO 1` |
| 1 | Resistor | **47 kΩ** (1/4 W, 1% or 5%) | DAH paddle leg on `GPIO 1` |
| 1 | Resistor | **330 Ω** (1/4 W) | Current limiter (~6 mA) for SSR/opto LED on `GPIO 2` |
| 1 | SSR / Optocoupler | **`TLP222A`** (recommended) or `PC817` / `LTV-817` | Galvanic isolation to transceiver |
| 2 | 3.5 mm TRS Jacks | Stereo female jacks (or cable pigtails) | One for Paddles, one for Rig Key Out |

---

## Voltage Reference & Firmware Thresholds (`GPIO 1`)

The ESP32-S3 enables its internal RTC pull-up (`~45 kΩ` to `3.3 V`) on `GPIO 1` and reads calibrated millivolts (`decodePaddleLadderMv()` in `src/hal/hal_interfaces.h`):

| Paddle State | Resistance to GND | Typical `GPIO 1` Voltage | Firmware Window |
| :--- | :---: | :---: | :---: |
| **Idle (Open)** | ∞ | `~3160 mV` | `> 2400 mV` |
| **DAH Pressed** | `47 kΩ` | `~1680 mV` | `1350 – 2400 mV` |
| **DIT Pressed** | `22 kΩ` | `~1080 mV` | `930 – 1350 mV` |
| **Both Squeezed** | `22 kΩ ‖ 47 kΩ ≈ 15 kΩ` | `~820 mV` | `300 – 930 mV` |
| **Straight Key (Direct)** | `0 Ω` (no resistor) | `~0 mV` | `< 300 mV` |

*(If you ever plug a plain straight key directly between `GPIO 1` and `GND` with no resistors, switch `Mode` to **`Straight Key`** in the **`KEY`** tab — it works automatically!)*

---

## Quick Bench Test (Before Connecting Your Radio)
1. Power on the Cardputer-ADV and confirm **`Paddles: Normal`** and **`Rig Key: Enabled`** in the **`KEY`** tab.
2. Touch **DIT** → you should hear dits on the speaker; touch **DAH** → dahs; squeeze both → alternating dit-dah (Iambic B).
3. Put a multimeter in **continuity / ohms mode** across the **Rig Key 3.5 mm jack** (Tip to Sleeve). Press **`Fn + T`** (Tune mode) — the resistance should drop cleanly from open (`OL`) to `< 2 Ω` (with `TLP222A`) or conduct cleanly (with `PC817`). Press **`Fn + T`** again to exit Tune mode.
