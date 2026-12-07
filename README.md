# SMART FAN TURNTABLE 2027

### Designed & Built by LIFEHACKSTOGO

An ESP32-powered smartphone-controlled turntable featuring automatic positioning, inductive metal detection, PWM fan control and real-time RPM monitoring.

## Features

- Smartphone control via Wi-Fi
- No internet connection required
- Automatic homing using a Balluff inductive sensor
- Absolute and relative angular positioning
- Adjustable stepper motor speed
- PWM fan speed control
- Real-time RPM monitoring
- Red, yellow and green status LEDs
- Acoustic feedback via buzzer
- Automatic demo mode with progress indicator
- STOP ALL function

## Automatic Demo Mode

| Position | Fan Power | Measured RPM |
|---|---|---|
| 0° | OFF | 0 |
| 90° | 30% | 570 |
| 180° | 60% | 1080 |
| 270° | MAX | 1680 |
| 360° | OFF | 0 |

## Hardware

- ESP32 WROOM-32
- 28BYJ-48 stepper motor
- ULN2003 motor driver
- Balluff inductive proximity sensor
- Noctua 12V PWM fan
- Traffic light LED module
- Buzzer
- NPN transistors and resistors
- 5V and 12V power supplies

## Project Documentation

- [Complete Wiring Diagram](Complete_Wiring_Diagram.pdf)
- [Project Documentation](Project_Documentation.pdf)
- [Bill of Materials](Bill_of_Materials.pdf)

## Source Code

Two Arduino sketch versions are available:

- Standard Edition – Manual smartphone control
- Automatic Demo Edition – Full automatic demonstration

Download each sketch into a separate folder matching its filename.

## Getting Started

1. Assemble the hardware according to the wiring diagram.
2. Install Arduino IDE and ESP32 board support.
3. Select ESP32 Dev Module.
4. Upload the selected Arduino sketch.
5. Connect your smartphone to the ESP32 Wi-Fi network.

**Wi-Fi:** Lifehackstogo-Turntable

**Default password:** 12345678

**Web interface:** http://192.168.4.1

6. Start AUTO HOME.
7. Select the desired position or start AUTOMATIC DEMO.

## Important Notes

- All power supplies must share a common ground.
- Never connect 12V directly to an ESP32 GPIO.
- Verify the sensor voltage divider and buzzer voltage before assembly.
- Angular positioning uses open-loop stepper motor control.
- RPM values are measured results and may vary.

## YouTube

Watch the project demonstration on the LIFEHACKSTOGO YouTube channel.

**POWERED BY LIFEHACKSTOGO**

Explore. Build. Automate.
