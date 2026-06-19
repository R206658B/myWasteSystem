/*
 * Smart Waste Management System
 * ESP32 Firmware
 *
 * Hardware Components:
 * - ESP32 DevKit Microcontroller
 * - Servo Motor (SG90)              - Lid control
 * - Ultrasonic Sensor (HC-SR04)     - Object detection (entry)
 * - IR Sensors (3x)                 - Fill level detection per bin
 * - Moisture Sensor (Capacitive)    - Wet/Dry classification
 * - Inductive Proximity Sensor      - Metal detection
 * - 28BYJ-48 Stepper + ULN2003     - Segregation chute rotation
 * - LEDs (3x)                       - Per-bin full indicator (Dry/Wet/Metal)
 * - Buzzer (active)                 - Audible bin-full alert
 *
 * Pin Configuration (ESP32 GPIO):
 * - GPIO 32  - Servo Motor PWM
 * - GPIO 25  - Ultrasonic Trigger
 * - GPIO 26  - Ultrasonic Echo
 * - GPIO 14  - IR Sensor 1 (Dry Bin)
 * - GPIO 27  - IR Sensor 2 (Wet Bin)
 * - GPIO 13  - IR Sensor 3 (Metal Bin)
 * - GPIO 33  - Moisture Sensor (ADC)
 * - GPIO 35  - Metal/Proximity Sensor
 * - GPIO 19  - Stepper IN1
 * - GPIO 22  - Stepper IN2
 * - GPIO 21  - Stepper IN3
 * - GPIO 23  - Stepper IN4
 * - GPIO 2   - Built-in LED (system status indicator)
 * - GPIO 4   - Bin LED: Dry  (ON when any waste detected in dry bin)
 * - GPIO 5   - Bin LED: Wet  (ON when any waste detected in wet bin)
 * - GPIO 15  - Bin LED: Metal (ON when any waste detected in metal bin)
 * - GPIO 17  - Buzzer (sounds when any bin contains waste; off when all empty)
 *
 * Author: Smart Waste Management System; Charles Mupemhi
 */

#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <ESP32Servo.h>
#include <Stepper.h>

// ==================== CONFIGURATION ====================

const char* WIFI_SSID     = "uofzStudents";
const char* WIFI_PASSWORD = "wkpProg219!";

// Update the dashboard server IP
const char* API_ENDPOINT  = "http://192.168.208.223:3000";
const char* API_KEY       = "waste_system_key_2024";

const char* DEVICE_ID       = "WASTE_BIN_001";
const char* DEVICE_LOCATION = "Building A - Floor 1";

// ==================== PIN DEFINITIONS ====================

#define LED_PIN             2     // Built-in LED (ESP32)

// Servo Motor
#define SERVO_PIN           32

// Ultrasonic Sensor (HC-SR04)
#define ULTRASONIC_TRIG     25
#define ULTRASONIC_ECHO     26

// IR Sensors — Fill Level Detection (active-LOW, pull-up enabled)
#define IR_SENSOR_DRY       14
#define IR_SENSOR_WET       27
#define IR_SENSOR_METAL     13

// Waste Classification Sensors
#define MOISTURE_SENSOR     33
#define METAL_SENSOR        35

// Stepper Motor (28BYJ-48 via ULN2003)
#define STEPPER_IN1         19
#define STEPPER_IN2         22
#define STEPPER_IN3         21
#define STEPPER_IN4         23

// Bin-full indicator LEDs (one per bin, active-HIGH)
#define LED_BIN_DRY         4
#define LED_BIN_WET         5
#define LED_BIN_METAL       15

// Audible bin-full alert (active buzzer, active-HIGH)
#define BUZZER_PIN          18

// ==================== CONSTANTS ====================

// Servo Positions (degrees)
#define LID_CLOSED          0
#define LID_OPEN            105

// Chute Rotation Positions (degrees from home)
#define POSITION_DRY        0
#define POSITION_WET        120
#define POSITION_METAL      240

// Ultrasonic Thresholds
#define DETECTION_DISTANCE  6      // cm — object triggers classification
#define TIMEOUT_US          25000   // microseconds pulse timeout (~4m max range)

// FIX: was 5.0 cm — HC-SR04 minimum is ~2 cm, max reliable ~400 cm
#define ULTRASONIC_MIN_DIST 0    // cm
#define ULTRASONIC_MAX_DIST 5  // cm

// Fill Level Thresholds (%)
#define LEVEL_LOW           30
#define LEVEL_MEDIUM        60
#define LEVEL_HIGH          85
#define LEVEL_FULL          95

// Sensor Sampling
#define ULTRASONIC_SAMPLES  5
#define IR_SAMPLES          10
#define CLASSIFY_SAMPLES    8       // Readings averaged for classification

// Classification Thresholds (0–4095 on ESP32 12-bit ADC)
// Calibrate these values for your specific sensors
#define MOISTURE_THRESHOLD  512   // ~50% of 4095; wet if ABOVE this
#define METAL_THRESHOLD     500     // Metal proximity detected if ABOVE this

// Sensor Health
#define MAX_SENSOR_ERRORS   5

