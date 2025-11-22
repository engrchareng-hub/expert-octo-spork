#include <DHT.h>
#include <Wire.h>
#include <RTClib.h>

// --- Pin Definitions ---
#define GROW_LIGHT_PIN    2
#define FAN_PIN           3
#define PUMP_PIN          6
#define SOLENOID_1_PIN    5
#define SOLENOID_2_PIN    4

#define DHT_PIN           8
#define DHT_TYPE          DHT11

// Capacitive Soil Moisture Sensor Pins
const int floor1Sensors[3] = {A0, A1, A2};
const int floor2Sensors[3] = {A9, A10, A11};

DHT dht(DHT_PIN, DHT_TYPE);
RTC_DS3231 rtc;

bool fanOn = false;
unsigned long previousMillis = 0;
const unsigned long interval = 2000;

bool isAutomationOn = true;  // Default automation ON at boot
String activeCrop = "";
int lightHours = 8;

// --- Default Sensor Calibration and Thresholds ---
int TEMP_ON_THRESHOLD = 34;
int TEMP_OFF_THRESHOLD = 28;
int DRY_VALUE = 579;
int WET_VALUE = 490;

void applyCustomCropSettings(String command) {
  // Format: CUSTOM|id|TEMP_OFF|TEMP_ON|LIGHT_HOURS
  Serial.print("Crop Selected: ");
  Serial.println(command);

  int sep1 = command.indexOf('|');
  int sep2 = command.indexOf('|', sep1 + 1);
  int sep3 = command.indexOf('|', sep2 + 1);
  int sep4 = command.indexOf('|', sep3 + 1);

  if (sep1 == -1 || sep2 == -1 || sep3 == -1 || sep4 == -1) {
    Serial.println("Invalid custom crop format");
    return;
  }

  activeCrop = command.substring(sep1 + 1, sep2);
  TEMP_OFF_THRESHOLD = command.substring(sep2 + 1, sep3).toInt();
  TEMP_ON_THRESHOLD = command.substring(sep3 + 1, sep4).toInt();
  lightHours = command.substring(sep4 + 1).toInt();

  Serial.println("Applied custom crop settings:");
  Serial.print("ID: "); Serial.println(activeCrop);
  Serial.print("TEMP_OFF_THRESHOLD: "); Serial.println(TEMP_OFF_THRESHOLD);
  Serial.print("TEMP_ON_THRESHOLD: "); Serial.println(TEMP_ON_THRESHOLD);
  Serial.print("Light Hours: "); Serial.println(lightHours);
  Serial.print("DRY_VALUE: "); Serial.println(DRY_VALUE);
  Serial.print("WET_VALUE: "); Serial.println(WET_VALUE);
}

void applySetCropCustom(String command) {
  // Format: SET_CROP_CUSTOM|TEMP_ON|TEMP_OFF|LIGHT_HOURS
  Serial.print("Received SET_CROP_CUSTOM command: ");
  Serial.println(command);

  int sep1 = command.indexOf('|');
  int sep2 = command.indexOf('|', sep1 + 1);
  int sep3 = command.indexOf('|', sep2 + 1);

  if (sep1 == -1 || sep2 == -1 || sep3 == -1) {
    Serial.println("Invalid SET_CROP_CUSTOM format");
    return;
  }

  TEMP_ON_THRESHOLD = command.substring(sep1 + 1, sep2).toInt();
  TEMP_OFF_THRESHOLD = command.substring(sep2 + 1, sep3).toInt();
  lightHours = command.substring(sep3 + 1).toInt();

  Serial.println("Updated crop settings:");
  Serial.print("TEMP_ON_THRESHOLD: "); Serial.println(TEMP_ON_THRESHOLD);
  Serial.print("TEMP_OFF_THRESHOLD: "); Serial.println(TEMP_OFF_THRESHOLD);
  Serial.print("Light Hours: "); Serial.println(lightHours);
}

void forceAllRelaysOff() {
  digitalWrite(GROW_LIGHT_PIN, HIGH);
  digitalWrite(FAN_PIN, HIGH);
  digitalWrite(PUMP_PIN, HIGH);
  digitalWrite(SOLENOID_1_PIN, HIGH);
  digitalWrite(SOLENOID_2_PIN, HIGH);
}

int readAverageMoisture(const int sensors[]) {
  int sum = 0;
  for (int i = 0; i < 3; i++) {
    sum += analogRead(sensors[i]);
  }
  return sum / 3;
}

void setup() {
  Serial.begin(9600);
  Serial1.begin(9600);

  dht.begin();

  if (!rtc.begin()) {
    Serial.println("Couldn't find RTC");
    while (1);
  }

  pinMode(GROW_LIGHT_PIN, OUTPUT);
  pinMode(FAN_PIN, OUTPUT);
  pinMode(PUMP_PIN, OUTPUT);
  pinMode(SOLENOID_1_PIN, OUTPUT);
  pinMode(SOLENOID_2_PIN, OUTPUT);

  forceAllRelaysOff();

  Serial.println("Arduino Mega Ready...");
}

