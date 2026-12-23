#include "thingProperties.h"
#include <ESP32Servo.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

// ===== Telegram =====
String botToken = SECRET_BOT_TOKEN;
String chatID = SECRET_CHAT_ID;

// ===== Servo =====
Servo myServo;
const int servoPin = 13;
int servoStartPos = 0;
int servoFeedPos = 90;

// ===== Pins =====
const int feedButtonPin = 4;
const int buzzerPin = 5;
const int trigPin = 26;
const int echoPin = 27;
const int redPin = 18;
const int greenPin = 19;
const int bluePin = 23;
const int waterSensorPin = 34;

// ===== Water sensor calibration =====
// Raw analogRead() values for an empty and a full bowl.
// To calibrate: open the Serial Monitor, note the "Water raw" value
// with the bowl empty and then full, and put those numbers here.
const int WATER_RAW_EMPTY = 0;
const int WATER_RAW_FULL  = 2000;

// ===== Timing =====
const float EMPTY_DISTANCE = 15.0;
const float FULL_DISTANCE  = 5.0;
const float MAX_VALID_DISTANCE = 25.0;

unsigned long startTime;
bool feedingInProgress = false;
unsigned long lastFeedTime = 0;
const unsigned long FEED_COOLDOWN = 3000;
unsigned long lastFoodCheck = 0;
const unsigned long FOOD_CHECK_INTERVAL = 2000;
unsigned long lastWaterCheck = 0;
const unsigned long WATER_CHECK_INTERVAL = 5000;
unsigned long lastBlinkTime = 0;
const unsigned long BLINK_INTERVAL = 500;
bool redBlinkState = false;
unsigned long lastFeedButtonPress = 0;
const unsigned long debounceDelay = 250;
bool waterAlertSent = false;

// =========================================================
void setup() {
  Serial.begin(115200);
  delay(1500);

  initProperties();
  ArduinoCloud.begin(ArduinoIoTPreferredConnection);
  setDebugMessageLevel(2);
  ArduinoCloud.printDebugInfo();

  myServo.attach(servoPin);
  myServo.write(servoStartPos);

  pinMode(feedButtonPin, INPUT_PULLUP);
  pinMode(buzzerPin, OUTPUT);
  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);
  pinMode(redPin, OUTPUT);
  pinMode(greenPin, OUTPUT);
  pinMode(bluePin, OUTPUT);
  pinMode(waterSensorPin, INPUT);

  foodLevel = getStableFoodLevel();
  // Safe default: 1 hour. The dashboard slider overrides this once the
  // cloud syncs, so the feeder never fires seconds after power-on.
  timerSeconds = 3600;
  startTime = millis();
  updateLED();

  Serial.println("Smart Pet Feeder Ready!");
}

// =========================================================
void loop() {
  ArduinoCloud.update();

  // Food level update
  if (millis() - lastFoodCheck >= FOOD_CHECK_INTERVAL) {
    lastFoodCheck = millis();
    foodLevel = getStableFoodLevel();
    updateLED();
  }

  // Water level update
  if (millis() - lastWaterCheck >= WATER_CHECK_INTERVAL) {
    lastWaterCheck = millis();
    int rawValue = analogRead(waterSensorPin);
    waterLevel = map(rawValue, WATER_RAW_EMPTY, WATER_RAW_FULL, 0, 100);
    waterLevel = constrain(waterLevel, 0, 100);
    Serial.println("Water raw: " + String(rawValue) + "  Water Level: " + String(waterLevel) + "%");

    if (waterLevel < 20 && !waterAlertSent) {
      sendTelegramMessage("Your pet water bowl is almost empty!");
      waterAlertSent = true;
    }
    if (waterLevel >= 20) {
      waterAlertSent = false; // reset alert when refilled
    }
  }

  handleRedBlinkIfNeeded();

  // Physical button
  if (digitalRead(feedButtonPin) == LOW) {
    if (millis() - lastFeedButtonPress > debounceDelay) {
      lastFeedButtonPress = millis();
      if (!feedingInProgress && millis() - lastFeedTime > FEED_COOLDOWN)
        manualFeed();
    }
  }

  // Countdown timer
  if (!feedingInProgress && millis() - lastFeedTime > FEED_COOLDOWN) {
    unsigned long elapsed = (millis() - startTime) / 1000;
    int remaining = timerSeconds - (int)elapsed;
    if (remaining <= 0) {
      triggerAutomaticFeeding();
    }
  }

  delay(25);
}