// Timing (ms)
#define LID_OPEN_DURATION       3000
#define SENSOR_READ_DELAY       100
#define CLOUD_UPDATE_INTERVAL   30000
#define DEBOUNCE_DELAY          50
#define CLASSIFY_SETTLE_MS      500   // Wait for sensors to stabilise before reading
#define WIFI_RETRY_INTERVAL     10000 // Try WiFi reconnect every 10 s if disconnected
// Command polling interval (HTTP polling)
#define COMMAND_POLL_INTERVAL   5000  // ms

// Stepper
#define STEPS_PER_REVOLUTION    2048  // 28BYJ-48 half-step
#define STEPPER_RPM             10    // Speed in RPM passed to myStepper.setSpeed()

// ==================== GLOBAL VARIABLES ====================

Servo lidServo;

// Fill Levels (0–100 %)
int dryBinLevel   = 0;
int wetBinLevel   = 0;
int metalBinLevel = 0;

// Waste Counters
unsigned long dryWasteCount   = 0;
unsigned long wetWasteCount   = 0;
unsigned long metalWasteCount = 0;
unsigned long totalWasteCount = 0;

// Sensor Error Counters
unsigned int ultrasonicErrors = 0;
unsigned int irDryErrors      = 0;
unsigned int irWetErrors      = 0;
unsigned int irMetalErrors    = 0;
unsigned int moistureErrors   = 0;
unsigned int metalSensorErrors = 0;

// System State Machine
typedef enum {
    STATE_IDLE,
    STATE_DETECTING,
    STATE_CLASSIFYING,
    STATE_SEGREGATING,   // stepper rotates to target bin position
    STATE_DISPOSING,     // lid opens, waste falls for LID_OPEN_DURATION, lid closes
    STATE_HOMING,        // stepper returns to POSITION_DRY (0°), cloud updated
    STATE_ERROR
} SystemState;

SystemState currentState = STATE_IDLE;

// Human-readable state names for logging / dashboard
const char* STATE_NAMES[] = {
    "IDLE", "DETECTING", "CLASSIFYING", "SEGREGATING", "DISPOSING", "HOMING", "ERROR"
};

// Waste type names
const char* WASTE_NAMES[] = { "DRY", "WET", "METAL" };

// Stepper tracking
int  currentDegreePosition = POSITION_DRY;  // Logical position in degrees
long currentStepPosition   = 0;             // Absolute step count

// Stepper library object — pin order matches stepper_oneRevolution.ino
Stepper myStepper(STEPS_PER_REVOLUTION, STEPPER_IN1, STEPPER_IN2, STEPPER_IN3, STEPPER_IN4);

// Timing
unsigned long lastCloudUpdate     = 0;
unsigned long lastWiFiRetry       = 0;
unsigned long lidOpenTime         = 0;
bool          isLidOpen           = false;
unsigned long lastCommandPoll     = 0;

// Error info
int  errorCode = 0;
char errorMessage[128] = "";

// Last classified waste type (for dashboard payload)
int lastWasteType = -1;

// Bin alert state — true whenever the IR sensor detects ANY waste level > 0.
// LED and buzzer turn ON immediately when waste is detected (partial or full)
// and turn OFF only when the bin is emptied back to 0.
bool dryBinActive   = false;
bool wetBinActive   = false;
bool metalBinActive = false;

// ==================== FUNCTION PROTOTYPES ====================

void  initializeHardware(void);
void  binAlertSelfTest(void);
void  connectWiFi(void);
void  ensureWiFiConnected(void);
void  readSensors(void);
float measureDistance(void);
int   readFillLevel(int sensorPin, unsigned int* errorCounter);
int   classifyWaste(void);
void  rotateToPosition(int targetDegrees);
void  openLid(void);
void  closeLid(void);
void  updateCloud(void);
void  sendAlert(String alertType, String message);
void  handleError(int code, const char* message);
void  validateSensors(void);
void  updateBinAlerts(void);   // drives bin LEDs + buzzer; replaces checkBinAlerts
void  ledIndicator(int pattern);
void  stepperMoveTo(long targetSteps);
void  stepperDisable(void);
long  degreesToSteps(int degrees);
// Remote command polling
String fetchCommand();

// ==================== SETUP ====================

void setup() {
    Serial.begin(115200);
    delay(200);

    Serial.println("\n========================================");
    Serial.println("  Smart Waste Management System");
    Serial.println("========================================\n");

    initializeHardware();
    binAlertSelfTest();
    connectWiFi();
    validateSensors();
    readSensors();
    updateCloud();

    Serial.println("\n[SYSTEM] Ready — waiting for waste...\n");
}

