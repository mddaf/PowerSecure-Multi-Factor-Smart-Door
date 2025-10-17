/**
 * ===============================================
 * SMART DOOR LOCK SYSTEM 
 * ===============================================
 * Features: RFID + Fingerprint + Motion + Bluetooth
 * Hardware: Arduino Uno optimized version
 * Bluetooth: Hardware Serial (D0/D1)
 * Fixed: Lockout countdown survives power loss
 * ===============================================
 */
#include <SPI.h>
#include <MFRC522.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <SoftwareSerial.h>
#include <Servo.h>
#include <EEPROM.h>
#include <Adafruit_Fingerprint.h>

// ===== CONFIGURATION =====
#define AUTHORIZED_RFID_UID "446F6C05"
#define MIN_FP_CONFIDENCE 50
#define MAX_AUTHORIZED_FP_ID 10
#define MOTION_TRIGGER_DISTANCE 5.0
#define MOTION_STABLE_READINGS 3

// ===== PIN DEFINITIONS =====
#define TRIG_PIN 2
#define ECHO_PIN 3
#define BUZZER_PIN A3
#define FP_RX 5
#define FP_TX 6
#define SERVO_PIN 7
#define RFID_RST_PIN 9
#define RFID_SS_PIN 10
#define RESET_BTN A1

// ===== EEPROM ADDRESSES =====
#define EEPROM_ALERT_COUNT 0
#define EEPROM_LOCKOUT_REMAINING 1
#define EEPROM_LAST_SAVE_TIME 5
#define EEPROM_INIT_FLAG 9
#define EEPROM_INIT_VALUE 0xAA

// ===== TIMING CONSTANTS =====
const unsigned long LOCKOUT_TIMES[] = {0, 300000, 900000, 3600000, 7200000}; // 0, 5m, 15m, 1h, 2h
#define AUTH_TIMEOUT 10000
#define SUB_AUTH_TIMEOUT 8000
#define DOOR_UNLOCK_TIME 10000
#define RESET_HOLD_TIME 5000
#define MAX_FAILED_ATTEMPTS 3
#define MAX_ALERT_LEVEL 4
#define LOCKOUT_UPDATE_INTERVAL 1000
#define EEPROM_SAVE_INTERVAL 5000

// ===== HARDWARE OBJECTS =====
LiquidCrystal_I2C lcd(0x27, 16, 2);
MFRC522 rfid(RFID_SS_PIN, RFID_RST_PIN);
SoftwareSerial fpSerial(FP_RX, FP_TX);
Adafruit_Fingerprint finger = Adafruit_Fingerprint(&fpSerial);
Servo doorLock;

// ===== SYSTEM STATE =====
struct SystemState {
    uint8_t mismatchCount = 0;
    uint8_t alertCount = 0;
    unsigned long originalLockoutDuration = 0;
    unsigned long lockoutStartMillis = 0;
    bool systemLocked = false;
    float lastDistance = 999.0;
    uint8_t motionCount = 0;
    bool motionDetected = false;
    unsigned long lastMotionCheck = 0;
    unsigned long resetPressStart = 0;
    bool resetHeld = false;
    bool resetCountdown = false;
    unsigned long lastLockoutUpdate = 0;
    unsigned long lastEEPROMSave = 0;
} state;

// ===== FUNCTION DECLARATIONS =====
bool initHardware();
void loadData();
void saveData();
void updateLockoutEEPROM();
float measureDistance();
bool checkMotion();
void handleMotion();
bool authenticate();
bool checkRFID();
bool checkFingerprint();
uint8_t scanFP();
void handleAuthFail();
void handleBreach();
bool isLocked();
void showLockout();
unsigned long getRemainingTime();
void unlockDoor();
void playTone(uint16_t freq, uint16_t dur);
void playSuccess();
void playFail();
void playAlarm();
void checkReset();
void performReset();
void showMsg(const String& line1, const String& line2 = "");
void showReady();
String formatTime(unsigned long ms);
void checkBT();
void processBTCmd(const String& cmd);
void sendBT(const String& msg);

