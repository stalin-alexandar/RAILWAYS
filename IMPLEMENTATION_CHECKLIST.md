# ATP System v3.0 - Implementation Checklist

**Project**: RAILWAYS - Automatic Train Protection System  
**Version**: 3.0  
**Date Started**: ___________  
**Implementer**: ___________  

---

## 📋 Pre-Implementation Checklist

### Documentation Review
- [ ] Read INDEX.md (navigation guide)
- [ ] Read README.md (quick overview)
- [ ] Review PROJECT_SUMMARY.md (executive summary)
- [ ] Study ARCHITECTURE_DIAGRAM.md (system structure)
- [ ] Read CLAUDE.md sections 1-6 (core documentation)
- [ ] Review QUICK_START.md (test procedures)
- [ ] Check IMPLEMENTATION_ASSESSMENT.md (quality analysis)

### Hardware Preparation
- [ ] STM32F407G-DISC1 board available
- [ ] USB cable for ST-LINK
- [ ] USB-Serial adapter (for USART2 debug)
- [ ] CAN transceiver module
- [ ] Speed sensor (ADC input, 0-3.3V)
- [ ] Wheel pulse sensor (digital)
- [ ] Signal input switch/button
- [ ] Vigilance button
- [ ] E-Stop button
- [ ] Brake output interface (PWM)
- [ ] Breadboard and jumper wires
- [ ] Power supply (3.3V/5V)

### Software Tools
- [ ] STM32CubeIDE installed
- [ ] STM32CubeProgrammer installed
- [ ] Serial terminal (PuTTY/TeraTerm) installed
- [ ] CAN analyzer software (if available)
- [ ] Git (for version control)
- [ ] Text editor for documentation

### Test Equipment
- [ ] Multimeter
- [ ] Oscilloscope (for PWM verification)
- [ ] Logic analyzer (optional)
- [ ] CAN bus analyzer (optional)

---

## 🔧 Hardware Setup Checklist

### Board Connections
- [ ] Connect USB cable to ST-LINK
- [ ] Verify 3.3V power LED on
- [ ] Connect PA2 (TX) to USB-Serial RX
- [ ] Connect PA3 (RX) to USB-Serial TX
- [ ] Connect GND between board and USB-Serial
- [ ] Connect PB8 (CAN_RX) to CAN transceiver
- [ ] Connect PB9 (CAN_TX) to CAN transceiver
- [ ] Connect PA1 to speed sensor output
- [ ] Connect PA0 to wheel pulse sensor
- [ ] Connect PB0 to signal input (pull-up)
- [ ] Connect PB1 to vigilance button (pull-up)
- [ ] Connect PA0 to E-Stop button (pull-down)
- [ ] Connect PD12 to brake PWM interface
- [ ] Verify all LEDs (PD12-15) accessible

### CAN Bus Setup
- [ ] CAN transceiver powered (3.3V or 5V)
- [ ] 120Ω termination resistor installed
- [ ] CAN_H and CAN_L connected correctly
- [ ] CAN analyzer connected (if available)

### Sensor Setup
- [ ] Speed sensor calibrated (0-3.3V = 0-200 km/h)
- [ ] Wheel pulse sensor aligned
- [ ] Signal input tested (high/low)
- [ ] Buttons tested (pull-up/pull-down)

---

## 💻 Software Setup Checklist

### Project Setup
- [ ] Open STM32CubeIDE
- [ ] Import RAILWAYS project
- [ ] Verify project builds without errors
- [ ] Check Debug configuration
- [ ] Verify linker script (STM32F407VGTX_FLASH.ld)
- [ ] Check include paths
- [ ] Verify compiler flags

### Build Configuration
- [ ] Select Debug configuration
- [ ] Build project (Ctrl+B)
- [ ] Check for warnings
- [ ] Verify .elf file generated
- [ ] Check binary size (~30-50 KB expected)

### Flash Programming
- [ ] Connect ST-LINK
- [ ] Verify board detected
- [ ] Flash firmware (Run → Debug)
- [ ] Verify programming successful
- [ ] Check for flash errors

---

## 🧪 Basic Testing Checklist (7 Tests)

