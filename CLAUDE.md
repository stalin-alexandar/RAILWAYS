# RAILWAYS - ATP System v3.0

## Project Overview

This is an **Automatic Train Protection (ATP) System** running on an STM32F407VGTx microcontroller. The system implements safety-critical railway signaling and train control functionality with real-time monitoring, CAN bus communication, and flash-based fault logging.

**Target Hardware**: STM32F407G-DISC1 (STM32F407VGTx, ARM Cortex-M4 @ 84 MHz)

**Key Features**:
- Real-time train speed monitoring with dual sensors (ADC + wheel pulse)
- Automatic Train Operation (ATO) with procedural speed control
- CAN bus communication for train-wide coordination
- Flash-based parameter storage and fault logging
- Vigilance monitoring and emergency stop handling
- Junction detection and route indication
- Independent watchdog for safety

## System Architecture

### Hardware Configuration

**Microcontroller**: STM32F407VGTx
- Core: ARM Cortex-M4F with FPU
- Clock: 84 MHz (HSI 16 MHz → PLL)
- Flash: 1024 KB (896 KB code + 128 KB ATP storage)
- RAM: 128 KB
- CCMRAM: 64 KB

**Peripherals Used**:
- **USART2** (PA2/PA3): Debug/command interface with DMA TX
- **ADC1** (PA1): Speed sensor input with DMA double-buffering
- **TIM2** (PA0): Input capture for wheel pulse speed measurement
- **TIM4** (PD12): PWM brake control
- **CAN1** (PB8/PB9): Train network communication @ 500 kbps
- **GPIO**: LEDs (PD12-15), E-Stop (PA0), Vigilance (PB1), Signal (PB0)
- **IWDG**: Independent watchdog (~2s timeout)
- **Flash Sector 11**: Non-volatile parameter and fault log storage

### Memory Map

```
Flash Layout:
0x08000000 - 0x080DFFFF  (896 KB)  Application code
0x080E0000 - 0x080FFFFF  (128 KB)  ATP Storage (Sector 11)
  ├─ 0x080E0000          Parameters (ATP_Params_t with CRC32)
  ├─ 0x080E1000          Fault log (64 entries max)
  └─ 0x080E1800          Journey records

RAM:
0x20000000 - 0x2001FFFF  (128 KB)  Main SRAM
0x10000000 - 0x1000FFFF  (64 KB)   CCM RAM (not used)
```

## Project Structure

```
RAILWAYS/
├── Inc/                      # Header files
│   ├── atp.h                # ATP constants and base types
│   ├── atp_types.h          # Extended types, CAN messages, parameters
│   ├── can.h                # CAN bus driver API
│   ├── flash.h              # Flash storage API
│   └── junction.h           # Junction detection and indication
├── Src/                      # Source files
│   ├── main.c               # Main ATP control loop
│   ├── can.c                # CAN bus implementation
│   ├── flash.c              # Flash storage with CRC32
│   ├── junction.c           # Junction indicator logic
│   ├── syscalls.c           # Newlib syscalls
│   └── sysmem.c             # Memory management
├── Startup/
│   └── startup_stm32f407vgtx.s  # Vector table and startup code
├── ST/STM32F4xx/            # CMSIS device headers
│   └── Include/
│       ├── stm32f407xx.h    # Device peripheral definitions
│       ├── stm32f4xx.h      # Family header
│       └── system_stm32f4xx.h
├── Include/                  # CMSIS Core headers
├── Debug/                    # Build output directory
├── STM32F407VGTX_FLASH.ld   # Linker script (Flash execution)
├── STM32F407VGTX_RAM.ld     # Linker script (RAM execution)
├── .cproject                 # Eclipse CDT project config
├── .project                  # Eclipse project metadata
└── RAILWAYS.launch           # Debug launch configuration
```

## Core Modules

### 1. ATP Safety State Machine (`main.c`)

The ATP system implements a hierarchical state machine with two layers:

**Safety States** (`ATP_State_t`):
- `ATP_NORMAL`: Normal operation, speed within limits
- `ATP_WARNING`: Speed exceeds warning threshold (110 km/h default)
- `ATP_SERVICE_BRAKE`: Speed exceeds service threshold (130 km/h) - 50% brake
- `ATP_STOP`: E-stop button pressed - full brake
- `ATP_EMERGENCY_BRAKE`: Critical fault (overspeed, red signal, vigilance fail) - full brake

**Procedural States** (`ATP_Procedural_t`) - ATO Mode:
- `PROC_IDLE`: Stopped, no movement
- `PROC_ACCEL`: Accelerating to target speed
- `PROC_CRUISE`: Maintaining target speed
- `PROC_COAST`: Coasting within tolerance band
- `PROC_BRAKE`: Braking to lower speed
- `PROC_STOPPING`: Final approach to station stop
- `PROC_ESTOP`: Emergency stop active

**Main Loop** (100 ms cycle):
1. Read speed from ADC and wheel sensor (sensor fusion)
2. Calculate speed trend (accelerating/steady/decelerating)
3. Update odometer
4. Check signal aspects and vigilance timeout
5. Process UART and CAN commands
6. Execute ATP safety state machine
7. Execute procedural control (ATO)
8. Apply brake control (0-100% PWM)
9. Update LED indicators
10. Send CAN status broadcast
11. Kick watchdog

