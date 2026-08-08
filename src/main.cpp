#include "my_wifi.h" // <--- Helemaal bovenaan toevoegen
#include <Arduino.h>
//#include <WebServer.h>
#include <DNSServer.h>
//#include <WiFiManager.h> // Wordt nu automatisch herkend dankzij platformio.ini
#include <EEPROM.h>
#include <SPI.h>

#include "adf4351.h"
#include "toFPGA.h"
/*
                              +-------------------+
                              |       ANTENNE      |
                              +-------------------+
                          |X|                       |X|
                          ---                       ---
                    EN --- [15]                     [1]  --- D23 (GPIO 23 / VSPI MOSI / DATA)
            VP (GPIO 36) - [14]       ESP32         [2]  --- D22 (GPIO 22 / I2C SCL)
            VN (GPIO 39) - [13]                     [3]  --- TX0 (GPIO 1)
           D34 (GPIO 34) - [12]                     [4]  --- RX0 (GPIO 3)
           D35 (GPIO 35) - [11]                     [5]  --- D21 (GPIO 21 / I2C SDA)
           D32 (GPIO 32) - [10]                     [6]  --- D19 (GPIO 19 / VSPI MISO)
           D33 (GPIO 33) - [9]                      [7]  --- D18 (GPIO 18 / VSPI CLK)
FPGA_CLK   D25 (GPIO 25) - [8]                      [8]  --- D5  (GPIO 5  / VSPI CS / LE)
FPGA_LE    D26 (GPIO 26) - [7]                      [9]  --- D17 (GPIO 17 / TX2)
FPGA_DATA  D27 (GPIO 27) - [6]                      [10] --- D16 (GPIO 16 / RX2)
           D14 (GPIO 14) - [5]                      [11] --- D4  (GPIO 4) // Schakelaartje naar massa  om de Wifi verbinding te clearen
           D12 (GPIO 12) - [4]                      [12] --- D2  (GPIO 2  / Ingebouwde LED)
           D13 (GPIO 13) - [3]                      [13] --- D15 (GPIO 15)
                     GND - [2]                      [14] --- GND
                VIN (5V)  - [1]                     [15] --- 3V3 (3.3V Uitgang)
                           +---------------------------+
                           |         [USB-C]           |
                           +---------------------------+
*/

// GEBRUIK GEEN GPIO 10 (is verbonden met interne Flash op de meeste ESP32's)
#define LE_PIN 5     // Latch Enable (LE) -> Veranderd naar GPIO 5 (veilige pin)

// Fysieke SPI pinnen voor de ESP32 (standaard VSPI bus):
// ----------------------------------------------------------------
// ADF4351 DATA (pin 3)  <-->  ESP32 GPIO 23 (MOSI)
// ADF4351 CLK  (pin 2)  <-->  ESP32 GPIO 18 (SCK)
// ADF4351 LE   (pin 1)  <-->  ESP32 GPIO 5  (SS/CS)
// SCK=18, MISO=19, MOSI=23, SS=5
// ----------------------------------------------------------------

// Bevroren parameters uit jouw optimale "Low Noise" instellingen
const uint32_t MOD = 300;
const uint32_t PFD = 30;     // 30 MHz (omdat R-counter = 1)
const uint32_t DIVIDER = 2;  // Hardware divider in R4 staat op 2

float currentFreq = 1279.35; // Standaard opstartwaarde
float correctieOffset = -0.0011;
#define FREQ_EEPROM_ADDR 40   // Adres voor de frequentie (na de values array)

// EEPROM Adres gedefinieerd voor de correctieOffset (4 bytes na pwr op adres 50)
#define OFFSET_EEPROM_ADDR 52 

int values[5] = {0,0,100,0,0}; // I, Q, phase, test, balance
int upperlimit[5] = {511,511,1000,1,511}; // I, Q, phase, test, balance
int lowerlimit[5] = {-511,-511,0,0,-511}; // I, Q, phase, test, balance
char name[5] = {'I','Q','P','T','B'};
int channel = 0;

int incomingByte = 0; // for incoming serial data
String input;
uint8_t pwr = 0;
float targetFreq;

unsigned long StartTime = 0;
unsigned long CurrentTime;

void toFPGA( int channel, int values[]);

DNSServer dnsServer;