### Test 1: System Boot ✅
**Duration**: 2 minutes  
**Date**: ___________  
**Result**: PASS / FAIL

- [ ] Power on board
- [ ] Serial console shows boot message
- [ ] Boot message: "=== ATP System v3.0 [84 MHz] ==="
- [ ] LED PD15 (Blue) turns ON
- [ ] Send 'P' command → parameters displayed
- [ ] Send 'S' command → status displayed
- [ ] System in ATP_NORMAL state
- [ ] System in PROC_IDLE state

**Notes**: _________________________________________________

---

### Test 2: Vigilance System ✅
**Duration**: 1 minute  
**Date**: ___________  
**Result**: PASS / FAIL

- [ ] Wait 30 seconds without pressing vigilance button
- [ ] System enters ATP_EMERGENCY_BRAKE
- [ ] LED PD14 (Red) turns ON
- [ ] Brake PWM goes to 100%
- [ ] Fault logged to flash
- [ ] Send 'A' command to acknowledge
- [ ] System returns to ATP_NORMAL
- [ ] LED PD15 (Blue) turns ON

**Notes**: _________________________________________________

---

### Test 3: E-Stop Button ✅
**Duration**: 30 seconds  
**Date**: ___________  
**Result**: PASS / FAIL

- [ ] Press PA0 button (E-stop)
- [ ] System enters ATP_STOP immediately (<10ms)
- [ ] All LEDs (PD12-15) turn ON
- [ ] Brake PWM goes to 100%
- [ ] Fault logged to flash
- [ ] Send 'R' command to reset
- [ ] System returns to ATP_NORMAL
- [ ] LEDs return to normal pattern

**Notes**: _________________________________________________

---

### Test 4: Speed Measurement ✅
**Duration**: 2 minutes  
**Date**: ___________  
**Result**: PASS / FAIL

- [ ] Apply 0V to PA1 → Speed = 0 km/h
- [ ] Apply 1.65V to PA1 → Speed ≈ 100 km/h
- [ ] Apply 3.3V to PA1 → Speed ≈ 200 km/h
- [ ] Send 'S' command to verify speed
- [ ] Speed reading accurate ± 2 km/h
- [ ] Test wheel pulse sensor (if available)
- [ ] Verify sensor fusion working

**Notes**: _________________________________________________

---

### Test 5: CAN Communication ✅
**Duration**: 3 minutes  
**Date**: ___________  
**Result**: PASS / FAIL

- [ ] Connect CAN analyzer to bus
- [ ] System sends status every 100ms
- [ ] CAN ID: 0x18FFA001 + node_id
- [ ] Data format correct (8 bytes)
- [ ] Send CAN command 'R' (reset)
- [ ] System responds to command
- [ ] Send CAN command 'A' (acknowledge)
- [ ] System responds to command
- [ ] No CAN errors detected

**Notes**: _________________________________________________

---

### Test 6: Flash Storage ✅
**Duration**: 2 minutes  
**Date**: ___________  
**Result**: PASS / FAIL

- [ ] Send 'P' command → note parameters
- [ ] Trigger fault (E-stop or vigilance)
- [ ] Power cycle board
- [ ] Send 'P' command → parameters match
- [ ] Fault count increased
- [ ] CRC validation working
- [ ] Flash read/write functional

**Notes**: _________________________________________________

---

### Test 7: Brake Control ✅
**Duration**: 1 minute  
**Date**: ___________  
**Result**: PASS / FAIL

- [ ] Connect oscilloscope to PD12
- [ ] Normal operation → PWM = 0%
- [ ] Trigger E-stop → PWM = 100%
- [ ] Measure PWM frequency ≈ 1 kHz
- [ ] Reset E-stop → PWM = 0%
- [ ] Test service brake (speed > 130 km/h)
- [ ] Verify PWM = 50% for service brake

**Notes**: _________________________________________________

---

## 🔍 Advanced Testing Checklist

### Speed Supervision Testing
- [ ] Speed < 110 km/h → ATP_NORMAL
- [ ] Speed > 110 km/h → ATP_WARNING (LED Orange)
- [ ] Speed > 130 km/h → ATP_SERVICE_BRAKE (50% brake)
- [ ] Speed > 140 km/h → ATP_EMERGENCY_BRAKE (100% brake)
- [ ] Speed reduction → state transitions correct
- [ ] Fault logging for overspeed

