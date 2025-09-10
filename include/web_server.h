#ifndef WEB_SERVER_H
#define WEB_SERVER_H

void setupWebServer();
void handleWebServer();
void setupWebSocket();
void broadcastStatusIfNeeded(bool force);

#endif // WEB_SERVER_H