//////////////////////////////////////////////////////////////////////////////////////////////////////////
void setup() 
{
  int i;
  int changed = 0;

  Serial.begin(115200); // open the serial port  
  WiFi.softAP("DigiWuffum_tuning"); 
  dnsServer.start(53, "*", WiFi.softAPIP());

  if (!EEPROM.begin(64)) 
  {
    Serial.println("Fout: EEPROM initialisatie mislukt!");
  }

  pinMode(FPGA_CLK, OUTPUT);
  pinMode(FPGA_DATA, OUTPUT);
  pinMode(FPGA_LE, OUTPUT);

  digitalWrite(FPGA_CLK, LOW);
  digitalWrite(FPGA_LE, LOW);
  digitalWrite(FPGA_DATA, LOW);

  pinMode(LE_PIN, OUTPUT);
  digitalWrite(LE_PIN, HIGH);
  SPI.begin(18, 19, 23, 5); // SCK=18, MISO=19, MOSI=23, SS=5

  // 1. Haal de opgeslagen frequentie op uit EEPROM
  EEPROM.get(FREQ_EEPROM_ADDR, currentFreq);
  if (currentFreq > 4400.0)
  {
    currentFreq = 1250.0; // lege eeprom geeft ffffffffff dus > 4400
    changed = 1;
  }
  targetFreq = currentFreq;
  EEPROM.get(50 , pwr);
  if (pwr>3)
  {
    pwr=0;
    changed = 1;
  }
 
  // Haal de opgeslagen correctieOffset op uit EEPROM bij opstarten
  EEPROM.get(OFFSET_EEPROM_ADDR, correctieOffset);
  if (correctieOffset > 1.0 || correctieOffset < -1.0 || isnan(correctieOffset))
  {
    correctieOffset = -0.0011;
    changed = 1;
  }

  delay(2000);
  WriteRegister(0x00580005);  // R5
  WriteRegister(0x000004B3);  // R3
  WriteRegister(0xE0005E42);  // R2   
  WriteRegister(0x09008961);  // R1   

  // 4. Stel de opgehaalde frequentie in (schrijft R0)
  updateFrequency(currentFreq, pwr, correctieOffset);

  Serial.print("Opgestarte frequentie uit EEPROM: ");
  Serial.println(currentFreq, 3);
  Serial.print("Opgestarte power uit EEPROM: ");
  Serial.print(-4+ (pwr * 3));
  Serial.println("dBm");
  
  Serial.print("Opgestarte correctieOffset uit EEPROM: ");
  Serial.println(correctieOffset, 6);

  Serial.println("ADF4351 Tuner Actief");
  Serial.println("Type frequentie in MHz (bijv. f1279.35)");
  Serial.println("Type een nieuwe offset via K (bijv. k-0.0011)");
  Serial.println("Bereik: 35.0 - 4400.0 MHz");
  Serial.println("Afregel dmv C Enter (kanaal wissel) en dan + of - Enter");

  EEPROM.get(10,values);  // Nodig voor de FPGA

  Serial.println("EEPROM waarden na starten:");
  Serial.print("I: ");  Serial.println(values[0]);
  Serial.print("Q: ");  Serial.println(values[1]);
  Serial.print("P: ");  Serial.println(values[2]);
  Serial.print("T: ");  Serial.println(values[3]);
  Serial.print("B: ");  Serial.println(values[4]);
  
  if (values[0] > upperlimit[0] || values[0] < lowerlimit[0]) { values[0] = 0; changed = 1; }
  if (values[1] > upperlimit[1] || values[1] < lowerlimit[1]) { values[1] = 0; changed = 1; }
  if (values[2] > upperlimit[2] || values[2] < lowerlimit[2]) { values[2] = 100; changed = 1; }
  if (values[3] > upperlimit[3] || values[3] < lowerlimit[3]) { values[3] = 0; changed = 1; }
  if (values[4] > upperlimit[4] || values[4] < lowerlimit[4]) { values[4] = 0; changed = 1; }

  if (changed==1)
  {
    EEPROM.put(10, values);
    EEPROM.put(FREQ_EEPROM_ADDR, currentFreq);
    EEPROM.put(50, pwr);
    EEPROM.put(OFFSET_EEPROM_ADDR, correctieOffset);    
    EEPROM.commit(); 
  }
  
  for (i = 0; i<5; i++)
  {
    channel = i;
    toFPGA( channel,  values);
  }
  channel = 0;

  initWiFiAndWebserver();
}