### Signal Enforcement Testing
- [ ] Signal clear (PB0 = HIGH) → Normal operation
- [ ] Signal red (PB0 = LOW) → Emergency brake
- [ ] Fault logged for red signal violation
- [ ] System stops before signal
- [ ] Reset after signal clears

### Procedural Control (ATO) Testing
- [ ] Set target speed via UART ('T' command)
- [ ] System enters PROC_ACCEL
- [ ] Speed increases at configured rate
- [ ] System enters PROC_CRUISE at target
- [ ] System enters PROC_COAST within tolerance
- [ ] Reduce target → System enters PROC_BRAKE
- [ ] System enters PROC_STOPPING at low speed

### CAN Network Testing
- [ ] Multiple nodes communicate
- [ ] Broadcast messages received
- [ ] Node addressing correct
- [ ] Command filtering works
- [ ] Bus-off recovery functional
- [ ] Error handling working

### Stress Testing
- [ ] Continuous operation (1 hour)
- [ ] No watchdog resets
- [ ] No memory leaks
- [ ] No unexpected behavior
- [ ] Temperature stable
- [ ] Power consumption normal

---

## 📊 Performance Validation

### Timing Measurements
- [ ] Main loop period: 100ms ± 5ms
- [ ] E-Stop response: < 10ms
- [ ] Vigilance timeout: 30s ± 1s
- [ ] CAN status period: 100ms ± 10ms
- [ ] Watchdog kick: Every loop

### Accuracy Measurements
- [ ] Speed measurement: ± 2 km/h
- [ ] Odometer: ± 1% over 10 km
- [ ] Brake PWM: ± 1% duty cycle
- [ ] CAN timing: ± 10ms

### Resource Usage
- [ ] Flash usage: < 10% (< 90 KB)
- [ ] RAM usage: < 15% (< 20 KB)
- [ ] CPU usage: < 30%
- [ ] Stack usage: < 50%

---

## 🐛 Issue Tracking

### Issues Found

**Issue #1**:  
Description: _________________________________________________  
Severity: Critical / High / Medium / Low  
Status: Open / In Progress / Resolved  
Resolution: _________________________________________________

**Issue #2**:  
Description: _________________________________________________  
Severity: Critical / High / Medium / Low  
Status: Open / In Progress / Resolved  
Resolution: _________________________________________________

**Issue #3**:  
Description: _________________________________________________  
Severity: Critical / High / Medium / Low  
Status: Open / In Progress / Resolved  
Resolution: _________________________________________________

---

## ✅ Final Validation

### Safety Validation
- [ ] All safety features tested
- [ ] E-Stop response verified
- [ ] Vigilance enforcement confirmed
- [ ] Speed supervision working
- [ ] Fault logging functional
- [ ] Watchdog protection active
- [ ] No safety-critical issues

### Functional Validation
- [ ] All peripherals working
- [ ] All sensors reading correctly
- [ ] CAN communication functional
- [ ] Flash storage reliable
- [ ] State machines correct
- [ ] LED indicators accurate

### Performance Validation
- [ ] Timing requirements met
- [ ] Accuracy requirements met
- [ ] Resource usage acceptable
- [ ] No performance issues

### Documentation
- [ ] Test results documented
- [ ] Issues logged
- [ ] Changes documented
- [ ] Configuration recorded

---

## 📝 Sign-Off

### Implementation Complete
- [ ] All basic tests passed (7/7)
- [ ] All advanced tests passed
- [ ] Performance validated
- [ ] Safety validated
- [ ] Documentation complete
- [ ] Ready for next phase

**Implementer Signature**: ___________  
**Date**: ___________

**Reviewer Signature**: ___________  
**Date**: ___________

---

## 🚀 Next Phase

### Ready for:
- [ ] Integration testing
- [ ] System integration
- [ ] Field testing
- [ ] Production deployment
- [ ] Safety certification

**Notes**: _________________________________________________

---

**Checklist Version**: 1.0  
**Project Version**: ATP System v3.0  
**Last Updated**: 2026-05-01
