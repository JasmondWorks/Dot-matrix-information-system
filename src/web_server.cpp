#include "web_server.h"
#include "display_manager.h"
#include "wifi_manager.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <ESP8266WebServer.h>
#include <ESP8266WiFi.h>
#include <LittleFS.h>
#include <WebSocketsServer.h> // <— WebSocket

// External dependencies defined in main.cpp
// ESP8266WebServer server(80);
// WebSocketsServer ws(81); // ws://<ip>:81
extern ESP8266WebServer server;
extern WebSocketsServer ws;
extern String messageText;

// Forward declarations for local functions
String getMimeType(String path);
bool handleFileRead(String path);
void handleRoot();
void handleScanStart();
void handleScanResults();
void handleWifiConnect();
void handleWifiStatus();
void handleSend();
void handleNotFound();
const char *encTypeToStr(uint8_t e);

void setupWebServer() {
  // Setup Web Server routes
  server.on("/", handleRoot);
  server.on("/scan/start", HTTP_GET, handleScanStart);
  server.on("/scan/results", HTTP_GET, handleScanResults);
  server.on("/wifi/connect", HTTP_POST, handleWifiConnect);
  server.on("/wifi/status", HTTP_GET, handleWifiStatus);
  server.on("/wifi/forget", HTTP_POST, []() {
    // e.g., wipe saved creds or your own stored list
    WiFi.disconnect(true); // drops STA config
    server.send(200, "application/json", "{\"ok\":true}");
  });
  server.on("/send", handleSend);

  server.onNotFound(handleNotFound);

  server.begin();
  Serial.println("Web server started!");
}

void handleWebServer() { server.handleClient(); }

// =========================
// Handlers
// =========================
void handleRoot() {
  File f = LittleFS.open("/index.html", "r");
  if (!f) {
    server.send(404, "text/plain", "Not found");
    return;
  }

  String html = "";
  html.reserve(f.size()); // helps avoid fragmenting heap
  while (f.available())
    html += f.readString();

  // Replace placeholders like {{device}}, {{uptime}}
  html.replace("{{message}}", messageText);

  server.send(200, "text/html", html);
  f.close();
}

void handleScanStart() {
  // Start only if no scan running
  int st = WiFi.scanComplete();
  if (st == WIFI_SCAN_RUNNING) {
    server.send(200, "application/json", "{\"status\":\"scanning\"}");
    return;
  }
  WiFi.scanDelete();
  // true => async scan (non-blocking)
  WiFi.scanNetworks(true);
  server.send(200, "application/json", "{\"status\":\"started\"}");
}

void handleScanResults() {
  int n = WiFi.scanComplete();

  if (n == WIFI_SCAN_RUNNING) {
    server.send(200, "application/json", "{\"status\":\"scanning\"}");
    return;
  }
  if (n < 0) { // -2: no scan started yet; -1: running (handled above)
    server.send(200, "application/json", "{\"status\":\"idle\"}");
    return;
  }

  // Build JSON array
  String json = "{\"status\":\"done\",\"networks\":[";
  for (int i = 0; i < n; i++) {
    if (i)
      json += ',';
    json += "{\"ssid\":\"" + String(WiFi.SSID(i)) + "\"";
    json += ",\"rssi\":" + String(WiFi.RSSI(i));
    json += ",\"channel\":" + String(WiFi.channel(i));
    json +=
        ",\"secure\":\"" + String(encTypeToStr(WiFi.encryptionType(i))) + "\"";
    json += ",\"hidden\":" + String(WiFi.isHidden(i) ? "true" : "false");
    json += "}";
  }
  json += "]}";

  // Clear results so a new scan can be started later
  WiFi.scanDelete();

  server.send(200, "application/json", json);
}

// This function is also used in main.cpp, so it's duplicated for now.
// A better approach would be to have a shared utility file.
const char *encTypeToStr(uint8_t e) {
  switch (e) {
  case ENC_TYPE_WEP:
    return "WEP";
  case ENC_TYPE_TKIP:
    return "WPA/TKIP";
  case ENC_TYPE_CCMP:
    return "WPA2/CCMP";
  case ENC_TYPE_AUTO:
    return "AUTO";
  case ENC_TYPE_NONE:
    return "OPEN";
  default:
    return "UNKNOWN";
  }
}

