#include <LittleFS.h>
#include <FS.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <WebSocketsServer.h>

#define UNLOCK_PIN 2
#define LOCK_PIN 15
#define TRUNK_PIN 4
#define PANIC_PIN 5
#define ON_PIN 25
#define START_PIN 27
#define ON_STATE_PIN 32

const char* ssid = "ALI_SHTEWI_CAR";
const char* password = "shtewe455";

AsyncWebServer server(80);
WebSocketsServer webSocket(81);

bool carStarted = false;
bool relayState = false;

unsigned long lastDebounceTime = 0;
const unsigned long debounceDelay = 50;
bool lastButtonState = HIGH;
bool stableButtonState = HIGH;  // الحالة المستقرة للإشارة

void sendPulse(int pin) {
    digitalWrite(pin, HIGH);
    delay(500);
    digitalWrite(pin, LOW);
}

void startCar() {
    if (digitalRead(ON_STATE_PIN) == LOW) {
        Serial.println("🚫 لا يمكن تشغيل السيارة بسبب نبضة سالبة!");
        return;
    }
    
    if (!carStarted) {
        Serial.println("🔹 تشغيل السيارة...");
        digitalWrite(ON_PIN, HIGH);
        delay(2500);
        
        if (digitalRead(ON_STATE_PIN) == LOW) {
            Serial.println("🚫 تم الكشف عن نبضة سالبة أثناء التشغيل، إلغاء تشغيل السيارة!");
            digitalWrite(ON_PIN, LOW);
            return;
        }

        digitalWrite(START_PIN, HIGH);
        delay(1000);
        digitalWrite(START_PIN, LOW);
        carStarted = true;
        webSocket.broadcastTXT("{\"state\": \"STARTED\"}");
    }
}

void stopCar() {
    if (carStarted) {
        Serial.println("🔹 إيقاف تشغيل السيارة...");
        digitalWrite(ON_PIN, LOW);
        delay(500);
        carStarted = false;
        webSocket.broadcastTXT("{\"state\": \"STOPPED\"}");
    }
}

void handleWebSocket(uint8_t num, WStype_t type, uint8_t* payload, size_t length) {
  if (type == WStype_TEXT) {
    String state = String((char*)payload);
    
    if (state == "LOCKED") {
      sendPulse(LOCK_PIN);
      relayState = true;
      webSocket.broadcastTXT("{\"state\": \"LOCKED\"}");
    } else if (state == "UNLOCKED") {
      sendPulse(UNLOCK_PIN);
      relayState = false;
      webSocket.broadcastTXT("{\"state\": \"UNLOCKED\"}");
    } else if (state == "PANIC") {
      sendPulse(PANIC_PIN);
      webSocket.broadcastTXT("{\"state\": \"PANIC\"}");
    } else if (state == "TRUNKUP") {
      sendPulse(TRUNK_PIN);
      webSocket.broadcastTXT("{\"state\": \"TRUNKUP\"}");
    } else if (state == "STARTED") {
      startCar();
    } else if (state == "STOPPED") {
      stopCar();
    }
  }
}

void setup() {
    Serial.begin(115200);
    WiFi.softAP(ssid, password);
    Serial.println("✅ نقطة الاتصال تم تفعيلها");
    
    pinMode(UNLOCK_PIN, OUTPUT);
    pinMode(LOCK_PIN, OUTPUT);
    pinMode(TRUNK_PIN, OUTPUT);
    pinMode(PANIC_PIN, OUTPUT);
    pinMode(ON_PIN, OUTPUT);
    pinMode(START_PIN, OUTPUT);
    pinMode(ON_STATE_PIN, INPUT_PULLUP);
    
    carStarted = false;
    relayState = false;
    
    if (!LittleFS.begin()) {
        Serial.println("❌ فشل في فتح LittleFS، سيتم إعادة التشغيل...");
        ESP.restart();
    }
    
    server.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");
    server.on("/status", HTTP_GET, [](AsyncWebServerRequest* request) {
        String state = carStarted ? "STARTED" : "STOPPED";
        request->send(200, "application/json", "{\"state\": \"" + state + "\"}");
    });
    
    webSocket.begin();
    webSocket.onEvent(handleWebSocket);
    server.begin();
    Serial.println("✅ الخادم جاهز!");
}

void loop() {
  webSocket.loop();

  bool currentButtonState = digitalRead(ON_STATE_PIN);

  if (currentButtonState != lastButtonState) {
      lastDebounceTime = millis();
  }

  if ((millis() - lastDebounceTime) > debounceDelay) {
      if (currentButtonState != stableButtonState) {
          stableButtonState = currentButtonState;

          if (stableButtonState == LOW) {
              webSocket.broadcastTXT("{\"startedUsingKey\": \"ON_STATE_LOW\"}");
              stopCar();
          } else {
              webSocket.broadcastTXT("{\"startedUsingKey\": \"ON_STATE_HIGH\"}");
          }
      }
  }

  lastButtonState = currentButtonState;
}
