#include "wifi_manager.h"

const char *ssid = "ESP-Portal";
WifiConnection wifiConn;

void setupWiFi() {
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(ssid);
  Serial.println("Access Point started!");
  Serial.print("Connect to: ");
  Serial.println(ssid);
  Serial.print("AP IP address: ");
  Serial.println(WiFi.softAPIP());
}

void startConnect(const String &ssid, const String &pass) {
  wifiConn.state = CS_CONNECTING;
  wifiConn.targetSsid = ssid;
  wifiConn.startedAt = millis();
  wifiConn.lastResult = WL_IDLE_STATUS;
  wifiConn.failReason = "";

  // Keep AP alive for config portals:
  WiFi.mode(WIFI_AP_STA);
  WiFi.disconnect(true); // drop old STA config
  delay(100);
  WiFi.begin(ssid.c_str(), pass.length() ? pass.c_str() : nullptr);
}

void updateConnectState() {
  if (wifiConn.state != CS_CONNECTING)
    return;

  // success?
  if (WiFi.status() == WL_CONNECTED) {
    wifiConn.state = CS_CONNECTED;
    wifiConn.lastResult = WL_CONNECTED;
    return;
  }
  // timeout/failure?
  if (millis() - wifiConn.startedAt > wifiConn.timeoutMs) {
    int st = WiFi.status();
    wifiConn.state = CS_FAILED;
    wifiConn.lastResult = st;
    wifiConn.failReason = wlToText(st);
    // optional: stop trying to connect further
    WiFi.disconnect(true);
  }
}

const char *wlToText(int s) {
  switch (s) {
  case WL_CONNECTED:
    return "WL_CONNECTED";
  case WL_NO_SSID_AVAIL:
    return "WL_NO_SSID_AVAIL";
  case WL_CONNECT_FAILED:
    return "WL_CONNECT_FAILED";
  case WL_IDLE_STATUS:
    return "WL_IDLE_STATUS";
  case WL_DISCONNECTED:
    return "WL_DISCONNECTED";
  default:
    return "UNKNOWN";
  }
}

// Wifi Connection full state - Connected, disconnected, has internet
const char *statusToStr(NetStatus s) {
  switch (s) {
  case NET_ONLINE:
    return "ONLINE";
  case NET_CAPTIVE_PORTAL:
    return "CAPTIVE_PORTAL";
  case NET_WIFI_ONLY:
    return "WIFI_ONLY";
  default:
    return "DISCONNECTED";
  }
}

bool hasWifi() {
  return WiFi.status() == WL_CONNECTED && WiFi.localIP()[0] != 0;
}
bool canResolveDNS(const char *host = "www.google.com") {
  IPAddress ip;
  return WiFi.hostByName(host, ip) == 1;
}
bool canOpenTcp(const char *host = "1.1.1.1", uint16_t port = 53,
                uint16_t t = 1200) {
  WiFiClient c;
  c.setTimeout(t);
  bool ok = c.connect(host, port);
  if (ok)
    c.stop();
  return ok;
}
bool internet204(uint16_t t = 1500) {
  if (WiFi.status() != WL_CONNECTED)
    return false;
  WiFiClient cli;
  HTTPClient http;
  http.setTimeout(t);
  if (!http.begin(cli, "http://connectivitycheck.gstatic.com/generate_204"))
    return false;
  int code = http.GET();
  http.end();
  return code == 204;
}

NetStatus getNetStatus() {
  if (!hasWifi())
    return NET_DISCONNECTED;
  if (canResolveDNS() || canOpenTcp("1.1.1.1", 53) ||
      canOpenTcp("8.8.8.8", 53)) {
    if (internet204())
      return NET_ONLINE;
    return NET_WIFI_ONLY;
  }
  return NET_CAPTIVE_PORTAL;
}
