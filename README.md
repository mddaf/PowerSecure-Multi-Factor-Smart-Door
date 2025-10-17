# Advanced Multi-Factor Security Access Control System

![Arduino](https://img.shields.io/badge/microcontroller-arduino-green)
![C++](https://img.shields.io/badge/language-c++-blue)

A **robust, power-resilient, multi-factor smart lock** integrating **RFID, fingerprint, Bluetooth, and motion-triggered** authentication, designed for reliability, sustainability, and modularity.

---

## Features
- Multi-factor authentication (RFID + Fingerprint)
- EEPROM-backed lockout timer (resumes after reboot)
- Bluetooth-based admin control (STATUS, RESET, UNLOCK)
- LCD and buzzer feedback interface
- Ultrasonic motion detection to activate authentication window
- Power-efficient, modular component design

---

## Hardware Components

| Component            | Qty | Interface | Description              |
|----------------------|-----|-----------|---------------------------|
| Arduino Uno R3       | 1   | Base      | Main controller board     |
| MFRC522 RFID Module  | 1   | SPI       | RFID card authentication  |
| R307 Fingerprint     | 1   | UART      | Fingerprint verification  |
| HC-SR04 Ultrasonic   | 1   | Digital   | Motion trigger detection  |
| HC-05 Bluetooth      | 1   | UART      | Wireless admin commands   |
| LCD 16x2 (I2C, 0x27) | 1   | I2C       | User display interface    |
| SG90 Micro Servo     | 1   | PWM       | Physical lock actuator    |
| Piezo Buzzer         | 1   | Digital   | Audio feedback alerts     |
| Reset Button         | 1   | Digital   | Admin reset control       |
| Power & Cables       | -   | -         | Supporting components     |

**Total cost:** ~4,963 BDT

---

## Circuit Wiring

| Module             | Arduino Pins                       |
|--------------------|------------------------------------|
| MFRC522 RFID       | VCC→3.3V, GND→GND, RST→D9, SDA→D10, MOSI→D11, MISO→D12, SCK→D13 |
| Fingerprint Sensor | VCC→5V, GND→GND, TX→D2, RX→D3      |
| HC-05 Bluetooth    | TXD→D0, RXD→D1, VCC→5V, GND→GND    |
| HC-SR04 Ultrasonic | VCC→5V, GND→GND, Trig→D6, Echo→D7  |
| LCD I2C Display    | VCC→5V, GND→GND, SDA→A4, SCL→A5    |
| Servo Motor        | VCC→5V, GND→GND, Signal→D4         |
| Buzzer             | +→D5, –→GND                        |
| Push Button        | Leg1→D8, Leg2→GND                 |

---

## Quick Start

### 1. Build the Circuit  
Assemble components per the wiring table on a breadboard or custom PCB.

### 2. Flash the Firmware
```
git clone https://github.com/your-org/multi-factor-smart-doorlock.git
```

Then open the `code.ino` file using **Arduino IDE**, install these libraries:
- MFRC522
- Adafruit Fingerprint Sensor Library
- EEPROM
- LiquidCrystal_I2C

Upload the code to your **Arduino Uno** via USB.

### 3. Enrollment  
- Register authorized RFID tags or card UIDs in the sketch.  
- Enroll fingerprints using the Adafruit sensor interface.

### 4. Run & Operate  
1. Approach door → Ultrasonic sensor activates.  
2. Scan RFID card and fingerprint within timeout window.  
3. On success → Servo unlocks.  
4. On failure (3+ times) → Progressive lockout starts with EEPROM persistence.  
5. Bluetooth accepts:  
   - `STATUS` — Current system status  
   - `RESET` — Reset lockout  
   - `UNLOCK` — Manual unlock command  

---

## Example Code Snippet

```
if (ultrasonicTriggered()) {
  if (authRFID() && authFingerprint()) {
    unlockDoor();
  } else {
    if (++failCount >= MAX_ATTEMPTS) {
      startLockout();
      saveToEEPROM(lockoutEndTime);
    }
  }
}
```



---

## Sustainability
- EEPROM writes every **5 seconds** for endurance safety.
- Overflow-safe millis() handling for 49.7-day uptime.
- Modular construction promotes component reuse and low waste.
- Designed for low-power operation with efficient sensing intervals.

---

## Future Enhancements
- Upgrade HC-05 to **encrypted BLE** for secure communication.
- Add **EEPROM wear-leveling** or replace with **FRAM** storage.
- IoT integration with alert notifications.
- Tamper detection and camera-based security.

---

## Contributors

| Name | ID | Role |
|------|----|------|
| Md. Dodi Al Fayed | 22301325 | Hardware Integration Lead |
| Ummahuny Ateka | 22201085 | Firmware Developer |
| Shabnam Sharmin Tarin | 22201031 | Security & Logic Lead |
| Synthia Akter Promi | 22201216 | UI & Bluetooth Developer |
| Md. Shoyeb Hasan Sayem | 24241320 | Testing & Documentation |

---

## References

- Arduino Documentation, "A guide to EEPROM" (write latency and endurance).  
  [https://docs.arduino.cc/learn/programming/eeprom-guide/](https://docs.arduino.cc/learn/programming/eeprom-guide/)

- PJRC, "EEPROM Arduino Library, Non-volatile data storage" (endurance per address).  
  [https://www.pjrc.com/teensy/td_libs_EEPROM.html](https://www.pjrc.com/teensy/td_libs_EEPROM.html)

- Black Electronics, "Worried about millis() timer overflow?" (overflow-safe patterns).  
  [https://black-electronics.com/posts/worried-about-millis-timer-overflow/](https://black-electronics.com/posts/worried-about-millis-timer-overflow/)

- Random Nerd Tutorials, "Fingerprint Sensor Module with Arduino" (library usage and enrollment).  
  [https://randomnerdtutorials.com/fingerprint-sensor-module-with-arduino/](https://randomnerdtutorials.com/fingerprint-sensor-module-with-arduino/)

- Adafruit, "Optical Fingerprint Sensor Guide" (module/library capability overview).  
  [https://cdn-learn.adafruit.com/downloads/pdf/adafruit-optical-fingerprint-sensor.pdf](https://cdn-learn.adafruit.com/downloads/pdf/adafruit-optical-fingerprint-sensor.pdf)

- CircuitDigest, "Arduino RFID Tutorial: Complete RC522 Guide" (UID reading).  
  [https://circuitdigest.com/microcontroller-projects/interfacing-rfid-reader-module-with-arduino](https://circuitdigest.com/microcontroller-projects/interfacing-rfid-reader-module-with-arduino)

- Random Nerd Tutorials, "ESP32 with MFRC522 RFID Reader/Writer" (UID reading method).  
  [https://randomnerdtutorials.com/esp32-mfrc522-rfid-reader-arduino/](https://randomnerdtutorials.com/esp32-mfrc522-rfid-reader-arduino/)

- How To Mechatronics, "HC-SR04 and Arduino – Complete Guide" (echo timing and distance formula).  
  [https://howtomechatronics.com/tutorials/arduino/ultrasonic-sensor-hc-sr04/](https://howtomechatronics.com/tutorials/arduino/ultrasonic-sensor-hc-sr04/)

- Arduino Forum, "Using HC-SR04 – derivation of 58.2 constant" (distance conversion reasoning).  
  [https://forum.arduino.cc/t/using-hc-sr-04/457118](https://forum.arduino.cc/t/using-hc-sr-04/457118)

- ArduinoYard, "HC-05 With Arduino – A Complete Guide" (wiring and serial considerations).  
  [https://arduinoyard.com/hc-05-with-arduino/](https://arduinoyard.com/hc-05-with-arduino/)

- DeepBlueMbedded, "Arduino I2C LCD 16×2 Interfacing" (address 0x27 and initialization).  
  [https://deepbluembedded.com/arduino-i2c-lcd/#content](https://deepbluembedded.com/arduino-i2c-lcd/#content)
  

---

© 2025 BRAC University Robotics Lab.