void initializeHardware() {
    Serial.println("[INIT] Initialising hardware...");

    // LED
    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, HIGH); // OFF (active-low on most ESP32 boards)

    // Ultrasonic
    pinMode(ULTRASONIC_TRIG, OUTPUT);
    pinMode(ULTRASONIC_ECHO, INPUT);
    digitalWrite(ULTRASONIC_TRIG, LOW);

    // IR Sensors — use internal pull-up; most IR modules output LOW when blocked
    pinMode(IR_SENSOR_DRY,   INPUT_PULLUP);
    pinMode(IR_SENSOR_WET,   INPUT_PULLUP);
    pinMode(IR_SENSOR_METAL, INPUT_PULLUP);

    // Analogue sensors (ESP32 ADC pins — no pinMode needed for analogRead,
    // but set as INPUT explicitly for clarity)
    pinMode(MOISTURE_SENSOR, INPUT);
    pinMode(METAL_SENSOR,    INPUT);

    // Stepper
    pinMode(STEPPER_IN1, OUTPUT);
    pinMode(STEPPER_IN2, OUTPUT);
    pinMode(STEPPER_IN3, OUTPUT);
    pinMode(STEPPER_IN4, OUTPUT);
    myStepper.setSpeed(STEPPER_RPM);
    stepperDisable();

    // Bin-full indicator LEDs — start OFF (active-HIGH)
    pinMode(LED_BIN_DRY,   OUTPUT); digitalWrite(LED_BIN_DRY,   LOW);
    pinMode(LED_BIN_WET,   OUTPUT); digitalWrite(LED_BIN_WET,   LOW);
    pinMode(LED_BIN_METAL, OUTPUT); digitalWrite(LED_BIN_METAL, LOW);

    // Buzzer — start OFF (active-HIGH)
    pinMode(BUZZER_PIN, OUTPUT); digitalWrite(BUZZER_PIN, LOW);

    // Servo
    lidServo.attach(SERVO_PIN);
    lidServo.write(LID_CLOSED);
    delay(500);

    Serial.println("[INIT] Hardware initialisation complete");
}

// ==================== WIFI ====================

void connectWiFi() {
    Serial.printf("[WiFi] Connecting to %s", WIFI_SSID);
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 40) {
        delay(500);
        Serial.print(".");
        attempts++;
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf("[WiFi] Connected! IP: %s  RSSI: %d dBm\n",
                      WiFi.localIP().toString().c_str(), WiFi.RSSI());
    } else {
        Serial.println("[WiFi] Connection failed — continuing offline");
        handleError(1, "WiFi connection failed");
    }
}