### 2. CAN Bus Communication (`can.c`, `can.h`)

**Configuration**:
- Baudrate: 500 kbps
- ID Format: 29-bit extended
- Pins: PB8 (RX), PB9 (TX)
- RX FIFO: 16 messages (interrupt-driven)

**Message Types**:
- `CAN_ID_ATP_STATUS` (0x18FFA001): Status broadcast (node ID, state, speed, odometer)
- `CAN_ID_ATP_SPEED` (0x18FFA002): Speed report
- `CAN_ID_ATP_COMMAND` (0x18FFA003): Commands from wayside/control center
- `CAN_ID_ATP_FAULT` (0x18FFA004): Fault event notification
- `CAN_ID_WAYSIDE_SIGNAL` (0x18FFB001): Signal aspect updates

**Node Addressing**: 1-8 (configurable), 0xFF = broadcast

**Commands**:
- `'R'`: Reset E-stop
- `'A'`: Acknowledge vigilance
- `'T'`: Set target speed (ATO)

### 3. Flash Storage (`flash.c`, `flash.h`)

**Sector 11 Layout** (128 KB @ 0x080E0000):
- **0x0000**: Parameters (`ATP_Params_t`, 32 bytes with CRC32)
- **0x1000**: Fault log (64 entries × 12 bytes)
- **0x1800**: Journey records

**Parameters Stored**:
- Speed thresholds (warning, service, emergency, max)
- Vigilance timeout (default 30s)
- Acceleration/deceleration rates
- Jerk limit
- Coast tolerance
- CAN node address

**Fault Types Logged**:
- Overspeed
- Vigilance failure
- Red signal violation
- E-stop button press
- CAN bus-off
- Flash errors
- Watchdog resets
- Sensor failures

**Data Integrity**: CRC32 validation on all parameter reads/writes

### 4. Speed Measurement

**Dual Sensor Fusion**:
1. **ADC Speed Sensor** (PA1): Analog voltage proportional to speed
   - DMA double-buffered continuous sampling (8 samples)
   - Filtered average for noise reduction
   - Range: 0-200 km/h

2. **Wheel Pulse Sensor** (TIM2 CH1, PA0): Digital pulse train
   - Input capture mode with interrupt
   - Period measurement in microseconds
   - Calculation: `speed = (pulse_freq × 3600) / pulses_per_km`
   - Default: 2000 pulses/km

**Sensor Selection**: Wheel sensor preferred if valid (0 < speed < 200 km/h), otherwise ADC fallback

### 5. Brake Control

**PWM Output**: TIM4 CH1 (PD12), 1 kHz, 0-100% duty cycle

**Brake Application**:
- `ATP_STOP` / `ATP_EMERGENCY_BRAKE`: 100% brake
- `ATP_SERVICE_BRAKE`: 50% brake
- `PROC_BRAKE` / `PROC_STOPPING`: 30% brake
- Normal operation: 0% (release)

### 6. Junction System (`junction.c`, `junction.h`)

**States**:
- `JUNCTION_NONE`: No junction nearby
- `JUNCTION_APPROACHING`: Within 1000m of junction
- `JUNCTION_DIVERGING`: Taking diverging route
- `JUNCTION_STRAIGHT`: Taking straight route

**Functionality**: Detects approaching junctions based on odometer position and sets route indicators (placeholder for LED control).

## Build System

**IDE**: STM32CubeIDE (Eclipse-based)

**Toolchain**: ARM GCC (arm-none-eabi-gcc)

**Build Configurations**:
- **Debug**: `-g3` debug symbols, no optimization
- **Release**: `-Os` size optimization, `-g0` no debug

**Compiler Flags**:
- `-mcpu=cortex-m4`
- `-mfpu=fpv4-sp-d16`
- `-mfloat-abi=hard`
- `-mthumb`

**Defines**:
- `STM32F407VGTx`
- `STM32F4`
- `STM32F407G_DISC1`
- `DEBUG` (Debug build only)

**Build Commands**:
```bash
# From project root
cd Debug
make all        # Build project
make clean      # Clean build artifacts
```

**Output Files**:
- `RAILWAYS.elf`: ELF executable with debug symbols
- `RAILWAYS.bin`: Raw binary for flashing
- `RAILWAYS.hex`: Intel HEX format
- `RAILWAYS.map`: Memory map and symbol table
- `RAILWAYS.list`: Disassembly listing

## Flashing and Debugging

**Debug Probe**: ST-LINK/V2 (integrated on Discovery board)

**Flash Command** (using STM32CubeProgrammer):
```bash
STM32_Programmer_CLI -c port=SWD -w RAILWAYS.hex -v -rst
```

**Debug Launch**: Use `RAILWAYS.launch` configuration in STM32CubeIDE

**Serial Console**: USART2 @ 115200 baud (PA2=TX, PA3=RX)

## UART Commands

Connect via serial terminal (115200 8N1):

