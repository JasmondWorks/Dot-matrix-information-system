#ifndef FULL_CALENDAR_H
#define FULL_CALENDAR_H

#include <NTPClient.h>
#include <WiFiUdp.h>

// Define NTP Client to get time

unsigned long int initializeSecCount();
void initializeNtp();

#endif