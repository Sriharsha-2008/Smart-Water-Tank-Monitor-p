#define BLYNK_TEMPLATE_ID   "TMPL3RZEXiLr9"
#define BLYNK_TEMPLATE_NAME "Smart Water Monitoring System"
#define BLYNK_AUTH_TOKEN    "vnDjjz0-xGIW68ulGxtsik70q2LkUk_U"
#define BLYNK_PRINT         Serial

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>

char ssid[] = "realme GT 6";
char pass[] = "srinikh1908";

#define TRIG_PIN   13
#define ECHO_PIN   14
#define RELAY_PIN  16

const float TANK_HEIGHT_CM = 19.0;
const int LOW_THRESHOLD = 20;
const int HIGH_THRESHOLD = 80;
const int LOW_RESET_AT = 30;
const int HIGH_RESET_AT = 70;

const long PULSE_TIMEOUT_US = 25000;

int levelPercent = 0;
bool pumpState = false;
bool autoMode = true;
bool lowSent = false;
bool fullSent = false;

bool manualOverrideON = false;
bool manualOverrideOFF = false;

BlynkTimer timer;

void setMotor(bool on) {
  if (pumpState == on) return;

  pumpState = on;
  digitalWrite(RELAY_PIN, on ? LOW : HIGH);

  Serial.println(on ? "Motor ON" : "Motor OFF");

  if (Blynk.connected()) {
    Blynk.virtualWrite(V3, on ? 1 : 0);
    Blynk.virtualWrite(V4, on ? 1 : 0);
  }
}

float measureDistance() {
  float sum = 0.0;
  int count = 0;

  for (int i = 0; i < 5; i++) {
    digitalWrite(TRIG_PIN, LOW);
    delayMicroseconds(2);

    digitalWrite(TRIG_PIN, HIGH);
    delayMicroseconds(10);
    digitalWrite(TRIG_PIN, LOW);

    long duration = pulseIn(ECHO_PIN, HIGH, PULSE_TIMEOUT_US);

    if (duration == 0) {
      delay(50);
      continue;
    }

    float distance = duration * 0.034 / 2.0;

    if (distance >= 2.0 && distance <= TANK_HEIGHT_CM + 5.0) {
      sum += distance;
      count++;
    }

    delay(50);
  }

  if (count == 0) return -1.0;

  return sum / count;
}

BLYNK_CONNECTED() {
  Blynk.syncVirtual(V4);
  Blynk.syncVirtual(V5);
  Blynk.virtualWrite(V3, pumpState ? 1 : 0);
}

BLYNK_WRITE(V4) {
  bool state = param.asInt();

  if (state) {
    manualOverrideON = true;
    manualOverrideOFF = false;
    setMotor(true);
    Serial.println("Manual ON");
  } else {
    manualOverrideON = false;
    manualOverrideOFF = true;
    setMotor(false);
    Serial.println("Manual OFF");
  }
}

BLYNK_WRITE(V5) {
  autoMode = param.asInt();

  Serial.println(autoMode ? "Mode: AUTO" : "Mode: MANUAL");

  if (autoMode) {
    manualOverrideON = false;
    manualOverrideOFF = false;
  }
}

void tankLogic() {
  float distance = measureDistance();

  if (distance < 0) {
    Serial.println("Sensor error");
    if (!Blynk.connected()) setMotor(false);
    return;
  }

  if (distance > TANK_HEIGHT_CM) distance = TANK_HEIGHT_CM;

  levelPercent = ((TANK_HEIGHT_CM - distance) / TANK_HEIGHT_CM) * 100;
  levelPercent = constrain(levelPercent, 0, 100);

  Serial.print("Level: ");
  Serial.print(levelPercent);
  Serial.println("%");

  if (Blynk.connected()) {
    Blynk.virtualWrite(V1, levelPercent);
  }

  if (levelPercent > LOW_RESET_AT) lowSent = false;
  if (levelPercent < HIGH_RESET_AT) fullSent = false;

  if (levelPercent <= LOW_THRESHOLD && !lowSent && Blynk.connected()) {
    Blynk.logEvent("low_water", "Water level is low");
    lowSent = true;
    fullSent = false;
  }

  if (levelPercent >= HIGH_THRESHOLD && !fullSent && Blynk.connected()) {
    Blynk.logEvent("tank_full", "Tank is full");
    fullSent = true;
    lowSent = false;
  }

  if (levelPercent >= HIGH_THRESHOLD && pumpState) {
    setMotor(false);
    manualOverrideON = false;
    manualOverrideOFF = false;
    return;
  }

  if (manualOverrideON) {
    if (!pumpState) setMotor(true);
    return;
  }

  if (manualOverrideOFF) {
    if (levelPercent <= LOW_THRESHOLD) {
      manualOverrideOFF = false;
    } else {
      if (pumpState) setMotor(false);
      return;
    }
  }

  if (autoMode) {
    if (levelPercent <= LOW_THRESHOLD && !pumpState) {
      setMotor(true);
    } else if (levelPercent >= HIGH_THRESHOLD && pumpState) {
      setMotor(false);
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(RELAY_PIN, OUTPUT);

  digitalWrite(RELAY_PIN, HIGH);

  WiFi.begin(ssid, pass);

  Blynk.config(BLYNK_AUTH_TOKEN);
  Blynk.connect(5000);

  timer.setInterval(2000L, tankLogic);
}

void loop() {
  Blynk.run();
  timer.run();
}