- `R` / `r`: Reset E-stop
- `A` / `a`: Acknowledge vigilance
- `S` / `s`: Print status report
- `P` / `p`: Print parameters
- `T` / `t`: Set target speed (ATO mode)

## Safety Features

1. **Vigilance Monitoring**: Driver must press button every 30s (configurable)
2. **Speed Supervision**: Four-tier speed enforcement (warning → service → emergency)
3. **Signal Enforcement**: Automatic brake on red signal
4. **E-Stop**: Hardware button with interrupt (PA0)
5. **Watchdog**: Independent watchdog resets system if main loop hangs
6. **Fault Logging**: All safety events logged to flash with timestamp
7. **CAN Bus Monitoring**: Bus-off detection and recovery
8. **Sensor Redundancy**: Dual speed sensors with automatic failover

## Configuration Parameters

Default values (can be modified via flash):

```c
Speed Thresholds:
  Warning:    110 km/h
  Service:    130 km/h
  Emergency:  140 km/h
  Maximum:    200 km/h

Timing:
  Vigilance timeout:  30000 ms
  Main loop period:   100 ms

ATO Parameters:
  Acceleration rate:  5 km/h per 100ms
  Deceleration rate:  8 km/h per 100ms
  Jerk limit:         2 km/h per 100ms²
  Coast tolerance:    ±5 km/h

CAN:
  Node address:       1 (range: 1-8)
  Baudrate:           500 kbps
```

## Development Guidelines

### Adding New Features

1. **Peripheral Initialization**: Add init function in `main.c` or separate module
2. **State Machine Integration**: Update ATP state machine if safety-critical
3. **CAN Messages**: Define new message IDs in `atp_types.h`, implement in `can.c`
4. **Flash Storage**: Update sector layout if adding persistent data
5. **Testing**: Verify watchdog behavior, test all fault conditions

### Code Style

- **Naming**: `Module_FunctionName()` for public APIs, `static` for private
- **Constants**: `#define` in UPPER_CASE
- **Types**: `TypeName_t` suffix for typedefs
- **Comments**: Doxygen-style for public APIs, inline for complex logic
- **Error Handling**: Return `-1` on error, `0` on success

### Safety Considerations

- **No Dynamic Allocation**: All memory statically allocated
- **Bounded Loops**: All loops have timeout or maximum iteration count
- **Watchdog**: Must be kicked every loop iteration
- **Interrupt Safety**: Minimize ISR execution time, use volatile for shared data
- **Flash Writes**: Always verify with CRC, preserve existing data on sector erase
- **CAN Filtering**: Validate message IDs and node addresses before processing

## Known Limitations

1. **Junction Database**: Currently placeholder - needs integration with track database
2. **Station Stops**: Station database defined but not implemented in main loop
3. **Journey Records**: Structure defined but save/load not fully integrated
4. **Signal Input**: Only one physical signal input (PB0), needs expansion for multi-aspect
5. **Brake Feedback**: No brake pressure sensor feedback loop
6. **GPS Integration**: No absolute positioning, relies on odometer only

## Testing Checklist

- [ ] Speed measurement accuracy (both sensors)
- [ ] ATP state transitions (all thresholds)
- [ ] E-stop button response time
- [ ] Vigilance timeout enforcement
- [ ] CAN message transmission/reception
- [ ] Flash parameter persistence across power cycles
- [ ] Fault logging (all fault types)
- [ ] Watchdog reset recovery
- [ ] Brake PWM output verification
- [ ] LED indicator patterns
- [ ] UART command processing
- [ ] Sensor failover (ADC ↔ wheel pulse)

## Troubleshooting

**System doesn't start**:
- Check power supply (3.3V)
- Verify ST-LINK connection
- Check for flash corruption (re-flash firmware)

**CAN communication fails**:
- Verify 120Ω termination resistors on bus
- Check CAN_H/CAN_L wiring
- Confirm baudrate matches network (500 kbps)
- Check node address conflicts

**Speed reading incorrect**:
- Calibrate ADC sensor voltage range
- Verify wheel pulse sensor alignment
- Check `WHEEL_PULSES_PER_KM` constant

**Watchdog resets**:
- Check main loop execution time (must be < 2s)
- Look for blocking operations (flash writes, UART polling)
- Verify no infinite loops in ISRs

**Flash write failures**:
- Ensure sector 11 not write-protected
- Check voltage during write (must be stable)
- Verify CRC calculation matches

## References

- **STM32F407 Reference Manual**: RM0090
- **STM32F407 Datasheet**: DS8626
- **ARM Cortex-M4 Programming Manual**: PM0214
- **CAN Specification**: ISO 11898-1
- **Railway Standards**: EN 50126/50128/50129 (informational)

## Version History

- **v3.0** (Current): Full ATP system with CAN, flash, ATO, junction support
- **v2.x**: Basic ATP with speed supervision
- **v1.x**: Initial prototype

## License

Project-specific license (check with project owner)

---

**Last Updated**: 2026-05-01  
**Maintainer**: Project Team  
**Hardware**: STM32F407G-DISC1  
**Firmware Version**: ATP System v3.0