/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
void loop() 
{
  dnsServer.processNextRequest();

  // EEPROM Timer controleren (10 seconden na laatste wijziging)
  if (StartTime > 0 && (millis() - StartTime) > 10000) 
  {
    StartTime = 0;
    EEPROM.put(10, values);
    EEPROM.put(FREQ_EEPROM_ADDR, currentFreq); 
    EEPROM.put(50, pwr);
    EEPROM.put(OFFSET_EEPROM_ADDR, correctieOffset);
    
    if (EEPROM.commit()) 
    {
        Serial.println("Instellingen succesvol opgeslagen in EEPROM!");
    } 
    else 
    {
        Serial.println("Fout: Opslaan mislukt!");
    }
  }


  // En nu de Seriële invoer verwerken dat binnen komt via de compoort
  if (Serial.available() > 0) 
  {
    incomingByte = Serial.read();

    // --- UITZEND FREQUENTIE INSTELLEN (F) ---
    if (incomingByte == 'F' || incomingByte == 'f') 
    {
      input = Serial.readStringUntil('\n'); 
      input.trim();
      
      if (input.length() > 0) 
      {
          currentFreq = input.toFloat();        
          updateFrequency(currentFreq, pwr, correctieOffset);            
      } 
      else 
      {
          Serial.println("Type bijv: f1279.35");
      }
    }

    // --- FREQUENTIE OFFSET INSTELLEN (K) ---
    else if (incomingByte == 'K' || incomingByte == 'k') 
    {
      input = Serial.readStringUntil('\n'); 
      input.trim();
      
      if (input.length() > 0) 
      {
          correctieOffset = input.toFloat(); 
          Serial.print("Nieuwe offset via K: "); 
          Serial.println(correctieOffset, 6); 
          updateFrequency(currentFreq, pwr, correctieOffset); 
          StartTime = millis(); 
      } 
      else 
      {
          Serial.println("Type bijv: k-0.0011");
      }
    }

    // --- OSC ADF POWER INSTELLEN (D) ---
    else if (incomingByte == 'D' || incomingByte == 'd') 
    {
      input = Serial.readStringUntil('\n'); 
      input.trim();
      
      if (input.length() > 0) 
      {
        pwr = input.toInt();       
        if (pwr < 4) 
        {
            Serial.print("Power: "); 
            Serial.print(-4 + (pwr * 3)); 
            Serial.println("dBm");
            updateFrequency(currentFreq, pwr, correctieOffset);
        } 
        else 
        {
            Serial.println("Power index moet 0, 1, 2 of 3 zijn (bijv: d3)");
        }
      }
    }

    // --- KANAAL SELECTIE (I, Q, P, T, B of C voor wissel) ---
    else if (incomingByte == 'I' || incomingByte == 'i') channel = 0;         
    else if (incomingByte == 'Q' || incomingByte == 'q') channel = 1;         
    else if (incomingByte == 'P' || incomingByte == 'p') channel = 2;         
    else if (incomingByte == 'T' || incomingByte == 't') channel = 3;         
    else if (incomingByte == 'B' || incomingByte == 'b') channel = 4;    
    
    else if (incomingByte == 'C' || incomingByte == 'c') 
    { 
      channel++;      
      if (channel >= 6) channel = 0;    // Te ver geteld? Begin weer netjes bij 0!   
    }
    
    // --- WAARDEN VERANDEREN (+ , - of 0) ---
    else if (incomingByte == '+' && values[channel] < upperlimit[channel]) 
    {
        values[channel]++; 
        StartTime = millis(); 
    }
    else if (incomingByte == '-' && values[channel] > lowerlimit[channel]) 
    {
        values[channel]--; 
        StartTime = millis(); 
    }
    else if (incomingByte == '0') 
    {
      StartTime = millis();

      if (channel == 2)       
        values[channel] = 250; // Alleen bij Phase (kanaal 2) wordt het 250        
      else   
        values[channel] = 0;   // Bij alle andere kanalen wordt het gewoon 0 
    }

    // Alleen FPGA-feedback sturen als er GEEN hoofdinstelling (F, D, K) is gewijzigd
    if (incomingByte != 'f' && incomingByte != 'F' && incomingByte != 'd' && incomingByte != 'D' && incomingByte != 'k' && incomingByte != 'K') 
    {
        Serial.print("Channel: "); 
        Serial.print(name[channel]);
        Serial.print(" value: "); 
        Serial.println(values[channel], DEC);
        toFPGA(channel, values);
    }          
  }
  delay(50);
}