// Call in loop() to auto-reconnect if WiFi drops
void ensureWiFiConnected() {
    if (WiFi.status() == WL_CONNECTED) return;

    unsigned long now = millis();
    if (now - lastWiFiRetry < WIFI_RETRY_INTERVAL) return;
    lastWiFiRetry = now;

    Serial.println("[WiFi] Reconnecting...");
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

// ==================== MAIN LOOP ====================

void loop() {
    unsigned long currentTime = millis();

    ensureWiFiConnected();

    // Poll the server for remote commands at regular intervals
    if (millis() - lastCommandPoll >= COMMAND_POLL_INTERVAL) {
        lastCommandPoll = millis();
        String cmd = fetchCommand();
        if (cmd.length() > 0) {
            Serial.printf("[CMD] Received command: %s\n", cmd.c_str());
            if (cmd == "open_lid") {
                openLid();
                delay(LID_OPEN_DURATION);
                closeLid();
            } else if (cmd == "read_sensors") {
                readSensors();
                updateCloud();
            } else if (cmd == "force_home") {
                rotateToPosition(POSITION_DRY);
            } else if (cmd == "reset_counts") {
                dryWasteCount = wetWasteCount = metalWasteCount = totalWasteCount = 0;
                Serial.println("[CMD] Counters reset");
            } else {
                Serial.println("[CMD] Unknown command");
            }
        }
    }

    switch (currentState) {

        // -----------------------------------------------------------------
        case STATE_IDLE: {
            ledIndicator(0); // Steady ON = ready
            float dist = measureDistance();
            if (dist > 0 && dist < DETECTION_DISTANCE) {
                Serial.printf("[DETECT] Object at %.1f cm\n", dist);
                currentState = STATE_DETECTING;
            }
            break;
        }

        // -----------------------------------------------------------------
        case STATE_DETECTING: {
            // Confirm presence with a second reading to avoid false triggers
            delay(SENSOR_READ_DELAY);
            float dist = measureDistance();
            if (dist > 0 && dist < DETECTION_DISTANCE) {
                currentState = STATE_CLASSIFYING;
            } else {
                currentState = STATE_IDLE;
            }
            break;
        }

        // -----------------------------------------------------------------
        // CLASSIFY: sense the waste type, update counters, set target position.
        // The lid stays CLOSED here — it must not open until the chute is aligned.
        // -----------------------------------------------------------------
        case STATE_CLASSIFYING: {
            ledIndicator(1); // Fast blink = processing

            int wasteType = classifyWaste();
            lastWasteType = wasteType;   // always set before any counting

            switch (wasteType) {
                case 1:
                    currentDegreePosition = POSITION_WET;
                    wetWasteCount++;
                    break;
                case 2:
                    currentDegreePosition = POSITION_METAL;
                    metalWasteCount++;
                    break;
                default:
                    wasteType = 0;       // normalise any unexpected value to DRY
                    lastWasteType = 0;
                    currentDegreePosition = POSITION_DRY;
                    dryWasteCount++;
                    break;
            }
            totalWasteCount++;
            Serial.printf("[CLASSIFY] -> %s waste (total: %lu)\n",
                          WASTE_NAMES[lastWasteType], totalWasteCount);

            currentState = STATE_SEGREGATING;
            break;
        }

        // -----------------------------------------------------------------
        // SEGREGATE: rotate stepper to the correct bin position FIRST.
        // Lid stays closed throughout this state.
        // -----------------------------------------------------------------
        case STATE_SEGREGATING: {
            rotateToPosition(currentDegreePosition);  // blocking until aligned
            // Record when the chute finished aligning, then open the lid
            openLid();
            lidOpenTime  = millis();   // re-read millis() after blocking move
            currentState = STATE_DISPOSING;
            break;
        }

        // -----------------------------------------------------------------
        // DISPOSE: lid is already open; keep it open for LID_OPEN_DURATION,
        // then close it. Transition to HOMING once the lid is sealed.
        // -----------------------------------------------------------------
        case STATE_DISPOSING: {
            if (millis() - lidOpenTime >= LID_OPEN_DURATION) {
                closeLid();
                Serial.println("[DISPOSE] Lid closed — waste dropped");
                currentState = STATE_HOMING;
            }
            break;
        }

        // -----------------------------------------------------------------
        // HOME: rotate stepper back to POSITION_DRY (0°), read sensors,
        // then push an accurate cloud update reflecting the completed disposal.
        // -----------------------------------------------------------------
        case STATE_HOMING: {
            rotateToPosition(POSITION_DRY);   // always return to home position
            currentDegreePosition = POSITION_DRY;

            // Read fill levels AFTER waste has fully settled in the bin
            readSensors();          // also calls updateBinAlerts() internally
            updateCloud();
            lastCloudUpdate = millis();

            Serial.println("[DISPOSE] Sequence complete — system ready\n");
            currentState = STATE_IDLE;
            break;
        }

        // -----------------------------------------------------------------
        case STATE_ERROR: {
            ledIndicator(2); // Slow blink = error
            Serial.printf("[ERROR] Code %d: %s\n", errorCode, errorMessage);
            delay(5000);
            errorCode = 0;
            memset(errorMessage, 0, sizeof(errorMessage));
            currentState = STATE_IDLE;
            break;
        }
    }

    // Periodic background cloud update (only fires while IDLE to avoid
    // interfering with an active disposal cycle)
    if (currentState == STATE_IDLE &&
        (millis() - lastCloudUpdate >= CLOUD_UPDATE_INTERVAL)) {
        readSensors();          // also calls updateBinAlerts() internally
        updateCloud();
        lastCloudUpdate = millis();
    }

    yield();
    delay(10);
}

// ==================== SENSOR FUNCTIONS ====================

float measureDistance() {
    float   sum          = 0.0f;
    int     validReadings = 0;

    for (int i = 0; i < ULTRASONIC_SAMPLES; i++) {
        digitalWrite(ULTRASONIC_TRIG, LOW);
        delayMicroseconds(2);
        digitalWrite(ULTRASONIC_TRIG, HIGH);
        delayMicroseconds(10);
        digitalWrite(ULTRASONIC_TRIG, LOW);

        long duration = pulseIn(ULTRASONIC_ECHO, HIGH, TIMEOUT_US);

        if (duration > 0) {
            float dist = (duration * 0.0343f) / 2.0f;
            // validate against corrected range (2–400 cm)
            if (dist >= ULTRASONIC_MIN_DIST && dist <= ULTRASONIC_MAX_DIST) {
                sum += dist;
                validReadings++;
            }
        }
        delay(10);
    }

    if (validReadings == 0) {
        ultrasonicErrors++;
        if (ultrasonicErrors >= MAX_SENSOR_ERRORS) {
            Serial.println("[SENSOR] Ultrasonic sensor FAULTY");
            sendAlert("sensor_fault", "Ultrasonic sensor failure");
        }
        return -1.0f;
    }

    ultrasonicErrors = 0;
    return sum / validReadings;
}

void readSensors() {
    Serial.println("[SENSORS] Reading fill levels...");

    dryBinLevel   = readFillLevel(IR_SENSOR_DRY,   &irDryErrors);
    wetBinLevel   = readFillLevel(IR_SENSOR_WET,   &irWetErrors);
    metalBinLevel = readFillLevel(IR_SENSOR_METAL, &irMetalErrors);

    Serial.printf("  Dry:   %3d%%  Wet:   %3d%%  Metal: %3d%%\n",
                  dryBinLevel, wetBinLevel, metalBinLevel);

    if (irDryErrors   >= MAX_SENSOR_ERRORS ||
        irWetErrors   >= MAX_SENSOR_ERRORS ||
        irMetalErrors >= MAX_SENSOR_ERRORS) {
        sendAlert("sensor_fault", "IR fill-level sensor failure detected");
    }

    // Always update bin LEDs and buzzer immediately after reading fill levels
    updateBinAlerts();
}

int readFillLevel(int sensorPin, unsigned int* errorCounter) {
    int totalHigh    = 0;
    int validSamples = 0;

    for (int i = 0; i < IR_SAMPLES; i++) {
        int reading = digitalRead(sensorPin);
        // Both HIGH and LOW are valid digital states
        totalHigh += (reading == HIGH) ? 1 : 0;
        validSamples++;
        delay(DEBOUNCE_DELAY);
    }

    if (validSamples == 0) {
        (*errorCounter)++;
        return 0;
    }

    *errorCounter = 0;

    // IR modules typically output LOW when object detected (bin full).
    // Invert ratio: more LOW readings = higher fill level.
    float blockedRatio = 1.0f - ((float)totalHigh / validSamples);

    if      (blockedRatio >= 0.80f) return LEVEL_FULL;
    else if (blockedRatio >= 0.60f) return LEVEL_HIGH;
    else if (blockedRatio >= 0.40f) return LEVEL_MEDIUM;
    else if (blockedRatio >= 0.20f) return LEVEL_LOW;
    else                            return 0;
}

/*
 * classifyWaste()
 *
 * Priority: Metal > Wet > Dry
 *
 * Uses multi-sample averaging on both analogue sensors to reduce noise.
 * Returns: 0 = Dry, 1 = Wet, 2 = Metal
 */
int classifyWaste() {
    Serial.println("[CLASSIFY] Analysing waste...");

    // Let item settle on the sensor platform
    delay(CLASSIFY_SETTLE_MS);

    // --- Metal detection (Inductive proximity sensor, analogue) ---
    long metalSum = 0;
    for (int i = 0; i < CLASSIFY_SAMPLES; i++) {
        metalSum += analogRead(METAL_SENSOR);
        delay(20);
    }
    int metalReading = (int)(metalSum / CLASSIFY_SAMPLES);
    Serial.printf("[CLASSIFY] Metal avg: %d (threshold: %d)\n",
                  metalReading, METAL_THRESHOLD);

    if (metalReading < 0) {
        metalSensorErrors++;
        if (metalSensorErrors >= MAX_SENSOR_ERRORS)
            sendAlert("sensor_fault", "Metal sensor failure");
    } else {
        metalSensorErrors = 0;
    }

    if (metalReading > METAL_THRESHOLD) {
        Serial.println("[CLASSIFY] METAL detected");
        return 2;
    }

    // --- Moisture detection (Capacitive moisture sensor, analogue) ---
    long moistureSum = 0;
    for (int i = 0; i < CLASSIFY_SAMPLES; i++) {
        moistureSum += analogRead(MOISTURE_SENSOR);
        delay(20);
    }
    int moistureReading = (int)(moistureSum / CLASSIFY_SAMPLES);
    Serial.printf("[CLASSIFY] Moisture avg: %d (threshold: %d)\n",
                  moistureReading, MOISTURE_THRESHOLD);

    if (moistureReading < 0) {
        moistureErrors++;
        if (moistureErrors >= MAX_SENSOR_ERRORS)
            sendAlert("sensor_fault", "Moisture sensor failure");
    } else {
        moistureErrors = 0;
    }

    if (moistureReading > MOISTURE_THRESHOLD) {
        Serial.println("[CLASSIFY] WET detected");
        return 1;
    }

    Serial.println("[CLASSIFY] DRY (default)");
    return 0;
}

// ==================== ACTUATOR FUNCTIONS ====================

void openLid() {
    if (isLidOpen) return;
    Serial.println("[LID] Opening...");
    for (int pos = LID_CLOSED; pos <= LID_OPEN; pos += 5) {
        lidServo.write(pos);
        delay(20);
    }
    isLidOpen = true;
    Serial.println("[LID] Open");
}

void closeLid() {
    if (!isLidOpen) return;
    Serial.println("[LID] Closing...");
    for (int pos = LID_OPEN; pos >= LID_CLOSED; pos -= 5) {
        lidServo.write(pos);
        delay(20);
    }
    isLidOpen = false;
    Serial.println("[LID] Closed");
}

/*
 * rotateToPosition()
 *
 * Converts target degrees → absolute step count and calls stepperMoveTo().
 * Shortest-path logic ensures the motor never spins more than 180° to reach target.
 */
void rotateToPosition(int targetDegrees) {
    Serial.printf("[STEPPER] Rotating to %d° (from %d°)\n",
                  targetDegrees, currentDegreePosition);

    long targetSteps = degreesToSteps(targetDegrees);

    // Shortest path: normalise difference to ±half revolution
    long diff         = targetSteps - currentStepPosition;
    long halfRev      = STEPS_PER_REVOLUTION / 2;
    if      (diff >  halfRev) diff -= STEPS_PER_REVOLUTION;
    else if (diff < -halfRev) diff += STEPS_PER_REVOLUTION;

    long destination = currentStepPosition + diff;
    Serial.printf("[STEPPER] %ld steps needed\n", diff);

    stepperMoveTo(destination);
    currentDegreePosition = targetDegrees;
    Serial.println("[STEPPER] Rotation complete");
}

// ==================== STEPPER MOTOR ====================

/*
 * stepperMoveTo()
 *
 * Moves to an absolute step position using the Arduino Stepper library.
 * Positive steps = clockwise; negative = counterclockwise.
 * Calls stepperDisable() after motion to save power and reduce heat.
 */
void stepperMoveTo(long targetSteps) {
    long stepsNeeded = targetSteps - currentStepPosition;

    if (stepsNeeded == 0) return;

    Serial.printf("[STEPPER] Moving %ld steps (%s)\n",
                  stepsNeeded,
                  stepsNeeded > 0 ? "clockwise" : "counterclockwise");

    myStepper.step(stepsNeeded);   // Stepper library handles direction via sign

    currentStepPosition = targetSteps;
    stepperDisable();              // Cut coil power between moves
}

void stepperDisable() {
    digitalWrite(STEPPER_IN1, LOW);
    digitalWrite(STEPPER_IN2, LOW);
    digitalWrite(STEPPER_IN3, LOW);
    digitalWrite(STEPPER_IN4, LOW);
}

long degreesToSteps(int degrees) {
    return (long)degrees * STEPS_PER_REVOLUTION / 360;
}

// ==================== CLOUD COMMUNICATION ====================

/*
 * updateCloud()
 *
 * Sends a comprehensive JSON payload to the dashboard API.
 * All fields are captured from a single consistent snapshot so the
 * dashboard always receives a coherent picture of the system state.
 *
 * Rules for accuracy:
 *  - millis() is read ONCE; timestamp and uptimeS share the same value.
 *  - currentState is captured before the HTTP call so a state transition
 *    mid-send cannot corrupt the reported state.
 *  - No live sensor reads happen inside this function — callers must call
 *    readSensors() beforehand so fill-level values are already current.
 *  - The JSON document is sized at 2048 bytes — well above the serialised
 *    payload of ~600 bytes — leaving headroom for future fields.
 */
void updateCloud() {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[CLOUD] Offline — skipping update");
        return;
    }

    // Snapshot everything BEFORE building JSON so all fields are consistent
    unsigned long snapshotMs    = millis();
    SystemState   snapshotState = currentState;

    StaticJsonDocument<2048> doc;

    doc["deviceId"]        = DEVICE_ID;
    doc["location"]        = DEVICE_LOCATION;
    doc["timestamp"]       = snapshotMs;
    doc["uptimeS"]         = snapshotMs / 1000UL;
    doc["wifiRSSI"]        = WiFi.RSSI();
    doc["state"]           = STATE_NAMES[snapshotState];
    doc["lidOpen"]         = isLidOpen;
    doc["errorCode"]       = errorCode;
    doc["lastWaste"]       = (lastWasteType >= 0) ? WASTE_NAMES[lastWasteType] : "NONE";
    doc["stepperPosition"] = currentDegreePosition;

    // Fill levels (populated by readSensors() before this call)
    JsonObject fillLevels = doc.createNestedObject("fillLevels");
    fillLevels["dry"]   = dryBinLevel;
    fillLevels["wet"]   = wetBinLevel;
    fillLevels["metal"] = metalBinLevel;

    // Sensor health — OK or FAULTY
    JsonObject health = doc.createNestedObject("sensorHealth");
    health["ultrasonic"] = (ultrasonicErrors    < MAX_SENSOR_ERRORS) ? "OK" : "FAULTY";
    health["irDry"]      = (irDryErrors         < MAX_SENSOR_ERRORS) ? "OK" : "FAULTY";
    health["irWet"]      = (irWetErrors         < MAX_SENSOR_ERRORS) ? "OK" : "FAULTY";
    health["irMetal"]    = (irMetalErrors       < MAX_SENSOR_ERRORS) ? "OK" : "FAULTY";
    health["moisture"]   = (moistureErrors      < MAX_SENSOR_ERRORS) ? "OK" : "FAULTY";
    health["metal"]      = (metalSensorErrors   < MAX_SENSOR_ERRORS) ? "OK" : "FAULTY";

    // Waste counts
    JsonObject counts = doc.createNestedObject("wasteCounts");
    counts["dry"]   = dryWasteCount;
    counts["wet"]   = wetWasteCount;
    counts["metal"] = metalWasteCount;
    counts["total"] = totalWasteCount;

    // Bin alert status — true when a bin contains any waste (partial or full).
    // Mirrors the physical LED states exactly.
    JsonObject alerts = doc.createNestedObject("binAlerts");
    alerts["dry"]    = dryBinActive;
    alerts["wet"]    = wetBinActive;
    alerts["metal"]  = metalBinActive;
    alerts["buzzer"] = (dryBinActive || wetBinActive || metalBinActive);

    String payload;
    serializeJson(doc, payload);

    Serial.println("[CLOUD] Sending update...");
    Serial.println(payload);

    bool success = false;

    for (int attempt = 1; attempt <= 3 && !success; attempt++) {
        Serial.printf("[CLOUD] Attempt %d/3\n", attempt);

        HTTPClient http;
        http.begin(String(API_ENDPOINT) + "/api/waste-data");
        http.addHeader("Content-Type", "application/json");
        http.addHeader("X-API-Key", API_KEY);
        http.setTimeout(10000);

        int code = http.POST(payload);

        if (code > 0) {
            Serial.printf("[CLOUD] HTTP %d\n", code);
            if (code >= 200 && code < 300) {
                success = true;
                Serial.println("[CLOUD] Update sent successfully");
            } else {
                Serial.printf("[CLOUD] Server error %d\n", code);
            }
        } else {
            Serial.printf("[CLOUD] Connection error: %s\n",
                          http.errorToString(code).c_str());
        }
        http.end();

        if (!success && attempt < 3) delay(2000);
    }

    if (!success) {
        Serial.println("[CLOUD] All retries failed");
        handleError(2, "Cloud update failed after 3 attempts");
    }
}

