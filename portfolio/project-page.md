# 4-Node Dual-Redundant X-by-Wire HIL Control Bench

**Embedded Systems · HIL Testing · Redundancy · Fault Injection · FreeRTOS**

![Normal bench operation](../media/hero-normal.jpg)

## Overview

A four-node Hardware-in-the-Loop demonstrator exploring redundant telemetry, frame integrity checks, stale-data detection, fault injection, supervisory lane selection and operator feedback. Two Arduino Nano nodes generate synthetic command telemetry; an ESP32 supervises both; an ESP32-C3 selects fault modes.

The project is inspired by automotive ISO 26262 and aerospace DO-178C assurance concepts. It is an educational prototype, not a certified or standards-compliant safety system.

## Architecture

```mermaid
flowchart TB
 I["ESP32-C3<br/>Fault injector + SW2"] --> S["ESP32<br/>FreeRTOS supervisor + OLED"]
 S --> A["Nano Lane A<br/>Primary telemetry"]
 S --> B["Nano Lane B<br/>Redundant telemetry"]
 A --> S
 B --> S
 B --- D["SW1 door switch + beacon"]
 S --> H["OLED + status LEDs"]
```

## Engineering highlights

- Dual 50 Hz telemetry lanes using an 8-byte binary UART frame.
- CRC-8 validation, SOF/EOF and message-ID checks, 0–90 degree plausibility check.
- 150 ms stale-data watchdog and 3-degree comparison threshold.
- ESP32 FreeRTOS voter task at 100 Hz and HMI task at 10 Hz.
- ESP32-C3 fault selector for CRC corruption, implausible command and silent-lane tests.
- OLED, NORMAL / FAULT LEDs, Lane B door switch and beacon indicator.

## Demonstration media

- Normal operation: `media/hero-normal.jpg`
- Lane A isolation / Lane B selection: `media/failover-u0100.jpg`
- Video: `media/demo.mp4`

![Failover demonstration](../media/failover-u0100.jpg)

## Test scenarios

| Test | Stimulus | Expected result |
|---|---|---|
| Nominal | Mode `0` | Both lanes valid; normal state if values are within tolerance |
| CRC fault | Mode `1` | Lane A frames rejected |
| Plausibility fault | Mode `2` | Command 250 rejected |
| Silent lane | Mode `3` | Lane A times out; Lane B selected |
| Recovery | Return to `0` | Lane A resumes and supervisor requests epoch sync |

## Important timing limitation

The supervisor sends `'S'` to the two UARTs sequentially. Nano receive latency and oscillator drift prevent this from proving deterministic synchronization or a 3-degree phase bound. That threshold is a configured comparison rule, not a verified timing guarantee.

## Skills demonstrated

Embedded C++ · ESP32 · Arduino Nano · ESP32-C3 · FreeRTOS · UART · CRC-8 · watchdogs · binary protocols · fault injection · OLED HMI · hardware bring-up · bench validation

## Resume-ready bullets

- Built a four-node HIL demonstrator using ESP32 and Arduino platforms to explore dual-lane telemetry monitoring and supervisory failover.
- Implemented an 8-byte UART protocol with CRC-8, alive counters, message validation and 150 ms freshness monitoring.
- Developed a FreeRTOS supervisor with 100 Hz voter and 10 Hz OLED / LED HMI tasks.
- Created an ESP32-C3 fault injector to exercise CRC, plausibility and silent-lane failure scenarios.
- Documented timing limitations and validation needs, distinguishing best-effort UART epoch reset from deterministic synchronization.

## 30-second demo shot list / script

| Time | Shot | Script |
|---:|---|---|
| 0–4 s | Wide shot of four nodes | “This is my four-node dual-redundant HIL control bench.” |
| 4–9 s | OLED normal state | “Two Nano nodes stream synthetic command telemetry to an ESP32 supervisor.” |
| 9–15 s | Press SW2; show fault mode | “The ESP32-C3 injects CRC and plausibility faults.” |
| 15–21 s | Silent mode; show Lane A isolated | “When Lane A becomes stale, the supervisor detects the timeout and selects Lane B telemetry.” |
| 21–26 s | Show SW1 and beacon | “Lane B also monitors a door input and drives a local beacon indicator.” |
| 26–30 s | Wide shot / repo URL | “This bench demonstrates embedded communication, fault handling and HMI concepts.” |

## Safety statement

Synthetic telemetry only; no physical actuator output. Not suitable for vehicle or aircraft use. ISO 26262 ASIL-D and DO-178C are engineering inspirations only; no compliance or certification is claimed.