// =========================================================
// Cloud Callbacks
void onFeedNowChange() {
  if (feedNow == true) {
    if (!feedingInProgress && millis() - lastFeedTime > FEED_COOLDOWN) {
      manualFeed();
    }
    feedNow = false;
  }
}

void onResetTimerChange() {
  if (resetTimer == true) {
    startTime = millis();
    resetTimer = false;
  }
}

void onTimerSecondsChange() {
  if (timerSeconds >= 5 && timerSeconds <= 86400) {
    startTime = millis();
  }
}

// =========================================================
// Percent-encode text so spaces and symbols are valid inside a URL.
String urlEncode(const String &text) {
  const char *hex = "0123456789ABCDEF";
  String encoded = "";
  for (unsigned int i = 0; i < text.length(); i++) {
    char c = text.charAt(i);
    if (isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.' || c == '~') {
      encoded += c;
    } else {
      encoded += '%';
      encoded += hex[((unsigned char)c >> 4) & 0x0F];
      encoded += hex[(unsigned char)c & 0x0F];
    }
  }
  return encoded;
}

void sendTelegramMessage(String text) {
  if (WiFi.status() != WL_CONNECTED) return;

  WiFiClientSecure client;
  client.setInsecure();  // Skips certificate check; fine for a hobby project.

  HTTPClient http;
  String url = "https://api.telegram.org/bot" + botToken +
               "/sendMessage?chat_id=" + chatID +
               "&text=" + urlEncode(text);
  if (http.begin(client, url)) {
    int code = http.GET();
    if (code != 200) {
      Serial.println("Telegram send failed, HTTP code: " + String(code));
    }
    http.end();
  }
}

void beepBuzzer(int duration) {
  digitalWrite(buzzerPin, HIGH); delay(duration); digitalWrite(buzzerPin, LOW);
}

void setRGBColor(int r, int g, int b) {
  analogWrite(redPin, constrain(r, 0, 255));
  analogWrite(greenPin, constrain(g, 0, 255));
  analogWrite(bluePin, constrain(b, 0, 255));
}

float getDistance() {
  digitalWrite(trigPin, LOW); delayMicroseconds(2);
  digitalWrite(trigPin, HIGH); delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  long dur = pulseIn(echoPin, HIGH, 30000);
  if (dur == 0) return MAX_VALID_DISTANCE + 1;
  return dur * 0.034 / 2.0;
}

int getStableFoodLevel() {
  float total = 0; int valid = 0;
  for (int i = 0; i < 4; i++) {
    float d = getDistance();
    if (d >= FULL_DISTANCE && d <= MAX_VALID_DISTANCE) { total += d; valid++; }
    delay(40);
  }
  if (valid == 0) return foodLevel;
  float avg = total / valid;
  int level = map((int)(avg*10),(int)(FULL_DISTANCE*10),(int)(EMPTY_DISTANCE*10),100,0);
  return constrain(level, 0, 100);
}

void updateLED() {
  if (foodLevel >= 60) {
    redBlinkState = false;
    setRGBColor(0, 255, 0);       // Green
  } else if (foodLevel >= 30) {
    redBlinkState = false;
    setRGBColor(255, 200, 0);     // Yellow
  }
}

void handleRedBlinkIfNeeded() {
  if (foodLevel < 30) {
    if (millis() - lastBlinkTime >= BLINK_INTERVAL) {
      lastBlinkTime = millis();
      redBlinkState = !redBlinkState;
      setRGBColor(redBlinkState ? 255 : 0, 0, 0);  // Blinking Red
    }
  }
}

void triggerAutomaticFeeding() {
  feedingInProgress = true;
  Serial.println("AUTO FEED...");
  beepBuzzer(200);
  myServo.write(servoFeedPos); delay(1000);
  myServo.write(servoStartPos);
  feedingInProgress = false;
  lastFeedTime = millis();
  sendTelegramMessage("Automatic feeding completed!");
  startTime = millis();
}

void manualFeed() {
  feedingInProgress = true;
  Serial.println("MANUAL FEED...");
  beepBuzzer(150);
  myServo.write(servoFeedPos); delay(1000);
  myServo.write(servoStartPos);
  feedingInProgress = false;
  lastFeedTime = millis();
  sendTelegramMessage("Manual feeding done!");
  startTime = millis();
}