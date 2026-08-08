#ifndef ADF4351_H
#define ADF4351_H

#include <Arduino.h>
#include <SPI.h>

// Globale constanten en pinnen nodig voor de ADF4351
extern const uint32_t MOD;
extern const uint32_t PFD;
extern const uint32_t DIVIDER;
extern float currentFreq;
extern uint8_t pwr;
extern float correctieOffset;
extern unsigned long StartTime;

#define LE_PIN 5 

extern uint32_t pwr_select[4];

void WriteRegister(uint32_t data);
void updateFrequency(float, uint8_t, float);

#endif 