// ===== SETUP =====
void setup() {
    Serial.begin(9600);
    delay(1000);
    
    if (initHardware()) {
        loadData();
        if (isLocked()) {
            showLockout();
        } else {
            showReady();
        }
    } else {
        showMsg("SYSTEM ERROR", "Check Hardware");
    }
}

// ===== MAIN LOOP =====
void loop() {
    checkReset();
    checkBT();
    
    if (isLocked()) {
        if (millis() - state.lastLockoutUpdate >= LOCKOUT_UPDATE_INTERVAL) {
            showLockout();
            state.lastLockoutUpdate = millis();
        }
        updateLockoutEEPROM();
        delay(100);
        return;
    } else {
        if (state.systemLocked) {
            state.systemLocked = false;
            state.originalLockoutDuration = 0;
            state.lockoutStartMillis = 0;
            saveData();
            showReady();
        }
    }
    
    if (checkMotion()) {
        handleMotion();
    }
    
    delay(50);
}

// ===== HARDWARE INITIALIZATION =====
bool initHardware() {
    fpSerial.begin(9600);
    SPI.begin();
    
    lcd.init();
    lcd.backlight();
    rfid.PCD_Init();
    doorLock.attach(SERVO_PIN);
    doorLock.write(0);
    
    pinMode(TRIG_PIN, OUTPUT);
    pinMode(ECHO_PIN, INPUT);
    pinMode(BUZZER_PIN, OUTPUT);
    pinMode(RESET_BTN, INPUT_PULLUP);
    
    showMsg("Initializing...", "Please wait...");
    
    digitalWrite(TRIG_PIN, LOW);
    float testDist = measureDistance();
    
    finger.begin(9600);
    delay(100);
    bool fpOK = finger.verifyPassword();
    if (!fpOK) {
        fpSerial.begin(9600);
        finger.begin(9600);
        delay(500);
        fpOK = finger.verifyPassword();
    }
    
    if (fpOK) {
        finger.getTemplateCount();
    }
    
    if (EEPROM.read(EEPROM_INIT_FLAG) != EEPROM_INIT_VALUE) {
        EEPROM.write(EEPROM_ALERT_COUNT, 0);
        EEPROM.put(EEPROM_LOCKOUT_REMAINING, 0UL);
        EEPROM.put(EEPROM_LAST_SAVE_TIME, 0UL);
        EEPROM.write(EEPROM_INIT_FLAG, EEPROM_INIT_VALUE);
    }
    
    state.lastDistance = measureDistance();
    return fpOK;
}

void loadData() {
    state.alertCount = EEPROM.read(EEPROM_ALERT_COUNT);
    unsigned long savedRemaining = 0;
    EEPROM.get(EEPROM_LOCKOUT_REMAINING, savedRemaining);
    
    if (state.alertCount > MAX_ALERT_LEVEL) {
        state.alertCount = 0;
    }
    
    if (savedRemaining > 0) {
        state.originalLockoutDuration = savedRemaining;
        state.lockoutStartMillis = millis();
        state.systemLocked = true;
    } else {
        state.originalLockoutDuration = 0;
        state.systemLocked = false;
        state.lockoutStartMillis = 0;
    }
}

void saveData() {
    EEPROM.write(EEPROM_ALERT_COUNT, state.alertCount);
    unsigned long currentRemaining = getRemainingTime();
    EEPROM.put(EEPROM_LOCKOUT_REMAINING, currentRemaining);
    EEPROM.put(EEPROM_LAST_SAVE_TIME, millis());
}

void updateLockoutEEPROM() {
    if (millis() - state.lastEEPROMSave >= EEPROM_SAVE_INTERVAL) {
        unsigned long remaining = getRemainingTime();
        if (remaining > 0) {
            EEPROM.put(EEPROM_LOCKOUT_REMAINING, remaining);
            EEPROM.put(EEPROM_LAST_SAVE_TIME, millis());
        }
        state.lastEEPROMSave = millis();
    }
}

