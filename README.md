# 4-Node Dual-Redundant X-by-Wire HIL Control Bench

Four-node hardware-in-the-loop demonstrator for redundant telemetry, frame validation, fault injection, supervisory selection, and HMI. Inspired by automotive ISO 26262 and aerospace DO-178C engineering concepts.

> **Safety boundary:** educational bench prototype only. Not certified, not ISO 26262 ASIL-D compliant, not DO-178C compliant, and not suitable for vehicle or aircraft installation. Firmware handles synthetic command telemetry only; it has no physical actuator output. Use simulated loads only.

## Project highlights

- Four microcontroller nodes: two Arduino Nano telemetry lanes, an ESP32 supervisor and an ESP32-C3 fault injector.
- Configured 50 Hz telemetry, 100 Hz supervisory task and 10 Hz HMI task.
- CRC-8 frame integrity, freshness monitoring, command range checks and supervisory lane selection.
- [Portfolio case study and demonstration guide](portfolio/project-page.md).

## Architecture

```mermaid
flowchart LR
 C3["ESP32-C3<br/>SW2 fault injector"] -->|"9600 baud ASCII"| S["ESP32 supervisor<br/>FreeRTOS voter + OLED"]
 S -->|"Serial1 / 115200"| A["Nano Lane A"]
 S -->|"Serial2 / 115200"| B["Nano Lane B"]
 A -->|"8-byte / 50 Hz"| S
 B -->|"8-byte / 50 Hz"| S
 B --- D["SW1 door + beacon"]
 S --- H["OLED + status LEDs"]
```

## Repository

```text
firmware/esp32_supervisor/esp32_supervisor.ino
firmware/nano_lane_a/nano_lane_a.ino
firmware/nano_lane_b/nano_lane_b.ino
firmware/esp32c3_injector/esp32c3_injector.ino
portfolio/project-page.md
media/hero-normal.jpg
media/failover-u0100.jpg
media/demo.mp4
README.md
```

## Binary frame

8 bytes, transmitted at 50 Hz (20 ms). CRC-8 polynomial `0x07`, init `0x00`, over bytes 1..5.

| Byte | Field | Definition |
|---:|---|---|
| 0 | SOF | `0xAA` |
| 1 | MsgID | `0x10` Lane A / `0x20` Lane B |
| 2 | ActuatorCmd | Synthetic command 0–90 degrees |
| 3 | AliveCounter | 4-bit counter 0–15 |
| 4 | Flags | bit 0 = doorOpen |
| 5 | Reserved | `0x00` |
| 6 | CRC-8 | CRC over bytes 1..5 |
| 7 | EOF | `0x55` |

## Fault injection

| Mode | Stimulus | Expected observation |
|---|---|---|
| `0` | Normal / recovery | Lane A resumes and supervisor requests sync |
| `1` | CRC XOR `0xFF` | Lane A frames rejected |
| `2` | Command `250` inserted after CRC calculation | Frame rejection; this stimulus also invalidates CRC, so it does not independently verify the range check |
| `3` | Silent Lane A | 150 ms freshness timeout |

## States and DTCs

| State | DTC | Behavior |
|---|---|---|
| NORMAL | NONE | Both valid and within tolerance; simulated output follows A |
| FAILOVER_B | U0100_LANE_A_ISO | A invalid; select B |
| FAILOVER_B | P0606_MISCOMPARE | mismatch latch; select B |
| FAILOVER_A | U0101_LANE_B_ISO | B invalid; retain A as sole telemetry source |
| LIMP_HOME | P2106_LIMP_HOME | neither valid; simulated output = 0 |

DTC labels are project-specific demonstrator labels, not OEM diagnostic conformance claims.

## Verified pinout

### ESP32 DevKit 38-pin supervisor