// //////////////////////////////////////////////////////////////////////////////////////////////////////////
// void loop() 
// {
//   dnsServer.processNextRequest();

// // 1. EEPROM Timer controleren (10 seconden na laatste wijziging)
//   if (StartTime > 0 && (millis() - StartTime) > 10000)
//   {
//     StartTime = 0;
//     EEPROM.put(10, values);
//     Serial.println("EEPROM updated!");
//     EEPROM.put(FREQ_EEPROM_ADDR, currentFreq); 
//     EEPROM.put(50, pwr);
//     EEPROM.put(OFFSET_EEPROM_ADDR, correctieOffset);
//     Serial.println("EEPROM updated (Values, Frequency, Power & Offset)!");
    
//     if (EEPROM.commit()) 
//     {
//       Serial.println("EEPROM updated (Values & Frequency) succesvol opgeslagen!");      
//     } 
//     else 
//     {
//       Serial.println("Fout: EEPROM commit mislukt!");
//     }
//   }
  
//   if (Serial.available() > 0) 
//   {
//     incomingByte = Serial.read();
//     switch (incomingByte)
//     {
//       case 'F':
//       case 'f':
//         {
//           input = Serial.readStringUntil('\n'); 
//           input.trim(); 

//           if (input.length() > 0) {
//             currentFreq = input.toFloat();        
//             updateFrequency(currentFreq, pwr, correctieOffset);            
//           } else {
//             Serial.println("Type een getal na de 'f' (bijv: f1279.35)");
//           }
//           return; 
//         }
//         break;

//       case 'K':
//       case 'k':
//         {
//           input = Serial.readStringUntil('\n'); 
//           input.trim(); 

//           if (input.length() > 0) {
//             targetFreq = input.toFloat(); 
//             correctieOffset = targetFreq; 
            
//             Serial.print("Gecorrigeerde frequentie-offset ingesteld via K: ");
//             Serial.println(correctieOffset, 6); 
            
//             updateFrequency(currentFreq, pwr, correctieOffset); 
//             StartTime = millis(); 
//           } else {
//             Serial.println("Type een getal na de 'k' (bijv: k-0.0011)");
//           }
//           return; 
//         }
//         break;       
//       case 'D':
//       case 'd':
//         input = Serial.readStringUntil('\n'); 
//         input.trim(); 

//         if (input.length() > 0) {
//           pwr = input.toInt();       
//           if (pwr < 4) {
//               Serial.print("Power: ");
//               Serial.print(-4+ (pwr * 3));
//               Serial.println("dBm");
//               updateFrequency(currentFreq, pwr, correctieOffset);
//             } else {
//               Serial.println("Type een power level index [0..3] (bijv: d3)");
//             }
//         }
//         break;            
//       case 'T':
//       case 't':
//         channel = 3;
//         break;      
//       case 'P':
//       case 'p':
//         channel = 2;
//         break;      
//       case 'I':
//       case 'i':
//         channel = 0;
//         break;      
//       case 'Q':
//       case 'q':
//         channel = 1;
//         break;      
      
//       // CORRECTIE: Weer hersteld naar de vertrouwde 'C' en 'c' voor de FPGA-kanaalwissel!
//       case 'C':
//       case 'c':
//         channel = (channel + 1) % 6; 
//         break;

//       case 'B':
//       case 'b':
//         channel = 4;
//         break;
//       case '+':
//         if (values[channel] < upperlimit[channel]) {
//           values[channel]++;
//           StartTime = millis();
//         }
//         break;
//       case '-':
//         if (values[channel] > lowerlimit[channel]) {
//           values[channel]--;
//           StartTime = millis();
//         }
//         break;
//       case '0':
//         StartTime = millis();
//         if (channel != 2)
//           values[channel] = 0;
//         else
//           values[channel] = 250;
//         break;
//       default:
//         return;
//      }

//     if (incomingByte != 'f' && incomingByte != 'F' && incomingByte != 'd' && incomingByte != 'D' && incomingByte != 'k' && incomingByte != 'K') 
//     {
//       Serial.print("Channel: ");
//       Serial.print(name[channel]);
//       Serial.print(" value: ");
//       Serial.println(values[channel], DEC);
//       toFPGA( channel,  values);
//     }             
//   }
//   delay(50);
// }




































