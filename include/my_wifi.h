#ifndef MY_WIFI_H
#define MY_WIFI_H

#include <Arduino.h>
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <adf4351.h>

// Functie om de Wi-Fi en de Webserver op te starten
void initWiFiAndWebserver();

// We moeten in de Wi-Fi module kunnen praten met de variabelen uit main.cpp
extern int values[5];
//extern float currentFreq;
//extern uint8_t pwr;
extern unsigned long StartTime;
void updateFrequency(float, uint8_t, float);
void toFPGA(int channel, int values[]);

#endif