void handleWifiConnect() {
  // Expect JSON body
  String body = server.arg("plain");
  String ssid, password;

  // Parse JSON (ArduinoJson)
  StaticJsonDocument<256> doc;
  DeserializationError err = deserializeJson(doc, body);
  if (err) {
    server.send(400, "application/json",
                "{\"ok\":false,\"error\":\"invalid_json\"}");
    return;
  }
  if (!doc["ssid"].is<String>()) {
    server.send(400, "application/json",
                "{\"ok\":false,\"error\":\"ssid_required\"}");
    return;
  }
  ssid = (const char *)doc["ssid"];
  password = doc["password"].is<String>() ? (const char *)doc["password"] : "";

  // If already connected to same SSID, short-circuit
  if (WiFi.status() == WL_CONNECTED && WiFi.SSID() == ssid) {
    server.send(200, "application/json",
                "{\"ok\":true,\"state\":\"connected\",\"message\":\"already_"
                "connected\"}");
    return;
  }

  startConnect(ssid, password);
  server.send(
      202, "application/json",
      "{\"ok\":true,\"state\":\"connecting\",\"message\":\"attempt_started\"}");
}

void handleWifiStatus() {
  updateConnectState(); // keep state fresh

  String json = "{\"state\":\"";
  switch (wifiConn.state) {
  case CS_IDLE:
    json += "idle";
    break;
  case CS_CONNECTING:
    json += "connecting";
    break;
  case CS_CONNECTED:
    json += "connected";
    break;
  case CS_FAILED:
    json += "failed";
    break;
  }
  json += "\"";

  json += ",\"ssid\":\"" + String(WiFi.SSID()) + "\"";

  if (WiFi.status() == WL_CONNECTED) {
    json += ",\"ip\":\"" + WiFi.localIP().toString() + "\"";
    json += ",\"rssi\":" + String(WiFi.RSSI());
  } else {
    json += ",\"ip\":\"\"";
    json += ",\"rssi\":null";
  }

  json += ",\"result\":\"" + String(wlToText(wifiConn.lastResult)) + "\"";
  if (wifiConn.state == CS_FAILED && wifiConn.failReason.length()) {
    json += ",\"reason\":\"" + wifiConn.failReason + "\"";
  }
  json += "}";

  server.send(200, "application/json", json);
}

void handleSend() {
  if (server.method() == HTTP_POST) {
    if (server.hasArg("message")) {
      messageText = server.arg("message"); // Save new message

      Serial.println("Message: " + messageText);

      displayMessage(messageText.c_str());
    }
  }
  server.sendHeader("Location", "/"); // Redirect back to home
  server.send(303);
}

String getMimeType(String path) {
  if (path.endsWith(".html"))
    return "text/html";
  else if (path.endsWith(".css"))
    return "text/css";
  else if (path.endsWith(".js"))
    return "application/javascript";
  else if (path.endsWith(".ico"))
    return "image/x-icon";
  else if (path.endsWith(".gz"))
    return "application/x-gzip";
  return "text/plain";
}

bool handleFileRead(String path) {
  if (path.endsWith("/")) {
    path += "index.html";
  }
  String contentType = getMimeType(path);
  String pathWithGz = path + ".gz";
  if (LittleFS.exists(pathWithGz) || LittleFS.exists(path)) {
    if (LittleFS.exists(pathWithGz)) {
      path += ".gz";
    }
    File file = LittleFS.open(path, "r");
    server.streamFile(file, contentType);
    file.close();
    return true;
  }
  return false;
}

void handleNotFound() {
  if (!handleFileRead(server.uri())) {
    // If the requested file is not found, serve not-found.html
    File f = LittleFS.open("/not-found.html", "r");
    if (!f) {
      // if not-found.html also doesn't exist, send plain text
      server.send(404, "text/plain", "Not Found");
      return;
    }
    String html = "";
    html.reserve(f.size());
    while (f.available()) {
      html += f.readString();
    }
    f.close();
    server.send(404, "text/html", html);
  }
}

// Web socket handling
void onWsEvent(uint8_t num, WStype_t type, uint8_t *payload, size_t len) {
  if (type == WStype_CONNECTED) {
    // Send immediate snapshot to the new client
    NetStatus s = getNetStatus();
    String json = "{\"status\":\"";
    json += statusToStr(s);
    json += "\",\"rssi\":";
    json += hasWifi() ? WiFi.RSSI() : -127;
    json += ",\"ip\":\"";
    json += hasWifi() ? WiFi.localIP().toString() : "";
    json += "\"}";
    ws.sendTXT(num, json);
  }
  // (Optional) handle client pings/commands if you add any later
}

extern NetStatus lastSent;

void broadcastStatusIfNeeded(bool force = false) {
  NetStatus s = getNetStatus();
  if (force || s != lastSent) {
    lastSent = s;
    String json = "{\"status\":\"";
    json += statusToStr(s);
    json += "\",\"rssi\":";
    json += hasWifi() ? WiFi.RSSI() : -127;
    json += ",\"ip\":\"";
    json += hasWifi() ? WiFi.localIP().toString() : "";
    json += "\"}";
    ws.broadcastTXT(json);
  }
}

void setupWebSocket() {
  ws.begin(); // start WS on :81
  ws.onEvent(onWsEvent);
}