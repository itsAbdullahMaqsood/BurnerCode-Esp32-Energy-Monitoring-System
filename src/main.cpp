/************ BLYNK CONFIG ************/
#define BLYNK_TEMPLATE_ID "TMPL6mkibvkAx"
#define BLYNK_TEMPLATE_NAME "AC Energy Monitor"
#define BLYNK_AUTH_TOKEN "Jke64WyD6F82wWPZdkad56tFsBDTU_t7"

#define BLYNK_PRINT Serial

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>

/************ WIFI ************/
char ssid[] = "A32";
char pass[] = "Aboodi1123";

const char *firebaseHost = "iot-project-283d4-default-rtdb.firebaseio.com"; // TODO: replace this
const char *firebaseAuth = ""; // optional: database secret or auth token

/************ ESP32 ADC PINS ************/
const int voltagePin = 36; // SP
const int currentPin = 35; // SN

/************ BLYNK VIRTUAL PINS ************/
#define VPIN_VOLTAGE V1
#define VPIN_CURRENT V2
#define VPIN_POWER   V3

BlynkTimer timer;
void sendToFirebase(float voltage, float current, float power);


// MQTT removed — using Firebase REST API via HTTPS

/************ READ VOLTAGE ************/
float readVoltageRMS() {
  const int samples = 1000;
  long sum = 0;

  for (int i = 0; i < samples; i++) {
    int adc = analogRead(voltagePin);
    int centered = adc - 2048;
    sum += centered * centered;
    delayMicroseconds(200);
  }

  float mean = sum / (float)samples;
  if (mean <= 0) return 0;

  float rms = sqrt(mean);
  return rms * 0.2395;   // calibrated by you
}

/************ READ CURRENT ************/
float readCurrentRMS() {
  const int samples = 1000;
  long sum = 0;

  for (int i = 0; i < samples; i++) {
    int adc = analogRead(currentPin);
    int centered = adc - 2048;
    sum += centered * centered;
    delayMicroseconds(200);
  }

  float mean = sum / (float)samples;
  if (mean <= 0) return 0;   // prevents NaN

  float rms = sqrt(mean);
  return rms * 0.013;       // calibration factor
}

/************ MAIN SENSOR TASK ************/
void readAndSendData() {
  float voltage = readVoltageRMS();
  float current = readCurrentRMS();
  float power   = voltage * current;

  Serial.print("V: "); Serial.print(voltage);
  Serial.print(" I: "); Serial.print(current);
  Serial.print(" P: "); Serial.println(power);

  Blynk.virtualWrite(VPIN_VOLTAGE, voltage);
  Blynk.virtualWrite(VPIN_CURRENT, current);
  Blynk.virtualWrite(VPIN_POWER, power);

  // Send reading to Firebase Realtime Database via HTTPS
  sendToFirebase(voltage, current, power);
}

void sendToFirebase(float voltage, float current, float power)
{
  if (WiFi.status() != WL_CONNECTED)
  {
    Serial.println("WiFi not connected, skipping Firebase POST");
    return;
  }

  WiFiClientSecure client;
  client.setInsecure(); // for development; replace with proper cert pinning for production

  HTTPClient https;
  String url = String("https://") + firebaseHost + "/readings.json";
  if (String(firebaseAuth).length() > 0)
  {
    url += "?auth=" + String(firebaseAuth);
  }

  https.begin(client, url);

  String payload = "{";
  payload += "\"voltage\":" + String(voltage, 2) + ",";
  payload += "\"current\":" + String(current, 2) + ",";
  payload += "\"power\":"   + String(power, 2);
  payload += "}";

  int httpCode = https.POST(payload);
  if (httpCode > 0)
  {
    String payloadRes = https.getString();
    Serial.printf("Firebase POST code: %d\n", httpCode);
    Serial.println(payloadRes);
  }
  else
  {
    Serial.printf("Firebase POST failed, error: %s\n", https.errorToString(httpCode).c_str());
  }

  https.end();
}

/************ SETUP ************/
void setup() {
  Serial.begin(115200);

  analogReadResolution(12);
  analogSetPinAttenuation(voltagePin, ADC_11db);
  analogSetPinAttenuation(currentPin, ADC_11db);

  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);

  // MQTT removed. Firebase will be written to via HTTPS in `sendToFirebase()`.

  timer.setInterval(1000L, readAndSendData);
}

/************ LOOP ************/
void loop() {
  Blynk.run();
  timer.run();
}
