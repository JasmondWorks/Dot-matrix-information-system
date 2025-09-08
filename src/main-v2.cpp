// #include <Arduino.h>
// #include <ArduinoJson.h>
// #include <ESP8266WebServer.h>
// #include <ESP8266WiFi.h>
// #include <LittleFS.h>

// #include <MD_MAX72xx.h>
// #include <MD_Parola.h>
// #include <SPI.h>

// // =========================
// // Dot Matrix Config
// // =========================
// #define HARDWARE_TYPE MD_MAX72XX::FC16_HW
// #define MAX_DEVICES 16 // Number of 8x8 modules
// #define CLK_PIN D5     // or SCK
// #define DATA_PIN D7    // or MOSI
// #define CS_PIN D8      // or SS

// MD_Parola parola = MD_Parola(HARDWARE_TYPE, CS_PIN, MAX_DEVICES);

// // =========================
// // WiFi Config (Access Point Mode)
// // =========================
// const char *ssid = "ESP_DotMatrix";
// const char *password = "12345678"; // Minimum 8 chars

// ESP8266WebServer server(80);

// // =========================
// // Global Message Storage
// // =========================
// String messageText = "Hello"; // Default message

// // ---- connection state (non-blocking) ----
// enum ConnState : uint8_t { CS_IDLE, CS_CONNECTING, CS_CONNECTED, CS_FAILED };
// struct {
//   ConnState state = CS_IDLE;
//   String targetSsid;
//   uint32_t startedAt = 0;
//   uint32_t timeoutMs = 20000;      // 20s deadline
//   int lastResult = WL_IDLE_STATUS; // WiFi.waitForConnectResult() style codes
//   String failReason;
// } wifiConn;

// // helper → text for WiFi.status()/result
// const char *wlToText(int s) {
//   switch (s) {
//   case WL_CONNECTED:
//     return "WL_CONNECTED";
//   case WL_NO_SSID_AVAIL:
//     return "WL_NO_SSID_AVAIL";
//   case WL_CONNECT_FAILED:
//     return "WL_CONNECT_FAILED";
//   case WL_IDLE_STATUS:
//     return "WL_IDLE_STATUS";
//   case WL_DISCONNECTED:
//     return "WL_DISCONNECTED";
//   default:
//     return "UNKNOWN";
//   }
// }

// const char *encTypeToStr(uint8_t e) {
//   switch (e) {
//   case ENC_TYPE_WEP:
//     return "WEP";
//   case ENC_TYPE_TKIP:
//     return "WPA/TKIP";
//   case ENC_TYPE_CCMP:
//     return "WPA2/CCMP";
//   case ENC_TYPE_AUTO:
//     return "AUTO";
//   case ENC_TYPE_NONE:
//     return "OPEN";
//   default:
//     return "UNKNOWN";
//   }
// }

// // =========================
// // Handlers
// // =========================
// void handleRoot() {
//   File f = LittleFS.open("/index.html", "r");
//   if (!f) {
//     server.send(404, "text/plain", "Not found");
//     return;
//   }

//   String html = "";
//   html.reserve(f.size()); // helps avoid fragmenting heap
//   while (f.available())
//     html += f.readString();

//   // Replace placeholders like {{device}}, {{uptime}}
//   html.replace("{{message}}", messageText);

//   server.send(200, "text/html", html);
//   f.close();
// }
// void handleNotFound() {
//   File f = LittleFS.open("/not-found.html", "r");
//   if (!f) {
//     server.send(404, "text/plain", "Not found");
//     return;
//   }

//   String html = "";
//   html.reserve(f.size()); // helps avoid fragmenting heap
//   while (f.available())
//     html += f.readString();

//   server.send(200, "text/html", html);
//   f.close();
// }

// void handleScanStart() {
//   // Start only if no scan running
//   int st = WiFi.scanComplete();
//   if (st == WIFI_SCAN_RUNNING) {
//     server.send(200, "application/json", "{\"status\":\"scanning\"}");
//     return;
//   }
//   WiFi.scanDelete();
//   // true => async scan (non-blocking)
//   WiFi.scanNetworks(true);
//   server.send(200, "application/json", "{\"status\":\"started\"}");
// }

// void handleScanResults() {
//   int n = WiFi.scanComplete();

//   if (n == WIFI_SCAN_RUNNING) {
//     server.send(200, "application/json", "{\"status\":\"scanning\"}");
//     return;
//   }
//   if (n < 0) { // -2: no scan started yet; -1: running (handled above)
//     server.send(200, "application/json", "{\"status\":\"idle\"}");
//     return;
//   }