/*
 * sendAlert()
 *
 * Lightweight alert endpoint — used for bin-full and sensor-fault events.
 */
void sendAlert(String alertType, String message) {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.printf("[ALERT] Offline — missed alert: %s\n", message.c_str());
        return;
    }

    StaticJsonDocument<256> doc;
    doc["deviceId"]  = DEVICE_ID;
    doc["alertType"] = alertType;
    doc["message"]   = message;
    doc["timestamp"] = millis();

    String payload;
    serializeJson(doc, payload);

    HTTPClient http;
    http.begin(String(API_ENDPOINT) + "/api/alert");
    http.addHeader("Content-Type", "application/json");
    http.addHeader("X-API-Key", API_KEY);
    http.setTimeout(5000);

    int code = http.POST(payload);
    Serial.printf("[ALERT] %s → HTTP %d\n", alertType.c_str(), code);
    http.end();
}

/*
 * fetchCommand()
 *
 * Polls the dashboard endpoint for a pending command for this device.
 * The server will return JSON: { "cmd": "open_lid" }
 * The endpoint clears the command after it is returned.
 */
String fetchCommand() {
    if (WiFi.status() != WL_CONNECTED) return "";

    HTTPClient http;
    String url = String(API_ENDPOINT) + "/api/device/" + DEVICE_ID + "/command";
    http.begin(url);
    http.addHeader("Content-Type", "application/json");
    http.addHeader("X-API-Key", API_KEY);
    http.setTimeout(5000);

    int code = http.GET();
    String result = "";

    if (code == 200) {
        String payload = http.getString();
        StaticJsonDocument<128> doc;
        DeserializationError err = deserializeJson(doc, payload);
        if (!err) {
            const char* c = doc["cmd"] | "";
            if (c && strlen(c) > 0) result = String(c);
        } else {
            Serial.printf("[CMD] JSON parse error: %s\n", err.c_str());
        }
    } else if (code > 0) {
        Serial.printf("[CMD] HTTP %d when fetching command\n", code);
    } else {
        Serial.printf("[CMD] Connection error: %s\n", http.errorToString(code).c_str());
    }

    http.end();
    return result;
}

