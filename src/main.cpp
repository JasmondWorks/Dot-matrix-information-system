#include "display_manager.h"
#include "full-calendar.h"
#include "web_server.h"
#include "wifi_manager.h"
#include <Arduino.h>
#include <ESP8266HTTPClient.h> // if you use the 204 check
#include <ESP8266WebServer.h>
#include <LittleFS.h>
#include <WebSocketsServer.h>

ESP8266WebServer server(80);
WebSocketsServer ws(81);

// =========================
// Global Message Storage
// =========================
String messageText = "Hello"; // Default message

unsigned long int secCount = 0;

// =========================
// Setup
// =========================
void setup() {
  Serial.begin(115200);

  // Initialize LittleFS
  if (!LittleFS.begin()) {
    Serial.println("An Error has occurred while mounting LittleFS");
    return;
  }

  // Initialize Dot Matrix
  setupDisplay();
  setupWiFi();
  setupWebServer();
  setupWebSocket();
  initializeNtp();

  // Send first snapshot a moment after boot
  broadcastStatusIfNeeded(true);
}

// =========================
// Loop
// =========================
unsigned long lastBeat = 0;
const unsigned long BEAT_INTERVAL = 5000; // heartbeat/broadcast interval
unsigned long lastSecCount = 0;
const unsigned long SEC_COUNT_INTERVAL = 1000;
NetStatus lastSent = NET_DISCONNECTED; // so we send on change immediately

void loop() {
  handleDisplay();

  // Check internet availability and log status
  NetStatus net = getNetStatus();
  bool connectedToInternet = net == NET_ONLINE;

  if (connectedToInternet)
    secCount = initializeSecCount();

  // Initialize second of the day count
  // secCount =
  int hour = secCount / 3600, min = (secCount / 60) % 60, sec = secCount % 60;

  // Extract sec, min and hour from secCount and format time for display
  static char timeBuf[9]; // "HH:MM:SS" + '\0'
  snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d:%02d", hour, min, sec);
  const char *timeStr = timeBuf;
  displayMessage(timeStr);

  handleWebServer();
  updateConnectState(); // keep state advancing even if /wifi/status isn’t
  ws.loop();

  unsigned long now = millis();
  if (now - lastBeat >= BEAT_INTERVAL) {
    lastBeat = now;
    broadcastStatusIfNeeded(/*force=*/false);
  }
  if (now - lastSecCount >= SEC_COUNT_INTERVAL) {
    lastSecCount += SEC_COUNT_INTERVAL;

    secCount++;
  }
  // delay(5);
  // secCount++;
}
