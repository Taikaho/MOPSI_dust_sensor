/*
Testikoodi yhdistelmälle Seeduino Lorawan ja GPS
Koodiosiolla 1 voi kokeilla, että yhteys GPS-moduuliin toimii, 
mutta se pitää kommentoida pois, kun ajaa koodiosiota 2. 

Signaalin löytyminen voi kestää minuutteja. Ja laitteen pitää olla 
esim. ikkunalla, jossa näkee sateliitti. Oman puhelimen voi 
laittaa viereen ja tsekata sillä, että näkee satelliitteja. 
Puhelimiin saa ladattua erilaisia GPS-datan appeja. 

Huom! 
Joku kämmi tässä vielä on, kun tuo GPS-data ei tunnu päivittyvän.... 

Lähde https://wiki.seeedstudio.com/Seeeduino_LoRAWAN/#4-gps-data
*/

/*
// ********* Koodiosio 1 *************

void setup()
{
    Serial2.begin(9600);
    Serial.begin(115200);
}
 
void loop()
{
    
    Serial.println("\n------");
    while(Serial2.available())
    {
        Serial.write(Serial2.read());
    }
    /*while(Serial.available())
    {
        Serial2.write(Serial.read());
    }
    delay (10000);
}
*/


// ********* Koodiosio 2 *************

#define USE_GPS 1
 
#include "LoRaWan.h"
 
#ifdef USE_GPS
#include "TinyGPS++.h"
TinyGPSPlus gps;
#endif
 
void setup(void)
{
 
    char c;
#ifdef USE_GPS
    bool locked;
#endif
 
    SerialUSB.begin(115200);
    while(!SerialUSB);
 
    lora.init();
    lora.setDeviceReset();
 
#ifdef USE_GPS
    Serial2.begin(9600);     // open the GPS
    locked = false;
 
    // For S&G, let's get the GPS fix now, before we start running arbitary
    // delays for the LoRa section
 
    while (!gps.location.isValid()) {
      while (Serial2.available() > 0) {
        if (gps.encode(c=Serial2.read())) {
          displayInfo();
          if (gps.location.isValid()) {
//            locked = true;
            break;
          }
        }
//        SerialUSB.print(c);
      }
 
//      if (locked)
//        break;
 
      if (millis() > 15000 && gps.charsProcessed() < 10)
      {
        SerialUSB.println(F("No GPS detected: check wiring."));
        SerialUSB.println(gps.charsProcessed());
        while(true);
      } 
      else if (millis() > 50000) {
        SerialUSB.println(F("Not able to get a fix in alloted time."));     
        break;
      }
    }
#endif
}
 
void loop(void)
{
displayInfo();
delay(1000);
}
 
void displayInfo()
{
  SerialUSB.print(F("Location: ")); 
  if (gps.location.isValid())
  {
    SerialUSB.print(gps.location.lat(), 6);
    SerialUSB.print(F(","));
    SerialUSB.print(gps.location.lng(), 6);
  }
  else
  {
    SerialUSB.print(F("INVALID"));
  }
 
  SerialUSB.print(F("  Date/Time: "));
  if (gps.date.isValid())
  {
    SerialUSB.print(gps.date.month());
    SerialUSB.print(F("/"));
    SerialUSB.print(gps.date.day());
    SerialUSB.print(F("/"));
    SerialUSB.print(gps.date.year());
  }
  else
  {
    SerialUSB.print(F("INVALID"));
  }
 
  SerialUSB.print(F(" "));
  if (gps.time.isValid())
  {
    if (gps.time.hour() < 10) SerialUSB.print(F("0"));
    SerialUSB.print(gps.time.hour());
    SerialUSB.print(F(":"));
    if (gps.time.minute() < 10) SerialUSB.print(F("0"));
    SerialUSB.print(gps.time.minute());
    SerialUSB.print(F(":"));
    if (gps.time.second() < 10) SerialUSB.print(F("0"));
    SerialUSB.print(gps.time.second());
    SerialUSB.print(F("."));
    if (gps.time.centisecond() < 10) SerialUSB.print(F("0"));
    SerialUSB.print(gps.time.centisecond());
  }
  else
  {
    SerialUSB.print(F("INVALID"));
  }
 
  SerialUSB.println();
}