// ==================== ERROR HANDLING ====================

void handleError(int code, const char* message) {
    errorCode = code;
    strncpy(errorMessage, message, sizeof(errorMessage) - 1);
    errorMessage[sizeof(errorMessage) - 1] = '\0';
    Serial.printf("[ERROR] Code %d: %s\n", code, message);
    currentState = STATE_ERROR;
    sendAlert("system_error", String(message));
}

// ==================== UTILITY FUNCTIONS ====================

// function prototype above; now defined here
void validateSensors() {
    Serial.println("[VALID] Testing all sensors at startup...");

    // Ultrasonic
    float dist = measureDistance();
    if (dist > 0) {
        Serial.printf("[VALID] Ultrasonic: OK (%.1f cm)\n", dist);
    } else {
        Serial.println("[VALID] Ultrasonic: FAILED");
        sendAlert("sensor_validation", "Ultrasonic sensor failed startup test");
    }

    // IR fill-level sensors
    int dry   = readFillLevel(IR_SENSOR_DRY,   &irDryErrors);
    int wet   = readFillLevel(IR_SENSOR_WET,   &irWetErrors);
    int metal = readFillLevel(IR_SENSOR_METAL, &irMetalErrors);
    Serial.printf("[VALID] IR Levels — Dry:%d%% Wet:%d%% Metal:%d%%\n",
                  dry, wet, metal);

    // Analogue sensors
    int moisture = analogRead(MOISTURE_SENSOR);
    int metalVal = analogRead(METAL_SENSOR);
    Serial.printf("[VALID] Moisture ADC: %d  Metal ADC: %d\n",
                  moisture, metalVal);

    // Servo self-test
    Serial.println("[VALID] Servo self-test...");
    openLid();
    delay(500);
    closeLid();

    // Stepper self-test: rotate to WET position then return home
    Serial.println("[VALID] Stepper self-test (to WET pos and back)...");
    rotateToPosition(POSITION_METAL);
    delay(500);
    rotateToPosition(POSITION_DRY);
    currentDegreePosition = POSITION_DRY;
    currentStepPosition   = 0;

    Serial.println("[VALID] Sensor validation complete\n");
}