void loop() {
  unsigned long currentMillis = millis();
  if (currentMillis - previousMillis >= interval) {
    previousMillis = currentMillis;

    if (Serial1.available()) {
      String command = Serial1.readStringUntil('\n');
      command.trim();

      if (command == "AUTOMATION_ON") {
        isAutomationOn = true;
        Serial.println("Automation Enabled");
      } 
      else if (command == "AUTOMATION_OFF") {
        isAutomationOn = false;
        Serial.println("Automation Disabled");
        forceAllRelaysOff();
      } 
      else if (command.startsWith("CUSTOM|")) {
        applyCustomCropSettings(command);
      }
      else if (command.startsWith("SET_CROP_CUSTOM|")) {
        applySetCropCustom(command);
      }
    }

    DateTime now = rtc.now();
    char timeBuffer[20];
    sprintf(timeBuffer, "%04d-%02d-%02dT%02d:%02d:%02d",
            now.year(), now.month(), now.day(),
            now.hour(), now.minute(), now.second());
    Serial.print("Time: ");
    Serial.println(timeBuffer);

    float temperature = dht.readTemperature();
    float humidity = dht.readHumidity();

    if (isnan(temperature) || isnan(humidity)) {
      Serial.println("Failed to read from DHT11!");
      temperature = 0;
      humidity = 0;
    }

    int floor1_avg = readAverageMoisture(floor1Sensors);
    int floor2_avg = readAverageMoisture(floor2Sensors);

    Serial.print("Temp: "); Serial.print(temperature); Serial.println(" °C");
    Serial.print("Humidity: "); Serial.print(humidity); Serial.println(" %");
    Serial.print("Floor 1 Moisture: "); Serial.println(floor1_avg);
    Serial.print("Floor 2 Moisture: "); Serial.println(floor2_avg);

    if (isAutomationOn) {
      int currentHour = now.hour();
      bool isGrowLightSchedule = (currentHour >= 7 && currentHour < (7 + lightHours));
      digitalWrite(GROW_LIGHT_PIN, isGrowLightSchedule ? LOW : HIGH);
      Serial.println(isGrowLightSchedule ? "Grow Light ON" : "Grow Light OFF");

      if (!fanOn && temperature > TEMP_ON_THRESHOLD) {
        digitalWrite(FAN_PIN, LOW);
        Serial.println("Fan ON (High Temp)");
        fanOn = true;
      } else if (fanOn && temperature < TEMP_OFF_THRESHOLD) {
        digitalWrite(FAN_PIN, HIGH);
        Serial.println("Fan OFF (Temp Normal)");
        fanOn = false;
      }

      digitalWrite(SOLENOID_1_PIN, floor1_avg >= DRY_VALUE ? LOW : HIGH);
      Serial.println(floor1_avg >= DRY_VALUE ? "Watering Floor 1" : "Floor 1 Valve Closed - Soil Wet");

      digitalWrite(SOLENOID_2_PIN, floor2_avg >= DRY_VALUE ? LOW : HIGH);
      Serial.println(floor2_avg >= DRY_VALUE ? "Watering Floor 2" : "Floor 2 Valve Closed - Soil Wet");

      int solenoid1 = digitalRead(SOLENOID_1_PIN);
      int solenoid2 = digitalRead(SOLENOID_2_PIN);
      int dripSystem = (solenoid1 == LOW || solenoid2 == LOW) ? 1 : 0;
      digitalWrite(PUMP_PIN, dripSystem ? LOW : HIGH);
      Serial.println(dripSystem ? "Pump ON" : "Pump OFF");
    }

    int growLights = (digitalRead(GROW_LIGHT_PIN) == LOW) ? 1 : 0;
    int fans = (digitalRead(FAN_PIN) == LOW) ? 1 : 0;
    int solenoid1 = (digitalRead(SOLENOID_1_PIN) == LOW) ? 1 : 0;
    int solenoid2 = (digitalRead(SOLENOID_2_PIN) == LOW) ? 1 : 0;
    int dripSystem = (solenoid1 || solenoid2) ? 1 : 0;

    String data = "{";
    data += "\"temperature\":" + String(temperature, 2) + ",";
    data += "\"humidity\":" + String(humidity, 2) + ",";
    data += "\"upperSoilMoisture\":" + String(floor1_avg) + ",";
    data += "\"lowerSoilMoisture\":" + String(floor2_avg) + ",";
    data += "\"growLights\":" + String(growLights) + ",";
    data += "\"fans\":" + String(fans) + ",";
    data += "\"dripSystem\":" + String(dripSystem) + ",";
    data += "\"automation\":" + String(isAutomationOn ? 1 : 0) + ",";
    data += "\"crop\":\"" + activeCrop + "\"";
    data += "}";

    Serial1.println(data);
    Serial.println("Sent to ESP32: " + data);
    Serial.println("----");
  }
}
