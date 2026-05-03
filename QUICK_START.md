# ATP System v3.0 - Quick Implementation Guide

**Target**: STM32F407G-DISC1  
**Status**: Ready for Hardware Testing  
**Date**: 2026-05-01

---

## 🚀 Quick Start (5 Minutes)

### 1. Hardware Setup
```
STM32F407G-DISC1 Board Connections:
├─ USB Cable → ST-LINK (programming & power)
├─ PA2 (TX) → USB-Serial adapter RX (115200 baud)
├─ PA3 (RX) → USB-Serial adapter TX
├─ PB8 (CAN_RX) → CAN transceiver
├─ PB9 (CAN_TX) → CAN transceiver
├─ PA1 → Speed sensor (0-3.3V analog)
├─ PA0 → Wheel pulse sensor (digital)
├─ PB0 → Signal input (pull-up, active low)
├─ PB1 → Vigilance button (pull-up, active low)
└─ PD12 → Brake PWM output
```

### 2. Build & Flash
```bash
# Open STM32CubeIDE
File → Open Projects from File System
Select: C:\Users\acer\STM32CubeIDE\workspace_1.18.0\RAILWAYS

# Build
Project → Build All (Ctrl+B)

# Flash & Debug
Run → Debug (F11)
```

### 3. First Boot Test
```
Serial Console (115200 8N1):
=== ATP System v3.0 [84 MHz] ===
DMA ADC | DMA UART | CAN | Flash | ATO
Commands: R=Reset  A=Ack  S=Status  T=Target  P=Params

Expected LEDs:
PD15 (Blue) = ATP_NORMAL state
```

---

## 📋 Pre-Flight Checklist

### Hardware Verification
- [ ] Board powers up (3.3V stable)
- [ ] ST-LINK detected by PC
- [ ] Serial console shows boot message
- [ ] All 4 LEDs (PD12-15) functional
- [ ] CAN transceiver powered and connected
- [ ] Speed sensor connected (ADC reads 0-4095)
- [ ] Wheel sensor connected (pulses detected)

### Software Verification
- [ ] Project builds without errors
- [ ] Firmware flashes successfully
- [ ] Watchdog kicks every 100ms
- [ ] Serial commands respond ('S', 'P', 'A', 'R')
- [ ] CAN messages transmit (check with analyzer)
- [ ] Flash parameters read correctly
- [ ] ADC DMA buffer updates

---

## 🧪 Basic Test Sequence

### Test 1: System Boot (2 min)
```
1. Power on board
2. Check serial output for boot message
3. Verify LED PD15 (blue) is ON
4. Send 'P' command → check parameters
5. Send 'S' command → check status

Expected: System in ATP_NORMAL, PROC_IDLE
```

### Test 2: Vigilance System (1 min)
```
1. Wait 30 seconds (vigilance timeout)
2. System should enter ATP_EMERGENCY_BRAKE
3. LED PD14 (red) should turn ON
4. Send 'A' command to acknowledge
5. System returns to ATP_NORMAL

Expected: Vigilance enforced, reset works
```

### Test 3: E-Stop Button (30 sec)
```
1. Press PA0 button (E-stop)
2. System enters ATP_STOP immediately
3. All LEDs turn ON
4. Send 'R' command to reset
5. System returns to ATP_NORMAL

Expected: Immediate stop, reset functional
```

### Test 4: Speed Measurement (2 min)
```
1. Apply 1.65V to PA1 (ADC input)
2. Expected speed: ~100 km/h
3. Send 'S' command to verify
4. Vary voltage 0-3.3V
5. Speed should vary 0-200 km/h

Expected: Linear speed response
```

### Test 5: CAN Communication (3 min)
```
1. Connect CAN analyzer to bus
2. System sends status every 100ms
3. ID: 0x18FFA001 + node_id
4. Data: [node, state, proc, signal, speed_L, speed_H, odo...]
5. Send command message to node
6. System responds to 'R', 'A', 'T' commands

Expected: Periodic status, command response
```

### Test 6: Flash Storage (2 min)
```
1. Send 'P' command → note parameters
2. Power cycle board
3. Send 'P' command again
4. Parameters should match

Expected: Parameters persist across resets
```

### Test 7: Brake Control (1 min)
```
1. Connect oscilloscope to PD12
2. Trigger E-stop (PA0)
3. PWM should go to 100% duty cycle
4. Reset E-stop
5. PWM returns to 0%

Expected: 1 kHz PWM, 0-100% range
```

---

## 🔧 Common Issues & Solutions

### Issue: No Serial Output
```
Solution:
- Check baud rate (115200)
- Verify PA2/PA3 connections
- Check USB-Serial adapter drivers
- Try different terminal (PuTTY, TeraTerm)
```

### Issue: CAN Messages Not Sending
```
Solution:
- Verify 120Ω termination on bus
- Check CAN_H/CAN_L not swapped
- Confirm CAN transceiver powered (5V or 3.3V)
- Check node address (default = 1)
- Verify 500 kbps baudrate on analyzer
```

### Issue: Watchdog Resets Continuously
```
Solution:
- Check main loop execution time
- Verify no blocking operations
- Check for infinite loops in ISRs
- Increase watchdog timeout (IWDG->RLR)
```

### Issue: ADC Reads Zero
```
Solution:
- Check PA1 configured as analog input
- Verify voltage range (0-3.3V max)
- Check ADC reference voltage (VDDA = 3.3V)
- Verify DMA is running (check adc_buffer_ready flag)
```