//   // Build JSON array
//   String json = "{\"status\":\"done\",\"networks\":[";
//   for (int i = 0; i < n; i++) {
//     if (i)
//       json += ',';
//     json += "{\"ssid\":\"" + String(WiFi.SSID(i)) + "\"";
//     json += ",\"rssi\":" + String(WiFi.RSSI(i));
//     json += ",\"channel\":" + String(WiFi.channel(i));
//     json +=
//         ",\"secure\":\"" + String(encTypeToStr(WiFi.encryptionType(i))) +
//         "\"";
//     json += ",\"hidden\":" + String(WiFi.isHidden(i) ? "true" : "false");
//     json += "}";
//   }
//   json += "]}";

//   // Clear results so a new scan can be started later
//   WiFi.scanDelete();

//   server.send(200, "application/json", json);
// }

// void startConnect(const String &ssid, const String &pass) {
//   wifiConn.state = CS_CONNECTING;
//   wifiConn.targetSsid = ssid;
//   wifiConn.startedAt = millis();
//   wifiConn.lastResult = WL_IDLE_STATUS;
//   wifiConn.failReason = "";

//   // Keep AP alive for config portals:
//   WiFi.mode(WIFI_AP_STA);
//   WiFi.disconnect(true); // drop old STA config
//   delay(100);
//   WiFi.begin(ssid.c_str(), pass.length() ? pass.c_str() : nullptr);
// }

// void updateConnectState() {
//   if (wifiConn.state != CS_CONNECTING)
//     return;

//   // success?
//   if (WiFi.status() == WL_CONNECTED) {
//     wifiConn.state = CS_CONNECTED;
//     wifiConn.lastResult = WL_CONNECTED;
//     return;
//   }
//   // timeout/failure?
//   if (millis() - wifiConn.startedAt > wifiConn.timeoutMs) {
//     int st = WiFi.status();
//     wifiConn.state = CS_FAILED;
//     wifiConn.lastResult = st;
//     wifiConn.failReason = wlToText(st);
//     // optional: stop trying to connect further
//     WiFi.disconnect(true);
//   }
// }

// // ---- routes ----

// // POST /wifi/connect  body: {"ssid":"...", "password":"..."}
// void handleWifiConnect() {
//   // Expect JSON body
//   String body = server.arg("plain");
//   String ssid, password;

//   // Parse JSON (ArduinoJson)
//   StaticJsonDocument<256> doc;
//   DeserializationError err = deserializeJson(doc, body);
//   if (err) {
//     server.send(400, "application/json",
//                 "{\"ok\":false,\"error\":\"invalid_json\"}");
//     return;
//   }
//   if (!doc["ssid"].is<String>()) {
//     server.send(400, "application/json",
//                 "{\"ok\":false,\"error\":\"ssid_required\"}");
//     return;
//   }
//   ssid = (const char *)doc["ssid"];
//   password = doc["password"].is<String>() ? (const char *)doc["password"] :
//   "";

//   // If already connected to same SSID, short-circuit
//   if (WiFi.status() == WL_CONNECTED && WiFi.SSID() == ssid) {
//     server.send(200, "application/json",
//                 "{\"ok\":true,\"state\":\"connected\",\"message\":\"already_"
//                 "connected\"}");
//     return;
//   }

//   startConnect(ssid, password);
//   server.send(
//       202, "application/json",
//       "{\"ok\":true,\"state\":\"connecting\",\"message\":\"attempt_started\"}");
// }

// // GET /wifi/status → { state, ssid, ip, rssi, result }
// void handleWifiStatus() {
//   updateConnectState(); // keep state fresh

//   String json = "{\"state\":\"";
//   switch (wifiConn.state) {
//   case CS_IDLE:
//     json += "idle";
//     break;
//   case CS_CONNECTING:
//     json += "connecting";
//     break;
//   case CS_CONNECTED:
//     json += "connected";
//     break;
//   case CS_FAILED:
//     json += "failed";
//     break;
//   }
//   json += "\"";

//   json += ",\"ssid\":\"" + String(WiFi.SSID()) + "\"";

//   if (WiFi.status() == WL_CONNECTED) {
//     json += ",\"ip\":\"" + WiFi.localIP().toString() + "\"";
//     json += ",\"rssi\":" + String(WiFi.RSSI());
//   } else {
//     json += ",\"ip\":\"\"";
//     json += ",\"rssi\":null";
//   }

