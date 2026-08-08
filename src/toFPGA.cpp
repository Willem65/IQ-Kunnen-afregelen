
#include "toFPGA.h"


void toFPGA( int channel, int values[])
{
  int i;
  int spi_val;

  spi_val = ((channel+1) << 10) + (values[channel] & 0x3FF);

  // Serial.print("SPI VALUE: ");
  // Serial.println(spi_val, HEX);

  digitalWrite(FPGA_CLK, LOW);
  digitalWrite(FPGA_LE, HIGH);

  delay(1);

  int bin = 0b1000000000000;

  for (i=0; i< 13; i++)
  {
    // Serial.print("i: ");
    // Serial.print(13-i, DEC);
    
    if (spi_val & bin)
    {
      // Serial.println(" 1");
      digitalWrite(FPGA_DATA, HIGH);
    }
    else
    {
      // Serial.println(" 0");
      digitalWrite(FPGA_DATA, LOW);
    }
    delay(1);
    digitalWrite(FPGA_CLK, HIGH);
    delay(1);
    digitalWrite(FPGA_CLK, LOW);
    bin /= 2;
  }

  digitalWrite(FPGA_LE, HIGH);
  digitalWrite(FPGA_LE, LOW);
  digitalWrite(FPGA_DATA, LOW);
}