// ===== MOTION DETECTION =====
float measureDistance() {
    digitalWrite(TRIG_PIN, LOW);
    delayMicroseconds(2);
    digitalWrite(TRIG_PIN, HIGH);
    delayMicroseconds(10);
    digitalWrite(TRIG_PIN, LOW);
    
    unsigned long duration = pulseIn(ECHO_PIN, HIGH, 30000);
    return (duration == 0) ? -1 : (duration * 0.034) / 2;
}

bool checkMotion() {
    if (millis() - state.lastMotionCheck < 100) return false;
    state.lastMotionCheck = millis();
    
    float dist = measureDistance();
    if (dist < 0) return false;
    
    if (dist <= MOTION_TRIGGER_DISTANCE) {
        state.motionCount++;
        if (state.motionCount >= MOTION_STABLE_READINGS && !state.motionDetected) {
            state.motionDetected = true;
            return true;
        }
    } else {
        if (state.motionCount > 0) state.motionCount--;
        if (state.motionCount == 0) state.motionDetected = false;
    }
    
    state.lastDistance = dist;
    return false;
}

void handleMotion() {
    showMsg("Motion Detected", "RFID or Finger");
    
    playTone(2000, 200);
    delay(200);
    playTone(2000, 200);
    
    if (authenticate()) {
        unlockDoor();
    } else {
        handleAuthFail();
    }
}

// ===== AUTHENTICATION =====
bool authenticate() {
    unsigned long start = millis();
    bool rfidDone = false, fpDone = false;
    
    while (millis() - start < AUTH_TIMEOUT) {
        if (!rfidDone && rfid.PICC_IsNewCardPresent() && rfid.PICC_ReadCardSerial()) {
            rfidDone = true;
            if (checkRFID()) {
                showMsg("RFID: VALID", "Place finger...");
                unsigned long fpStart = millis();
                while (millis() - fpStart < SUB_AUTH_TIMEOUT) {
                    if (checkFingerprint()) {
                        rfid.PICC_HaltA();
                        rfid.PCD_StopCrypto1();
                        return true;
                    }
                    delay(100);
                }
                showMsg("RFID: VALID", "FP: TIMEOUT");
            } else {
                showMsg("RFID: INVALID", "");
            }
            rfid.PICC_HaltA();
            rfid.PCD_StopCrypto1();
            delay(2000);
            return false;
        }
        
        if (!fpDone && checkFingerprint()) {
            fpDone = true;
            showMsg("FP: VALID", "Present RFID...");
            unsigned long rfidStart = millis();
            while (millis() - rfidStart < SUB_AUTH_TIMEOUT) {
                if (rfid.PICC_IsNewCardPresent() && rfid.PICC_ReadCardSerial()) {
                    bool rfidOK = checkRFID();
                    rfid.PICC_HaltA();
                    rfid.PCD_StopCrypto1();
                    if (rfidOK) return true;
                    showMsg("FP: VALID", "RFID: INVALID");
                    delay(2000);
                    return false;
                }
                delay(100);
            }
            showMsg("FP: VALID", "RFID: TIMEOUT");
            delay(2000);
            return false;
        }
        delay(100);
    }
    
    showMsg("Auth Timeout", "");
    delay(2000);
    return false;
}

bool checkRFID() {
    String uid = "";
    for (byte i = 0; i < rfid.uid.size; i++) {
        if (rfid.uid.uidByte[i] < 0x10) uid += "0";
        uid += String(rfid.uid.uidByte[i], HEX);
    }
    uid.toUpperCase();
    String auth = String(AUTHORIZED_RFID_UID);
    auth.toUpperCase();
    return (uid == auth);
}

bool checkFingerprint() {
    return (scanFP() == FINGERPRINT_OK);
}