//   json += ",\"result\":\"" + String(wlToText(wifiConn.lastResult)) + "\"";
//   if (wifiConn.state == CS_FAILED && wifiConn.failReason.length()) {
//     json += ",\"reason\":\"" + wifiConn.failReason + "\"";
//   }
//   json += "}";

//   server.send(200, "application/json", json);
// }

// void handleSend() {
//   if (server.method() == HTTP_POST) {
//     if (server.hasArg("message")) {
//       messageText = server.arg("message"); // Save new message

//       Serial.println("Message: " + messageText);

//       parola.displayClear();
//       parola.displayScroll(messageText.c_str(), PA_CENTER, PA_SCROLL_LEFT,
//       100);
//     }
//   }
//   server.sendHeader("Location", "/"); // Redirect back to home
//   server.send(303);
// }

// static String getMimeType(const String &p) {
//   if (p.endsWith(".html"))
//     return "text/html";
//   if (p.endsWith(".css"))
//     return "text/css";
//   if (p.endsWith(".js"))
//     return "application/javascript";
//   if (p.endsWith(".json"))
//     return "application/json";
//   if (p.endsWith(".png"))
//     return "image/png";
//   if (p.endsWith(".jpg"))
//     return "image/jpeg";
//   if (p.endsWith(".svg"))
//     return "image/svg+xml";
//   if (p.endsWith(".ico"))
//     return "image/x-icon";
//   return "text/plain";
// }

// static bool serveFromFS(const String &uri) {
//   String path = uri;
//   if (path.endsWith("/"))
//     path += "index.html";

//   // prefer gz
//   String gz = path + ".gz";
//   if (LittleFS.exists(gz)) {
//     File f = LittleFS.open(gz, "r");
//     server.sendHeader("Content-Encoding", "gzip");
//     server.streamFile(f, getMimeType(path));
//     f.close();
//     return true;
//   }
//   if (LittleFS.exists(path)) {
//     File f = LittleFS.open(path, "r");
//     server.streamFile(f, getMimeType(path));
//     f.close();
//     return true;
//   }
//   return false;
// }

// // =========================
// // Setup
// // =========================
// void setup() {
//   Serial.begin(115200);
//   delay(5000);

//   server.serveStatic("/static", LittleFS, "/");

//   // Initialize LittleFS
//   if (!LittleFS.begin()) {
//     Serial.println("An Error has occurred while mounting LittleFS");
//     return;
//   }

//   // Serve anything in LittleFS, defaulting to index.html

//   // Initialize Dot Matrix
//   // parola.begin();
//   // parola.displayClear();
//   // parola.displayScroll(messageText.c_str(), PA_CENTER, PA_SCROLL_LEFT,
//   100);

//   // Start Access Point
//   WiFi.mode(WIFI_AP_STA);
//   WiFi.softAP("ESP-Portal");
//   Serial.println("Access Point started!");
//   Serial.print("Connect to: ");
//   Serial.println(ssid);
//   Serial.print("AP IP address: ");
//   Serial.println(WiFi.softAPIP());

//   // Setup Web Server routes
//   server.on("/static", handleRoot);
//   server.on("/scan/start", HTTP_GET, handleScanStart);
//   server.on("/scan/results", HTTP_GET, handleScanResults);
//   server.on("/wifi/connect", HTTP_POST, handleWifiConnect);
//   server.on("/wifi/status", HTTP_GET, handleWifiStatus);
//   server.on("/wifi/forget", HTTP_POST, []() {
//     // e.g., wipe saved creds or your own stored list
//     WiFi.disconnect(true); // drops STA config
//     server.send(200, "application/json", "{\"ok\":true}");
//   });
//   server.on("/send", handleSend);

//   // server.onNotFound([]() {
//   //   // auto u = server.uri();
//   //   // if (u.startsWith("/wifi/") || u.startsWith("/scan/")) {
//   //   //   server.send(404, "text/plain", "Not found");
//   //   //   return;
//   //   // }
//   //   // if (serveFromFS(u))
//   //   //   return;
//   //   server.send(404, "text/plain", "Not found");
//   // });
//   server.onNotFound(handleNotFound);

//   server.begin();
//   Serial.println("Web server started!");
// }

// // =========================
// // Loop
// // =========================
// void loop() {
//   // if (parola.displayAnimate()) {
//   //   parola.displayReset();
//   // }

//   server.handleClient();
//   updateConnectState(); // keep state advancing even if /wifi/status isn’t
//                         // polled constantly
// }