// #include "my_wifi.h" // <--- Helemaal bovenaan toevoegen
// #include <Arduino.h>
// //#include <WebServer.h>
// #include <DNSServer.h>
// //#include <WiFiManager.h> // Wordt nu automatisch herkend dankzij platformio.ini
// #include <EEPROM.h>
// #include <SPI.h>

// #include "adf4351.h"
// #include "toFPGA.h"
// /*
//                               +-------------------+
//                               |      ANTENNE      |
//                               +-------------------+
//                           |X|                       |X|
//                           ---                       ---
//                     EN --- [15]                    [1]  --- D23 (GPIO 23 / VSPI MOSI / DATA)
//             VP (GPIO 36) - [14]       ESP32        [2]  --- D22 (GPIO 22 / I2C SCL)
//             VN (GPIO 39) - [13]                    [3]  --- TX0 (GPIO 1)
//            D34 (GPIO 34) - [12]                    [4]  --- RX0 (GPIO 3)
//            D35 (GPIO 35) - [11]                    [5]  --- D21 (GPIO 21 / I2C SDA)
//            D32 (GPIO 32) - [10]                    [6]  --- D19 (GPIO 19 / VSPI MISO)
//            D33 (GPIO 33) - [9]                     [7]  --- D18 (GPIO 18 / VSPI CLK)
// FPGA_CLK   D25 (GPIO 25) - [8]                     [8]  --- D5  (GPIO 5  / VSPI CS / LE)
// FPGA_LE    D26 (GPIO 26) - [7]                     [9]  --- D17 (GPIO 17 / TX2)
// FPGA_DATA  D27 (GPIO 27) - [6]                     [10] --- D16 (GPIO 16 / RX2)
//            D14 (GPIO 14) - [5]                     [11] --- D4  (GPIO 4) // Schakelaartje naar massa  om de Wifi verbinding te clearen
//            D12 (GPIO 12) - [4]                     [12] --- D2  (GPIO 2  / Ingebouwde LED)
//            D13 (GPIO 13) - [3]                     [13] --- D15 (GPIO 15)
//                      GND - [2]                     [14] --- GND
//                VIN (5V)  - [1]                     [15] --- 3V3 (3.3V Uitgang)
//                           +---------------------------+
//                           |         [USB-C]           |
//                           +---------------------------+
// */

// // GEBRUIK GEEN GPIO 10 (is verbonden met interne Flash op de meeste ESP32's)
// #define LE_PIN 5     // Latch Enable (LE) -> Veranderd naar GPIO 5 (veilige pin)

// // Fysieke SPI pinnen voor de ESP32 (standaard VSPI bus):
// // ----------------------------------------------------------------
// // ADF4351 DATA (pin 3)  <-->  ESP32 GPIO 23 (MOSI)
// // ADF4351 CLK  (pin 2)  <-->  ESP32 GPIO 18 (SCK)
// // ADF4351 LE   (pin 1)  <-->  ESP32 GPIO 5  (SS/CS)
// // SCK=18, MISO=19, MOSI=23, SS=5
// // ----------------------------------------------------------------

// // Bevroren parameters uit jouw optimale "Low Noise" instellingen
// const uint32_t MOD = 300;
// const uint32_t PFD = 30;     // 30 MHz (omdat R-counter = 1)
// const uint32_t DIVIDER = 2;  // Hardware divider in R4 staat op 2

// float currentFreq = 1279.35; // Standaard opstartwaarde
// float correctieOffset = -0.0011;
// #define FREQ_EEPROM_ADDR 40   // Adres voor de frequentie (na de values array)

// // WIJZIGING 1: EEPROM Adres gedefinieerd voor de correctieOffset (4 bytes na pwr op adres 50)
// #define OFFSET_EEPROM_ADDR 52 

// int values[5] = {0,0,100,0,0}; // I, Q, phase, test, balance
// //int upperlimit[5] = {511,511,499,1,500}; // I, Q, phase, test, balance
// int upperlimit[5] = {511,511,1000,1,511}; // I, Q, phase, test, balance
// //int lowerlimit[5] = {-511,-511,0,0,-500}; // I, Q, phase, test, balance
// int lowerlimit[5] = {-511,-511,0,0,-511}; // I, Q, phase, test, balance
// char name[5] = {'I','Q','P','T','B'};
// int channel = 0;