uint8_t scanFP() {
    uint8_t p = finger.getImage();
    if (p != FINGERPRINT_OK) return p;
    
    p = finger.image2Tz();
    if (p != FINGERPRINT_OK) return p;
    
    p = finger.fingerFastSearch();
    if (p != FINGERPRINT_OK) return p;
    
    return (finger.confidence >= MIN_FP_CONFIDENCE && 
            finger.fingerID <= MAX_AUTHORIZED_FP_ID) ? FINGERPRINT_OK : FINGERPRINT_NOTFOUND;
}

// ===== SECURITY =====
void handleAuthFail() {
    state.mismatchCount++;
    
    if (state.mismatchCount >= MAX_FAILED_ATTEMPTS) {
        handleBreach();
    } else {
        showMsg("AUTH FAILED", "Attempts: " + String(state.mismatchCount));
        playFail();
        delay(2000);
        showReady();
    }
}

void handleBreach() {
    state.alertCount = min(state.alertCount + 1, MAX_ALERT_LEVEL);
    state.originalLockoutDuration = LOCKOUT_TIMES[min(state.alertCount, MAX_ALERT_LEVEL)];
    state.lockoutStartMillis = millis();
    state.systemLocked = true;
    state.mismatchCount = 0;
    
    saveData();
    
    showMsg("BREACH LEVEL", String(state.alertCount));
    playAlarm();
    
    state.lastLockoutUpdate = 0;
    showLockout();
}

bool isLocked() {
    if (state.originalLockoutDuration == 0 || state.lockoutStartMillis == 0) {
        return false;
    }
    
    unsigned long currentTime = millis();
    
    unsigned long elapsed;
    if (currentTime >= state.lockoutStartMillis) {
        elapsed = currentTime - state.lockoutStartMillis;
    } else {
        elapsed = (0xFFFFFFFF - state.lockoutStartMillis) + currentTime + 1;
    }
    
    return (elapsed < state.originalLockoutDuration);
}

void showLockout() {
    unsigned long remaining = getRemainingTime();
    
    if (remaining == 0) {
        return;
    }
    
    String timeStr = formatTime(remaining);
    showMsg("LOCKED", timeStr);
}

unsigned long getRemainingTime() {
    if (state.originalLockoutDuration == 0 || state.lockoutStartMillis == 0) {
        return 0;
    }
    
    unsigned long currentTime = millis();
    
    unsigned long elapsed;
    if (currentTime >= state.lockoutStartMillis) {
        elapsed = currentTime - state.lockoutStartMillis;
    } else {
        elapsed = (0xFFFFFFFF - state.lockoutStartMillis) + currentTime + 1;
    }
    
    if (elapsed >= state.originalLockoutDuration) {
        return 0;
    }
    
    return state.originalLockoutDuration - elapsed;
}

// ===== HARDWARE CONTROL =====
void unlockDoor() {
    showMsg("ACCESS GRANTED", "Door Unlocked");
    
    doorLock.write(90);
    playSuccess();
    state.mismatchCount = 0;
    saveData();
    
    delay(DOOR_UNLOCK_TIME);
    
    doorLock.write(0);
    showMsg("Door Locked", "Ready");
    delay(2000);
    showReady();
}

void playTone(uint16_t freq, uint16_t dur) {
    tone(BUZZER_PIN, freq, dur);
    delay(dur);
    noTone(BUZZER_PIN);
}

void playSuccess() {
    playTone(1000, 200);
    delay(100);
    playTone(1500, 200);
    delay(100);
    playTone(2000, 300);
}

void playFail() {
    playTone(500, 300);
    delay(200);
    playTone(300, 500);
}

void playAlarm() {
    for (int i = 0; i < 5; i++) {
        playTone(2500, 200);
        delay(100);
        playTone(1500, 200);
        delay(100);
    }
}