/*
 * binAlertSelfTest()
 *
 * Briefly lights each bin LED and sounds the buzzer at startup so the
 * operator can confirm all hardware is wired and working correctly.
 * Each LED comes on for 300 ms in sequence, then the buzzer beeps once.
 */
void binAlertSelfTest() {
    Serial.println("[VALID] Bin LED + buzzer self-test...");

    digitalWrite(LED_BIN_DRY,   HIGH); delay(500); digitalWrite(LED_BIN_DRY,   LOW);
    digitalWrite(LED_BIN_WET,   HIGH); delay(500); digitalWrite(LED_BIN_WET,   LOW);
    digitalWrite(LED_BIN_METAL, HIGH); delay(500); digitalWrite(LED_BIN_METAL, LOW);

    // Short beep
    digitalWrite(BUZZER_PIN, HIGH); delay(500); digitalWrite(BUZZER_PIN, LOW);

    Serial.println("[VALID] Bin LED + buzzer self-test complete");
}

/*
 * updateBinAlerts()
 *
 * Called every time fill levels are freshly read (inside readSensors()).
 * Controls three bin indicator LEDs and one shared audible buzzer.
 *
 * TRIGGER  — LED and buzzer turn ON as soon as the IR sensor detects ANY waste
 *            in a bin (fill level > 0, i.e. partial or full).
 * CLEAR    — LED and buzzer turn OFF only when the bin is completely emptied
 *            (fill level == 0 after the bin has been physically cleared).
 *
 * Per-bin flags (dryBinActive / wetBinActive / metalBinActive) prevent
 * the cloud alert from firing repeatedly while a bin stays occupied.
 * The shared buzzer stays ON as long as at least one bin is occupied.
 */