// int incomingByte = 0; // for incoming serial data
// String input;
// uint8_t pwr = 0;
// float targetFreq;

// unsigned long StartTime = 0;
// unsigned long CurrentTime;

// void toFPGA( int channel, int values[]);

// DNSServer dnsServer;

// //////////////////////////////////////////////////////////////////////////////////////////////////////////
// void setup() 
// {
//   int i;
//   int changed = 0;

//   Serial.begin(115200); // open the serial port  
//   WiFi.softAP("DigiWuffum_tuning"); 
//   dnsServer.start(53, "*", WiFi.softAPIP());

//   // NIEUW: Initialiseer de gesimuleerde EEPROM (reserveer 64 bytes)
//   if (!EEPROM.begin(64)) 
//   {
//     Serial.println("Fout: EEPROM initialisatie mislukt!");
//   }

//   //--------------------------------------------------
//   // AANPASSING: Initialiseer de tweede (bitbanging) SPI bus voor de FPGA
//   //--------------------------------------------------
//   pinMode(FPGA_CLK, OUTPUT);
//   pinMode(FPGA_DATA, OUTPUT);
//   pinMode(FPGA_LE, OUTPUT);

//   // Zet de beginstanden veilig (Clock laag, Latch laag/hoog afhankelijk van je FPGA protocol, meestal laag)
//   digitalWrite(FPGA_CLK, LOW);
//   digitalWrite(FPGA_LE, LOW);
//   digitalWrite(FPGA_DATA, LOW);
//   //--------------------------------------------------

//   pinMode(LE_PIN, OUTPUT);
//   digitalWrite(LE_PIN, HIGH);
//   SPI.begin(18, 19, 23, 5); // SCK=18, MISO=19, MOSI=23, SS=5

//   // 1. Haal de opgeslagen frequentie op uit EEPROM
//   EEPROM.get(FREQ_EEPROM_ADDR, currentFreq);
//   if (currentFreq > 4400.0)
//   {
//     currentFreq = 1250.0; // lege eeprom geeft ffffffffff dus > 4400
//     changed = 1;
//   }
//   targetFreq == currentFreq;
//   EEPROM.get(50 , pwr);
//   if (pwr>3)
//   {
//     pwr=0;
//     changed = 1;
//   }
 
//   // WIJZIGING 2: Haal de opgeslagen correctieOffset op uit EEPROM bij opstarten
//   EEPROM.get(OFFSET_EEPROM_ADDR, correctieOffset);
//   // Validatiecheck: als EEPROM leeg is (vloeit over naar NaN of onrealistische waarde), fallback naar -0.0011
//   if (correctieOffset > 1.0 || correctieOffset < -1.0 || isnan(correctieOffset))
//   {
//     correctieOffset = -0.0011;
//     changed = 1;
//   }

//   delay(2000);
//   WriteRegister(0x00580005);  // R5
//   //WriteRegister(0x009F0024);  // R4
//   WriteRegister(0x000004B3);  // R3
//   WriteRegister(0xE0005E42);  // R2   R2 wat moet het worden voor low spur Jouw huidige R2 is : 0x60005E42 De nieuwe R2: 0xE0005E42 (Binary start met 1110...)
//   WriteRegister(0x09008961);  // R1   voor R1: MOD en Phase, nu MET Dithering  Jouw huidige R1: 0x08008961 De nieuwe R1: 0x09008961
//   //WriteRegister(0x002A82B0);   // R0

//   // 4. Stel de opgehaalde frequentie in (schrijft R0)
//   updateFrequency(currentFreq, pwr, correctieOffset);

//   Serial.print("Opgestarte frequentie uit EEPROM: ");
//   Serial.println(currentFreq, 3);
//   Serial.print("Opgestarte power uit EEPROM: ");
//   Serial.print(-4+ (pwr * 3));
//   Serial.println("dBm");
  
//   // WIJZIGING 3: Seriële terugkoppeling van de geladen offset bij opstarten
//   Serial.print("Opgestarte correctieOffset uit EEPROM: ");
//   Serial.println(correctieOffset, 6);