// ===== RESET FUNCTIONS =====
void checkReset() {
    bool pressed = !digitalRead(RESET_BTN);
    unsigned long now = millis();
    
    if (pressed && !state.resetHeld) {
        state.resetPressStart = now;
        state.resetHeld = true;
        state.resetCountdown = false;
    }
    
    if (state.resetHeld && pressed) {
        unsigned long holdTime = now - state.resetPressStart;
        
        if (holdTime >= 3000 && !state.resetCountdown) {
            state.resetCountdown = true;
            showMsg("Reset in 2s", "Release=Cancel");
        }
        
        if (holdTime >= RESET_HOLD_TIME) {
            performReset();
            state.resetHeld = false;
            state.resetCountdown = false;
        }
    }
    
    if (!pressed && state.resetHeld) {
        state.resetHeld = false;
        if (state.resetCountdown) {
            showMsg("Reset Cancelled", "");
            delay(1000);
            if (isLocked()) {
                showLockout();
            } else {
                showReady();
            }
        }
        state.resetCountdown = false;
    }
}

void performReset() {
    state.alertCount = 0;
    state.originalLockoutDuration = 0;
    state.lockoutStartMillis = 0;
    state.mismatchCount = 0;
    state.systemLocked = false;
    
    saveData();
    
    showMsg("RESET COMPLETE", "System Cleared");
    
    for (int i = 0; i < 3; i++) {
        playTone(1000, 300);
        delay(200);
    }
    
    delay(2000);
    showReady();
}

// ===== BLUETOOTH =====
void checkBT() {
    static String cmdBuffer = "";
    
    while (Serial.available()) {
        char c = Serial.read();
        
        if (c == '\n' || c == '\r') {
            if (cmdBuffer.length() > 0) {
                cmdBuffer.trim();
                cmdBuffer.toUpperCase();
                processBTCmd(cmdBuffer);
                cmdBuffer = "";
            }
        } else if (c >= 32 && c <= 126 && cmdBuffer.length() < 32) {
            cmdBuffer += c;
        }
    }
}

void processBTCmd(const String& cmd) {
    if (cmd == "STATUS") {
        sendBT("=== STATUS ===");
        sendBT("Alert: " + String(state.alertCount) + "/" + String(MAX_ALERT_LEVEL));
        sendBT("Failed: " + String(state.mismatchCount) + "/" + String(MAX_FAILED_ATTEMPTS));
        sendBT(state.systemLocked || isLocked() ? "Status: LOCKED" : "Status: READY");
        sendBT("Distance: " + String(state.lastDistance) + "cm");
        if (isLocked()) {
            sendBT("Remaining: " + formatTime(getRemainingTime()));
        }
        
    } else if (cmd == "UNLOCK") {
        if (isLocked()) {
            sendBT("ERROR: System locked");
        } else {
            sendBT("EMERGENCY UNLOCK");
            unlockDoor();
        }
        
    } else if (cmd == "RESET") {
        sendBT("BLUETOOTH RESET");
        state.alertCount = 0;
        state.originalLockoutDuration = 0;
        state.lockoutStartMillis = 0;
        state.mismatchCount = 0;
        state.systemLocked = false;
        saveData();
        sendBT("Reset complete");
        showReady();
        
    } else {
        sendBT("Unknown command");
        sendBT("Available: STATUS, UNLOCK, RESET");
    }
}

void sendBT(const String& msg) {
    Serial.println(msg);
}

// ===== DISPLAY =====
void showMsg(const String& line1, const String& line2) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print(line1.substring(0, 16));
    if (line2.length() > 0) {
        lcd.setCursor(0, 1);
        lcd.print(line2.substring(0, 16));
    }
}

void showReady() {
    showMsg("Welcome");
}

String formatTime(unsigned long ms) {
    unsigned long sec = ms / 1000;
    unsigned long min = sec / 60;
    unsigned long hr = min / 60;
    
    sec %= 60;
    min %= 60;
    
    String result = "";
    if (hr > 0) result += String(hr) + "h ";
    if (min > 0) result += String(min) + "m ";
    if (sec > 0 || (hr == 0 && min == 0)) result += String(sec) + "s";
    
    return result.length() > 0 ? result : "0s";
}




