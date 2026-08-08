
#ifndef TOFPGA_H
#define TOFPGA_H

#include <Arduino.h>

#define FPGA_DATA 27  // MOSI / DATA
#define FPGA_LE   26  // Latch Enable / CS
#define FPGA_CLK  25  // SCK / Clock


// Functie-declaratie (Handleiding)
void initFPGA();
void toFPGA(int channel, int values[]);


#endif