### Issue: Flash Write Fails
```
Solution:
- Check voltage during write (must be stable)
- Verify sector 11 not write-protected
- Check flash busy timeout (increase if needed)
- Verify CRC calculation correct
```

### Issue: LEDs Not Working
```
Solution:
- Check PD12-15 configured as outputs
- Verify LED polarity (active high)
- Check GPIO ODR register values
- Test with simple blink code first
```

---

## 📊 Expected Behavior

### Normal Operation
```
State:          ATP_NORMAL
Proc State:     PROC_IDLE (no target speed)
Speed:          0 km/h (sensors at rest)
LED:            PD15 (Blue) ON
Brake:          0% (released)
CAN:            Status broadcast every 100ms
Vigilance:      OK (button pressed within 30s)
```

### Warning State (Speed > 110 km/h)
```
State:          ATP_WARNING
LED:            PD13 (Orange) ON
Brake:          0% (warning only)
Action:         Reduce speed below 110 km/h
```

### Service Brake (Speed > 130 km/h)
```
State:          ATP_SERVICE_BRAKE
LED:            PD14 (Red) BLINKING
Brake:          50%
Action:         Automatic braking applied
```

### Emergency Brake
```
Triggers:       - Speed > 140 km/h
                - Red signal (PB0 = LOW)
                - Vigilance timeout (30s)
State:          ATP_EMERGENCY_BRAKE
LED:            PD14 (Red) STEADY
Brake:          100%
Action:         Full brake, log fault to flash
```

### E-Stop
```
Trigger:        PA0 button pressed
State:          ATP_STOP
LED:            All LEDs ON
Brake:          100%
Recovery:       Send 'R' command or CAN reset
```

---

## 🎯 Performance Targets

### Timing
```
Main Loop:              100 ms ± 5 ms
Watchdog Kick:          Every loop (< 2s)
CAN Status:             Every 100 ms
E-Stop Response:        < 10 ms
Vigilance Check:        Every loop
Flash Write:            < 50 ms
```

### Accuracy
```
Speed Measurement:      ± 2 km/h
Odometer:               ± 1% over 10 km
Brake PWM:              ± 1% duty cycle
CAN Timing:             ± 10 ms
```

### Reliability
```
Uptime Target:          > 24 hours continuous
Flash Endurance:        > 10,000 write cycles
CAN Error Rate:         < 0.1%
Watchdog Resets:        0 (in normal operation)
```

---

## 📝 Test Log Template

```
ATP System v3.0 - Test Log
Date: ___________
Tester: ___________
Board S/N: ___________

[ ] Test 1: System Boot          PASS / FAIL
    Notes: _________________________________

[ ] Test 2: Vigilance System     PASS / FAIL
    Notes: _________________________________

[ ] Test 3: E-Stop Button        PASS / FAIL
    Notes: _________________________________

[ ] Test 4: Speed Measurement    PASS / FAIL
    Notes: _________________________________

[ ] Test 5: CAN Communication    PASS / FAIL
    Notes: _________________________________

[ ] Test 6: Flash Storage        PASS / FAIL
    Notes: _________________________________

[ ] Test 7: Brake Control        PASS / FAIL
    Notes: _________________________________

Overall Result: PASS / FAIL
Signature: ___________
```

---

## 🔍 Debug Commands

### Serial Console Commands
```
R / r    Reset E-stop
A / a    Acknowledge vigilance
S / s    Print status (speed, state, odometer)
P / p    Print parameters (thresholds, timeouts)
T / t    Set target speed (ATO mode)
```

### CAN Commands (via CAN bus)
```
ID: 0x18FFA003 + (node_id << 8)
Data[0]: node_id
Data[1]: command ('R', 'A', 'T')
Data[2]: target_speed (for 'T' command)
```

### Debug Breakpoints (Suggested)
```
main.c:630   - Main loop entry
main.c:709   - ATP state machine
main.c:810   - Watchdog kick
can.c:82     - CAN RX interrupt
flash.c:249  - Fault logging
```

---

## 📞 Support Resources

### Documentation
- `CLAUDE.md` - Complete technical documentation
- `IMPLEMENTATION_ASSESSMENT.md` - Code quality analysis
- `README.md` - Quick reference

### Reference Manuals
- STM32F407 Reference Manual (RM0090)
- STM32F407 Datasheet (DS8626)
- ARM Cortex-M4 Programming Manual (PM0214)

### Tools
- STM32CubeIDE - Development environment
- STM32CubeProgrammer - Flash programming
- CAN Analyzer - Bus monitoring
- Logic Analyzer - Signal debugging
- Oscilloscope - PWM verification

---

## ✅ Success Criteria

Your implementation is successful when:
- [x] System boots and shows banner
- [x] All 7 basic tests pass
- [x] No watchdog resets in 1 hour
- [x] CAN messages transmit correctly
- [x] Flash parameters persist
- [x] E-stop responds < 10ms
- [x] Vigilance enforced at 30s
- [x] Speed measurement accurate ± 2 km/h
- [x] Brake PWM output verified
- [x] All LEDs indicate correct states

---

**Ready to implement!** 🚀

Start with Test 1 (System Boot) and work through the sequence.
Document any issues in the test log.

Good luck with your ATP system implementation!
