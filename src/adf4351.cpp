#include "adf4351.h"

// Functieprototypes (zodat main.cpp weet dat ze bestaan)
void WriteRegister(uint32_t data);
//void updateFrequency(float freqMHz);

// ==========================================================================
// DE COMMUNICATIE EN BEREKENINGSFUNCTIES
// ==========================================================================

void WriteRegister(uint32_t data) 
{
    SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0)); 
    digitalWrite(LE_PIN, LOW);
    
    for (int i = 3; i >= 0; i--) 
    {
        SPI.transfer((data >> (8 * i)) & 0xFF);
    }
    
    digitalWrite(LE_PIN, HIGH);
    SPI.endTransaction();
    delayMicroseconds(5);
}

void updateFrequency(float freqMHz, uint8_t pwr_bits, float correctieOffset) 
{
    //float correctieOffset; 
    float gecorrigeerdeFreq = freqMHz;

    gecorrigeerdeFreq = floor(gecorrigeerdeFreq * 20.0 + 0.5) / 20.0;

    uint32_t r4_bits;
    float actueleDivider;

    if (gecorrigeerdeFreq < 70)
    {
        r4_bits = 0xE; 
        actueleDivider = 64.0;
    } 
    else if (gecorrigeerdeFreq < 138)
    {
        r4_bits = 0xD; 
        actueleDivider = 32.0;
    } 
    else if (gecorrigeerdeFreq < 275)
    {
        r4_bits = 0xC; 
        actueleDivider = 16.0;
    } 
    else if (gecorrigeerdeFreq < 550)
    {
        r4_bits = 0xB; 
        actueleDivider = 8.0;
    } 
    else if (gecorrigeerdeFreq < 1100)
    {
        r4_bits = 0xA; 
        actueleDivider = 4.0;
    } 
    else if (gecorrigeerdeFreq < 2200)
    {
        r4_bits = 0x9; 
        actueleDivider = 2.0;
    } 
    else
    {
        r4_bits = 0x8; 
        actueleDivider = 1.0;
    }

    // 4. Update Register 4 (We vervangen de 'waarde' door pwr_select)
    // De 'waarde' zit op positie 20-23 (vandaar de << 20)
    //  Power select  -4dBm = 0x24  
    //                -1dBm = 0x2c   goed voor 70cm en 23cm
    //                +2dBm = 0x34
    //                +5dBm = 0x3C 
    uint32_t pwr_select[4] = {0x24, 0x2c, 0x34, 0x3c};
   
    uint32_t r4 = 0x000F0000 | (r4_bits << 20) | pwr_select[pwr_bits];   // er moet om een of andere reden toch een F in staan 0x000F003C
    WriteRegister(r4);

    delayMicroseconds(100);

    float vcoFreq = gecorrigeerdeFreq * actueleDivider;

    uint32_t integer_n = (uint32_t)(vcoFreq / (((float)PFD) + correctieOffset));
    uint32_t frac = (uint32_t)(((vcoFreq / (((float)PFD) + correctieOffset)) - integer_n) * MOD + 0.5);

    if (frac >= MOD) 
    {
        frac = 0;
        integer_n++;
    }

    uint32_t r0 = (integer_n << 15) | (frac << 3) | 0;
    WriteRegister(r0);

    currentFreq = freqMHz; 
    StartTime = millis();    

    Serial.print("Momenteel Ingestelde frequentie is: "); 
    Serial.print(freqMHz, 3); 
    Serial.println(" MHz");
    Serial.println("--------------------------------------------------------------------");
}