//   Serial.println("ADF4351 Tuner Actief");
//   Serial.println("Type frequetie in MHz (bijv. f1279.3) en druk op Enter:");
//   Serial.println("Bereik: 35.0 - 4400.0 MHz");
//   Serial.println("Afregel dmv T Enter en dan  + is Aan  - is Uit ( 'I','Q','P','T','B' )");

//   EEPROM.get(10,values);  // Nodig voor de FPGA

//   Serial.println("EEPROM waarden na starten:");
//   Serial.print("I: ");
//   Serial.println(values[0]);
//   Serial.print("Q: ");
//   Serial.println(values[1]);
//   Serial.print("P: ");
//   Serial.println(values[2]);
//   Serial.print("T: ");
//   Serial.println(values[3]);
//   Serial.print("B: ");
//   Serial.println(values[4]);
  
//   // ==========================================================================
//   // 6. DE CONTROLE: Check per kanaal of de EEPROM-waarde binnen de limieten valt
//   // ==========================================================================
//   // Controleer Kanaal 0 (I) -> Moet tussen -511 en 511 liggen
//   if (values[0] > upperlimit[0] || values[0] < lowerlimit[0]) 
//   {
//     values[0] = 0; // Reset naar veilig startpunt
//     changed = 1;
//   }
//   // Controleer Kanaal 1 (Q) -> Moet tussen -511 en 511 liggen
//   if (values[1] > upperlimit[1] || values[1] < lowerlimit[1]) 
//   {
//     values[1] = 0; // Reset naar veilig startpunt
//     changed = 1;
//   }
//   // Controleer Kanaal 2 (P / Fase) -> Moet tussen 0 en 1000 liggen
//   if (values[2] > upperlimit[2] || values[2] < lowerlimit[2]) 
//   {
//     values[2] = 100; // Reset naar de standaard Fase van 100
//     changed = 1;
//   }
//   // Controleer Kanaal 3 (T / Test) -> Moet tussen 0 en 1 liggen
//   if (values[3] > upperlimit[3] || values[3] < lowerlimit[3]) 
//   {
//     values[3] = 0; // Reset naar veilig startpunt
//     changed = 1;
//   }
//   // Controleer Kanaal 4 (B / Balans) -> Moet tussen -511 en 511 liggen
//   if (values[4] > upperlimit[4] || values[4] < lowerlimit[4]) 
//   {
//     values[4] = 0; // Reset naar veilig startpunt
//     changed = 1;
//   }


//   if (changed==1)
//   {
//     EEPROM.put(10, values);
//     EEPROM.put(FREQ_EEPROM_ADDR, currentFreq);
//     EEPROM.put(50, pwr);
//     // WIJZIGING 4: Sla de gecorrigeerde fabrieksinstelling op als de eeprom corrupt was
//     EEPROM.put(OFFSET_EEPROM_ADDR, correctieOffset);    
//     EEPROM.commit(); // NIEUW: Zorg dat ook de herstelde waarden direct worden opgeslagen
//   }
  
//   for (i = 0; i<5; i++)
//   {
//     channel = i;
//     toFPGA( channel,  values);
//   }
//   channel = 0;

//   //updateFrequency(435.0);
  
//   initWiFiAndWebserver();
// }







// //////////////////////////////////////////////////////////////////////////////////////////////////////////
// void loop() 
// {
//   dnsServer.processNextRequest();

//   if (StartTime > 0)
//   {
//     CurrentTime = millis();
//     if ((CurrentTime - StartTime) > 10000)  // 10 seconden wachten na laatste wijziging
//     {
//       StartTime = 0;
//       EEPROM.put(10, values);
//       Serial.println("EEPROM updated!");
//       EEPROM.put(FREQ_EEPROM_ADDR, currentFreq); // Sla de frequentie op
//       EEPROM.put(50, pwr);
//       // WIJZIGING 5: Schrijf de actuele correctieOffset naar de EEPROM-buffer vóór de commit
//       EEPROM.put(OFFSET_EEPROM_ADDR, correctieOffset);
//       //Serial.println("EEPROM updated (Values & Frequency)!"); 
//       Serial.println("EEPROM updated (Values, Frequency, Power & Offset)!");

      
//       // NIEUW: Schrijf de gegevens nu écht fysiek weg naar de Flash!
//       if (EEPROM.commit()) 
//       {
//         Serial.println("EEPROM updated (Values & Frequency) succesvol opgeslagen!");      
//       } 
//       else 
//       {
//         Serial.println("Fout: EEPROM commit mislukt!");
//       }
//     }
//   }
//   if (Serial.available() > 0) 
//   {
//     // read the incoming byte:
//     incomingByte = Serial.read();
//     switch (incomingByte)
//     {
//       case 'F':
//       case 'f':
//         {
//           // Lees de rest van de buffer
//           input = Serial.readStringUntil('\n'); 
//           input.trim(); // Verwijder spaties, \r en \n