void updateBinAlerts() {

    // --- Dry bin ---
    if (dryBinLevel > 0) {
        digitalWrite(LED_BIN_DRY, HIGH);        // LED ON — waste present
        if (!dryBinActive) {
            dryBinActive = true;
            Serial.println("[ALERT] Dry bin has waste — LED + buzzer ON");
            sendAlert("bin_active", "Dry waste bin is partially or fully loaded");
        }
    } else {
        digitalWrite(LED_BIN_DRY, LOW);         // LED OFF — bin empty
        if (dryBinActive) {
            dryBinActive = false;
            Serial.println("[ALERT] Dry bin emptied — LED OFF");
        }
    }

    // --- Wet bin ---
    if (wetBinLevel > 0) {
        digitalWrite(LED_BIN_WET, HIGH);        // LED ON — waste present
        if (!wetBinActive) {
            wetBinActive = true;
            Serial.println("[ALERT] Wet bin has waste — LED + buzzer ON");
            sendAlert("bin_active", "Wet waste bin is partially or fully loaded");
        }
    } else {
        digitalWrite(LED_BIN_WET, LOW);         // LED OFF — bin empty
        if (wetBinActive) {
            wetBinActive = false;
            Serial.println("[ALERT] Wet bin emptied — LED OFF");
        }
    }

    // --- Metal bin ---
    if (metalBinLevel > 0) {
        digitalWrite(LED_BIN_METAL, HIGH);      // LED ON — waste present
        if (!metalBinActive) {
            metalBinActive = true;
            Serial.println("[ALERT] Metal bin has waste — LED + buzzer ON");
            sendAlert("bin_active", "Metal waste bin is partially or fully loaded");
        }
    } else {
        digitalWrite(LED_BIN_METAL, LOW);       // LED OFF — bin empty
        if (metalBinActive) {
            metalBinActive = false;
            Serial.println("[ALERT] Metal bin emptied — LED OFF");
        }
    }

    // --- Shared buzzer ---
    // ON while any bin contains waste; OFF only when every bin is empty
    if (dryBinActive || wetBinActive || metalBinActive) {
        digitalWrite(BUZZER_PIN, HIGH);
    } else {
        digitalWrite(BUZZER_PIN, LOW);
        Serial.println("[ALERT] All bins empty — buzzer OFF");
    }
}

/*
 * ledIndicator()
 * pattern 0 = steady ON  (idle / ready)
 * pattern 1 = fast blink (processing)
 * pattern 2 = slow blink (error)
 */
void ledIndicator(int pattern) {
    // LED uses GPIO 2 — IR_SENSOR_WET moved to GPIO 27, no conflict
    switch (pattern) {
        case 0:
            digitalWrite(LED_PIN, LOW);  // ON (active-low)
            break;
        case 1:
            for (int i = 0; i < 3; i++) {
                digitalWrite(LED_PIN, LOW);  delay(100);
                digitalWrite(LED_PIN, HIGH); delay(100);
            }
            break;
        case 2:
            for (int i = 0; i < 2; i++) {
                digitalWrite(LED_PIN, LOW);  delay(500);
                digitalWrite(LED_PIN, HIGH); delay(500);
            }
            break;
        default:
            digitalWrite(LED_PIN, HIGH); // OFF
    }
}

/*
 * ==================== PIN WIRING REFERENCE ====================
 *
 * ESP32 DevKit — Verified Pin Assignments
 *
 * Component              GPIO   Notes
 * ─────────────────────────────────────────────────────────────
 * Built-in LED           2      Active-LOW on most boards (system status)
 * Servo SG90 Signal      32     PWM capable; no boot conflict
 * HC-SR04 TRIG           25     Digital out
 * HC-SR04 ECHO           26     Digital in
 * IR Sensor Dry          14     INPUT_PULLUP; LOW = blocked
 * IR Sensor Wet          27     INPUT_PULLUP
 * IR Sensor Metal        13     INPUT_PULLUP
 * Moisture Sensor        33     ADC1_CH5 analogue in
 * Metal Prox. Sensor     35     ADC1_CH7 input-only
 * Stepper IN1            19     ULN2003 driver
 * Stepper IN2            22     ULN2003 driver (interleaved — Stepper lib order)
 * Stepper IN3            21     ULN2003 driver
 * Stepper IN4            23     ULN2003 driver
 * LED Bin Dry            4      Active-HIGH; ON when any waste present in dry bin
 * LED Bin Wet            5      Active-HIGH; ON when any waste present in wet bin
 * LED Bin Metal          15     Active-HIGH; ON when any waste present in metal bin
 * Buzzer                 18     Active buzzer, active-HIGH; ON when any bin occupied; OFF when all bins empty
 *
 * Power:
 *   Servo + Stepper  -> 5V external supply (not from ESP32 3.3V)
 *   IR Sensors       -> 3.3V
 *   HC-SR04          -> 5V; ECHO via 1kΩ/2kΩ voltage divider to 3.3V
 *   Bin LEDs         -> 3.3V via 220Ω current-limiting resistor each
 *   Buzzer           -> 3.3V (most active buzzers work at 3.3–5V)
 *   All GNDs common
 *
 * ===========================================================
 */
