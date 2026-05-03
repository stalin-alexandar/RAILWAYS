# ATP System v3.0 - Railway Safety Control

Advanced Automatic Train Protection system for STM32F407VGTx microcontroller.

## Quick Start

### Hardware Requirements
- STM32F407G-DISC1 board
- CAN transceiver (for train network)
- Speed sensors (ADC + wheel pulse)
- Brake control interface
- Signal inputs

### Build & Flash
```bash
# Open in STM32CubeIDE
File → Open Projects from File System → Select RAILWAYS folder

# Build
Project → Build All (Ctrl+B)

# Flash & Debug
Run → Debug (F11)
```

### Serial Console
- Port: USART2 (PA2=TX, PA3=RX)
- Baud: 115200, 8N1
- Commands: R (reset), A (ack), S (status), P (params)

## System Overview

**Core Features:**
- Real-time speed monitoring (dual sensors)
- Automatic Train Operation (ATO)
- CAN bus @ 500 kbps
- Flash-based fault logging
- Vigilance monitoring
- Emergency stop handling
- Junction detection

**Safety States:**
- NORMAL → WARNING → SERVICE_BRAKE → EMERGENCY_BRAKE → STOP

**Main Loop:** 100ms cycle with watchdog protection

## Project Structure

```
Inc/        - Header files (atp.h, can.h, flash.h, junction.h)
Src/        - Source files (main.c, can.c, flash.c, junction.c)
Startup/    - Vector table and startup code
ST/         - CMSIS device headers
Debug/      - Build output
*.ld        - Linker scripts
```

## Key Files

- `main.c` - ATP state machine and main control loop
- `can.c` - CAN bus driver (500 kbps, 29-bit extended IDs)
- `flash.c` - Non-volatile storage (Sector 11, CRC32 protected)
- `junction.c` - Junction detection and route indication

## Configuration

Default parameters (stored in flash):
- Speed limits: 110/130/140/200 km/h (warning/service/emergency/max)
- Vigilance timeout: 30 seconds
- CAN node address: 1 (range 1-8)
- Accel/decel rates: 5/8 km/h per 100ms

## Documentation

See **CLAUDE.md** for complete documentation including:
- Detailed architecture
- Memory map
- Module descriptions
- Build instructions
- Safety features
- Troubleshooting guide

## Safety Critical

This is safety-critical railway software. All modifications must:
- Maintain watchdog kick in main loop
- Preserve fault logging functionality
- Validate all flash writes with CRC32
- Test all ATP state transitions
- Verify brake control response times

## License

Project-specific (check with owner)

---
**Version:** 3.0  
**Target:** STM32F407VGTx @ 84 MHz  
**Updated:** 2026-05-01