| Function | Pin / configuration |
|---|---|
| SSD1306 SDA / SCL | GPIO 21 / 22, I2C `0x3C` |
| NORMAL / FAULT LEDs | GPIO 23 / GPIO 32 |
| Serial1 Lane A RX / TX | GPIO 25 / 26, 115200 |
| Serial2 Lane B RX / TX | GPIO 33 / 19, 115200 |
| SoftwareSerial C3 RX / TX | GPIO 16 / 17, 9600 |

Use a resistor divider on each 5 V Nano TX-to-ESP32 RX path. Confirm common ground and logic levels.

### Nano #1 Lane A
| Function | Pin |
|---|---|
| UART TX / RX | D1 / D0, 115200 |

### Nano #2 Lane B
| Function | Pin |
|---|---|
| UART TX / RX | D1 / D0, 115200 |
| SW1 door input | D2 to GND, `INPUT_PULLUP` |
| Beacon LED | D5 through 220 Ω to GND |

Beacon is ON when the door input reads HIGH or a supervisor alarm `'A'` is active; `'N'` clears the alarm request. Lane B supports these alarm commands, but the current supervisor firmware does not transmit them.

### ESP32-C3 SuperMini
| Function | Pin |
|---|---|
| UART TX / RX | GPIO 21 / GPIO 20, 9600 |
| SW2 | GPIO 4 to GND, `INPUT_PULLUP` |

## Auto-sync limitation

Supervisor sends `'S'` after 2.5 s boot delay and on transition from a nonzero injector mode to `0`. Both Nanos reset `waveEpochMs` when the byte is received. The two UART writes are sequential, not simultaneous. UART latency, scheduling and oscillator drift mean this does **not** guarantee phase lock within 3 degrees. Measure phase error with a logic analyzer; do not infer synchronization from alive-counter matches. A shared hardware sync edge or timestamped protocol is needed for stronger timing evidence.

## Build and flash

Libraries: `Wire`, `Adafruit_GFX`, `Adafruit_SSD1306`, ESP32 `SoftwareSerial` / `EspSoftwareSerial`; Arduino AVR Boards for Nano.

1. Flash `nano_lane_a.ino` to Nano #1.
2. Flash `nano_lane_b.ino` to Nano #2.
3. **Keep the ESP32 supervisor unplugged from the Nanos while flashing them.** Disconnect external UART wiring from D0/D1, flash over USB, then reconnect with power off.
4. Flash `esp32c3_injector.ino` to the C3.
5. Flash `esp32_supervisor.ino` to the ESP32 DevKit.
6. Power from a controlled bench supply and verify OLED, diagnostics, grounds and level shifting.

## Bench validation checklist

- Check both lanes' frame rate, IDs, CRC and command range.
- Confirm reject counters respond to modes 1 and 2.
- Confirm A timeout and B selection in mode 3.
- Measure actual lane phase error over time.
- Verify recovery and record false mismatch / failover rates.
- Test parser, CRC, timeout and voter transitions independently.

## Static review findings and validation limits

- The alive counter is transmitted and range-checked, but sequence progression is not monitored; repeated valid frames can refresh the freshness timer.
- The mismatch counter increments on supervisor iterations, not necessarily on distinct received frames.
- Two disagreeing lanes alone cannot establish which lane is correct; selection of B is a configured policy, not proof of fault isolation.
- OLED transfers occur while holding the shared mutex; actual supervisory timing and jitter need measurement.
- Configured rates, thresholds and expected transitions are not measured performance results. Compilation, hardware testing and timing validation remain pending.

## Future roadmap

- **SN65HVD230 CAN bus upgrade:** evaluate a CAN physical layer, termination, message IDs, bus loading, error counters and fault containment.
- **MPU6050 IMU attitude voting:** add timestamped calibrated inertial samples and sensor plausibility checks as a separate bench experiment.
- Add explicit lane acknowledgements, timestamps, measured synchronization error, automated test reports and unit tests.

This project demonstrates embedded communication and HIL concepts. It does not establish functional-safety compliance with ISO 26262 or DO-178C.
