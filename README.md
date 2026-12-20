<div align="center">

<img src="docs/assets/phoenix-logo.png" alt="Project PHOENIX circuit-inspired phoenix emblem" width="220">

# Project PHOENIX

**An autonomous, self-healing heterogeneous embedded computing platform (in development)**

*Built to fail. Engineered to recover.*

![Milestone](https://img.shields.io/badge/milestone-v0.2-orange)
![Language](https://img.shields.io/badge/language-C-blue)
![Recorded host tests](https://img.shields.io/badge/recorded%20host%20tests-36%20of%2036%20passed-green)
![Status](https://img.shields.io/badge/status-active%20development-informational)

[Project introduction (PDF)](docs/project-introduction.pdf) · [Architecture](#architecture) · [Quick start](#quick-start) · [Roadmap](#development-roadmap)

</div>

## Overview

What happens when a microcontroller stops responding while an embedded system is running?

PHOENIX is a personal embedded-systems engineering project exploring how a heterogeneous network of microcontrollers can communicate reliably, detect failures, recover communication, and eventually redistribute compatible tasks to backup computing nodes.

Rather than starting with a finished architecture, the platform is being developed incrementally, with each milestone tested on real hardware and recorded in Git. The project combines AI-assisted firmware development with hands-on hardware bring-up, validation, and learning.

**Current milestone: v0.2 — custom binary communication protocol.** Automatic task failover, distributed execution, visual verification and the dashboard are roadmap items, not yet implemented.

## Architecture

```mermaid
flowchart TD
    S["STM32 Nucleo-F446RE<br/>Supervisor"]
    W["ESP32<br/>Primary worker"]
    B["ESP8266 NodeMCU<br/>Backup worker — planned"]
    C["ESP32-CAM<br/>Visual monitor — planned"]
    S <-->|"UART · 115200 baud"| W
    S -. "Planned task failover" .-> B
    W -. "Planned visual verification" .-> C
    B -. "Planned visual verification" .-> C
```

Solid connections show the validated communication link. Dashed connections represent planned system relationships, not a finalized physical interface.

| Device | Responsibility | Status |
|---|---|---|
| STM32 Nucleo-F446RE | Supervisor; sends requests, validates replies and detects communication failures | Validated |
| ESP32 | Primary worker; receives and responds to PHOENIX protocol packets | Validated |
| ESP8266 NodeMCU | Backup worker for compatible tasks | Planned |
| AI-Thinker ESP32-CAM | Visual verification of physical fault indicators | Planned |

## Implemented functionality

### v0.1 — Bidirectional UART communication

- STM32-to-ESP32 communication over UART.
- ASCII PING/PONG request-response exchange.
- Round-trip time measurement.
- Detection of missing replies and recovery of communication after the worker becomes available again.

### v0.2 — PHOENIX binary protocol

- Device addressing and command identifiers.
- Explicit frame boundaries and payload length.
- CRC-16/CCITT-FALSE for accidental corruption detection.
- Packet encoder and decoder implemented in portable C.
- Byte-oriented finite state machine parser.
- Sequence tracking and response validation.
- Bounded retransmission on failed exchanges.
- Recovery after corrupted and incomplete frames.

CRC provides error detection, not authentication or encryption. PHOENIX v0.2 is an experimental prototype, not a production-grade fault-tolerant or safety-certified system.

## Hardware setup

The validated STM32-to-ESP32 link uses **3.3 V UART, 115200 baud, 8 data bits, no parity, 1 stop bit (8N1)**.

| STM32 Nucleo-F446RE | ESP32 | Connection |
|---|---|---|
| USART1 TX / PA9 (D8) | UART2 RX / GPIO16 | Supervisor to worker |
| USART1 RX / PA10 (D2) | UART2 TX / GPIO17 | Worker to supervisor |
| GND | GND | Common ground |

Power both development boards through their own USB connections and connect their grounds. Do not connect 5 V logic to the UART pins. The STM32 USART2/ST-LINK virtual COM port and ESP32 USB-to-UART interface are used for local diagnostic logs.

## Protocol specification (v0.2)

The wire format is independent of the C structure's in-memory layout. A frame contains 10 fixed bytes plus 0–64 payload bytes.

| Field | Size | Description |
|---|---:|---|
| SOF | 2 bytes | Start-of-frame markers: `A5 5A` |
| Version | 1 byte | Wire-protocol version: `01` |
| Source | 1 byte | Sender device address |
| Destination | 1 byte | Receiver device address |
| Command | 1 byte | Operation or response identifier |
| Sequence | 1 byte | Request/response correlation |
| Length | 1 byte | Payload size in bytes (0–64) |
| Payload | 0–64 bytes | Command-specific data |
| CRC | 2 bytes | CRC-16, high byte first |

**CRC parameters:** polynomial `0x1021`, initial value `0xFFFF`, no reflection, final XOR `0x0000`. The checksum covers the version through the final payload byte and excludes the SOF markers and CRC itself.

Example: STM32 sends a PING with sequence 1 and no payload.

```text
A5 5A 01 01 02 01 01 00 08 88
```

| Address | Device |
|---|---|
| `0x01` | STM32 supervisor |
| `0x02` | ESP32 primary worker |
| `0x03` | ESP8266 backup worker (reserved/planned) |
| `0x04` | ESP32-CAM visual monitor (reserved/planned) |
| `0x05` | Host (reserved) |

The protocol also defines status, task, acknowledgement and error command identifiers. Defining a command identifier does not imply that distributed task execution has been implemented.

## Quick start

### Prerequisites

- STM32CubeIDE for the Nucleo-F446RE project.
- ESP-IDF v5.3.1 for the ESP32 worker.
- A native C compiler (GCC on Linux or WSL) for host unit tests.
- USB cables and jumper wires.

### ESP32 worker

Open an ESP-IDF command prompt in the repository root.

```bat
cd firmware\esp32_worker
idf.py build
idf.py -p COM9 flash monitor
```

Replace `COM9` with the serial port assigned to your ESP32. Stop the monitor with Ctrl+] before using another program on that port.

### STM32 supervisor

1. Open or import the existing project in `firmware/stm32_supervisor/` using STM32CubeIDE.
2. Build the project and flash the Nucleo-F446RE using its onboard ST-LINK.
3. Connect the UART wiring listed above and power the ESP32 worker.
4. Open the STM32 ST-LINK virtual COM port at 115200 baud to view request/response logs.

For example, using Python's pyserial tools (replace COM10 with your ST-LINK port):

```powershell
python -m serial.tools.miniterm COM10 115200
```

Expected successful v0.2 exchange:

```text
[TX] PING | SEQ=12 | ATTEMPT=1
[RX] PONG | SEQ=12 | RTT=4 ms
[OK] CRC and sequence validated
[OK] ESP32 worker online
```

The sequence number and round-trip time vary between exchanges.

## Host unit tests

From the repository root in a Linux or WSL shell, compile and run the portable protocol tests with strict compiler warnings enabled:

```bash
mkdir -p build
for test in crc encoder decoder parser; do
    gcc -std=c11 -Wall -Wextra -Werror -pedantic \
        -Iprotocol \
        protocol/phoenix_protocol.c \
        protocol/phoenix_parser.c \
        "tests/test_${test}.c" \
        -o "build/test_${test}" || exit 1
    "./build/test_${test}" || exit 1
done
```

Recorded v0.2 results:

| Test suite | Passed |
|---|---:|
| CRC | 4/4 |
| Encoder | 7/7 |
| Decoder | 13/13 |
| FSM stream parser | 12/12 |
| **Total** | **36/36** |

## Hardware validation

| Milestone | Observed result |
|---|---|
| v0.1 | PING/PONG round-trip time of 1–2 ms |
| v0.2 | Binary PING/PONG round-trip time of approximately 3–4 ms |
| v0.2 | Corrupted frames rejected |
| v0.2 | Incomplete-frame timeout and recovery |
| v0.2 | Bounded retry behavior |
| v0.2 | Worker unavailable detected; communication resumed after the worker was restored |

Round-trip times are sample observations from serial logs, not statistically controlled benchmark results. Recovery after the worker is restored demonstrates communication recovery; it does not demonstrate automatic task migration or autonomous repair of the worker.

## Repository structure

```text
project-phoenix/
├── docs/
│   ├── assets/
│   │   └── phoenix-logo.png
│   └── project-introduction.pdf
├── firmware/
│   ├── esp32_worker/        # ESP-IDF project
│   └── stm32_supervisor/    # STM32CubeIDE project
├── protocol/               # Portable CRC, encoder, decoder and FSM parser
├── tests/                  # Four host test suites
├── .gitignore
└── README.md
```

Generated build artifacts are excluded from version control. The STM32 firmware includes copies of the portable protocol and parser; changes to the shared implementation should be synchronized and retested across both targets.

## Development roadmap

| Version | Milestone | Status |
|---|---|---|
| v0.1 | STM32–ESP32 communication | ✅ Complete |
| v0.2 | Custom binary protocol | ✅ Complete |
| v0.3 | Distributed task execution | Planned |
| v0.4 | Heartbeat and failure detection | Planned |
| v0.5 | ESP8266 automatic task failover | Planned |
| v0.6 | Embedded black box recorder | Planned |
| v0.7 | ESP32-CAM visual fault verification | Planned |
| v0.8 | Real-time monitoring dashboard | Planned |
| v0.9 | Automated fault injection and benchmarking | Planned |
| v1.0 | Integrated self-healing embedded prototype | Target |

## Version history

- `v0.1` — validated bidirectional UART, PING/PONG, RTT observations and communication recovery.
- `v0.2` — portable binary protocol, 36 passing host tests, CRC fault injection, partial-frame recovery and bounded retransmission.

## Engineering Notes

PHOENIX is developed by **Vaidyanathan** as part of the Engineering Notes series. Future updates will document implementation decisions, experiments, reliability measurements and lessons learned from each milestone.

Third-party SDK and driver files remain subject to their respective license terms and notices.

---

**Built to fail. Engineered to recover.**
