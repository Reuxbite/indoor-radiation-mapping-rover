# Indoor Radiation-Mapping Rover

ESP32 firmware and Python Tkinter controller for a four-wheel rover with L298N motor driver and proposed SEN0463 pulse input. This is prototype code; physical integration and radiation mapping have not been validated.

## Setup

1. Copy `ESP32_WiFi_Radiation_Rover/secrets.example.h` to `ESP32_WiFi_Radiation_Rover/secrets.h` and enter your own hotspot credentials. The local secrets file is ignored by Git.
2. Select an ESP32 board in Arduino IDE, install Arduino-ESP32 board support, and upload `ESP32_WiFi_Radiation_Rover.ino`.
3. Join the laptop to the same hotspot. Read the ESP32 IP from Serial Monitor at 115200 baud.
4. Run `python rover_controller.py`, enter that IP, and hold W/A/S/D or arrow keys. Release or press STOP to stop.

UDP port is 4210. Firmware stops motion after 1200 ms without a renewed command, waits 2000 ms after stopping, then begins pulse counting. It sends status every 500 ms.

## Pin map

| Function | ESP32 GPIO |
| --- | ---: |
| L298N ENA | 25 |
| IN1, IN2 | 32, 33 |
| IN3, IN4 | 16, 17 |
| L298N ENB | 18 |
| Intended Geiger pulse | 27 |

Confirm the SEN0463 supply, common ground and pulse output level before connecting it to ESP32 GPIO. This code does not implement autonomous navigation, position tagging, SD logging, or a radiation heatmap.