//           if (input.length() > 0) 
//           {
//             //float targetFreq = input.toFloat()*2;   // Dit is voor de IQ modulator met de osc * 2
//             targetFreq = input.toFloat();       // Dit is gewoon voor direct op freq     
//             updateFrequency(targetFreq, pwr, correctieOffset);            
//           } 
//           else 
//           {
//             Serial.println("Type een getal na de 'f' (bijv: f1279.35)");
//           }
//           return; // Voorkom dat hij doorloopt naar de instellingen
//         }
//         break;
// // EXTACT JOUW LOGICA: Case 'K' / 'k' ingesteld om de correctieOffset te overschrijven
//       case 'K':
//       case 'k':
//         {
//           input = Serial.readStringUntil('\n'); 
//           input.trim(); 

//           if (input.length() > 0) 
//           {
//             targetFreq = input.toFloat(); 
//             // Bereken de werkelijke currentFreq door de correctieOffset toe te passen/te compenseren
//             correctieOffset = targetFreq; // Sla deze op als de nieuwe offset-waarde
            
//             Serial.print("Gecorrigeerde frequentie-offset ingesteld via K: ");
//             Serial.println(correctieOffset, 6); // Gecorrigeerd naar 6 decimalen voor nauwkeurigheid
            
//             updateFrequency(currentFreq, pwr, correctieOffset); 
//             StartTime = millis(); // Start 10s timer om op te slaan   
//           } 
//           else 
//           {
//             Serial.println("Type een getal na de 'k' (bijv: k-0.0011)");
//           }
//           return; 
//         }
//         break;       
//       case 'D':
//       case 'd':
//         // Lees de rest van de buffer
//         input = Serial.readStringUntil('\n'); 
//         input.trim(); // Verwijder spaties, \r en \n

//         if (input.length() > 0) 
//         {
//           pwr = input.toInt();       // Power level 0,1,2 of 3
//           if (pwr < 4)
//             {
//               Serial.print("Power: ");
//               Serial.print(-4+ (pwr * 3));
//               Serial.println("dBm");
//               updateFrequency(currentFreq, pwr, correctieOffset);
//             }
//           else
//             {
//               Serial.println("Type een power level index [0..3] (bijv: d3)");
//             }
//         }

// //        uint32_t r4 = 0x000F0024 | r4_bits[n];
//         break;            
//       case 'T':
//       case 't':
//         channel = 3;
//         break;      
//       case 'P':
//       case 'p':
//         channel = 2;
//         break;      
//       case 'I':
//       case 'i':
//         channel = 0;
//         break;      
//       case 'Q':
//       case 'q':
//         channel = 1;
//         break;      
//       case 'C':
//       case 'c':
//         channel = (channel + 1) % 6;
//         break;
//       case 'B':
//       case 'b':
//         channel = 4;
//         break;
//       case '+':
//         if (values[channel] < upperlimit[channel]) 
//         {
//           values[channel]++;
//           StartTime = millis();;
//         }
//         break;
//       case '-':
//         if (values[channel] > lowerlimit[channel]) 
//         {
//           values[channel]--;
//           StartTime = millis();;
//         }
//         break;
//       case '0':
//         StartTime = millis();
//         if (channel != 2)
//           values[channel] = 0;
//         else
//           values[channel] = 250;
//         break;
//       default:
//         return;
//      }
//     // Feedback voor de I/Q/P/T/B kanalen (niet nodig na frequentie update en power instelling)
//     if (incomingByte != 'f' && incomingByte != 'F' && incomingByte != 'd' && incomingByte != 'D' && incomingByte != 'k' && incomingByte != 'K') 
//     {
//       Serial.print("Channel: ");
//       Serial.print(name[channel]);
//       Serial.print(" value: ");
//       Serial.println(values[channel], DEC);
//       toFPGA( channel,  values);
//     }             
//   }
//   delay(50);
// }