#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <Arduino.h>
#include <ESP8266HTTPClient.h>
#include <ESP8266WiFi.h>
#include <WiFiClient.h>

// ---- connection state (non-blocking) ----
enum ConnState : uint8_t { CS_IDLE, CS_CONNECTING, CS_CONNECTED, CS_FAILED };

struct WifiConnection {
  ConnState state = CS_IDLE;
  String targetSsid;
  uint32_t startedAt = 0;
  uint32_t timeoutMs = 20000;      // 20s deadline
  int lastResult = WL_IDLE_STATUS; // WiFi.waitForConnectResult() style codes
  String failReason;
};

enum NetStatus {
  NET_DISCONNECTED,
  NET_WIFI_ONLY,
  NET_CAPTIVE_PORTAL,
  NET_ONLINE
};

bool hasWifi();

bool canResolveDNS(const char *host);

bool canOpenTcp(const char *host, uint16_t port, uint16_t timeoutMs);

bool internet204(uint16_t timeoutMs);

NetStatus getNetStatus();

extern WifiConnection wifiConn;
extern const char *ssid;

void setupWiFi();
void startConnect(const String &ssid, const String &pass);
void updateConnectState();
const char *wlToText(int s);
const char *statusToStr(NetStatus s);

#endif // WIFI_MANAGER_H
