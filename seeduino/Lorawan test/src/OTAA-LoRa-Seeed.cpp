//
//  Based initially on the OTAA-LoRa-Seeed sketch, but I've
//  pretty much gutted it.
//
//  Copywrite (c) 2017  Todd Krein.   All Rights Reserved.
//

#define USE_GPS 1

#include "LoRaWan.h"

#ifdef USE_GPS
//#include "TinyGPS++.h"
//TinyGPSPlus gps;
#endif

// lähetysten väli: 60x viive_ms millisekuntia
#define viive_ms 1000

char buffer[256];

int loopcount = 0;

int sentCount;
int ackCount;

// Loran lähetyspuskurit, á 48 tavua (Seeduino_test_48_fake)
unsigned char payload1[48] = {0x54,0xB0,0x28,0x6E,0x09,0xC4,0x02,0x97,
                              0x54,0xC4,0x28,0x50,0x09,0xC9,0xC2,0x97,
                              0x54,0xD3,0x28,0x32,0x09,0xCF,0xC2,0x97,
                              0x54,0xE7,0x28,0x0A,0x09,0xD5,0x82,0x97,
                              0x54,0xF6,0x27,0xE2,0x09,0xDB,0x82,0x97,
                              0x54,0xF1,0x27,0xB0,0x09,0xE1,0x42,0x97};

unsigned char payload2[48] = {0x54,0xE7,0x27,0x88,0x09,0xE7,0x47,0x9C,
                              0x54,0xCE,0x27,0x65,0x09,0xED,0x07,0x9C,
                              0x54,0xB0,0x27,0x56,0x09,0xF3,0x07,0x9C,
                              0x54,0x88,0x27,0x60,0x09,0xF8,0xC7,0x9C,
                              0x54,0x6F,0x27,0x74,0x09,0xFE,0xC7,0x9C,
                              0x54,0x60,0x27,0x9C,0x0A,0x04,0x87,0x9C};

unsigned char payload3[48] = {0x54,0x5B,0x27,0xBF,0x0A,0x0A,0x91,0xA2,
                              0x54,0x5B,0x27,0xE2,0x0A,0x10,0x51,0xA2,
                              0x54,0x60,0x28,0x05,0x0A,0x16,0x51,0xA2,
                              0x54,0x6A,0x28,0x28,0x0A,0x1C,0x11,0xA2,
                              0x54,0x79,0x28,0x4B,0x0A,0x22,0x11,0xA2,
                              0x54,0x8D,0x28,0x6E,0x0A,0x27,0xD1,0xA2};

unsigned char payload4[48] = {0x54,0x9C,0x28,0x87,0x0A,0x2D,0xE5,0x93,
                              0x54,0xA6,0x28,0x9B,0x0A,0x33,0xA5,0x93,
                              0x54,0xB5,0x28,0xB4,0x0A,0x39,0xA5,0x93,
                              0x54,0xBF,0x28,0xD2,0x0A,0x3F,0x65,0x93,
                              0x54,0xC4,0x28,0xFA,0x0A,0x45,0x65,0x93,
                              0x54,0xC4,0x29,0x1D,0x0A,0x4B,0x25,0x93};

unsigned char payload5[48] = {0x54,0xBA,0x29,0x40,0x0A,0x51,0x39,0xA1,
                              0x54,0xB0,0x29,0x63,0x0A,0x56,0xF9,0xA1,
                              0x54,0x9C,0x29,0x86,0x0A,0x5C,0xF9,0xA1,
                              0x54,0x7E,0x29,0x9F,0x0A,0x62,0xB9,0xA1,
                              0x54,0x65,0x29,0xA4,0x0A,0x68,0xB9,0xA1,
                              0x54,0x47,0x29,0x95,0x0A,0x6E,0x79,0xA1};

unsigned char payload6[48] = {0x54,0x38,0x29,0x77,0x0A,0x74,0x42,0x9B,
                              0x54,0x38,0x29,0x4A,0x0A,0x7A,0x02,0x9B,
                              0x54,0x3D,0x29,0x18,0x0A,0x80,0x02,0x9B,
                              0x54,0x4C,0x28,0xF0,0x0A,0x85,0xC2,0x9B,
                              0x54,0x65,0x28,0xCD,0x0A,0x8B,0xC2,0x9B,
                              0x54,0x83,0x28,0xA5,0x0A,0x91,0x82,0x9B};



void viive();
void send_lora(unsigned char* payload);

void setup(void)
{
    int i;
    char c;
//#ifdef USE_GPS
//    bool locked;
//#endif
    
    SerialUSB.begin(115200);
    while(!SerialUSB);
    
    lora.init();
    lora.setDeviceReset();
/*
#ifdef USE_GPS
    Serial.begin(9600);     // open the GPS
    //locked = false;

    // For S&G, let's get the GPS fix now, before we start running arbitary
    // delays for the LoRa section

    while (!gps.location.isValid()) {
      while (Serial.available() > 0) {
        if (gps.encode(c=Serial.read())) {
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
      else if (millis() > 20000) {
        SerialUSB.println(F("Not able to get a fix in alloted time."));     
        break;
      }
    }
#endif
*/     
    memset(buffer, 0, 256);
    lora.getVersion(buffer, 256, 1);
    SerialUSB.print(buffer); 
    
    memset(buffer, 0, 256);
    lora.getId(buffer, 256, 1);
    SerialUSB.print(buffer);

    lora.setId(NULL, NULL, "70b3d57ed0006fcc");      // set App key, from TTN device overview

    // ???
    lora.setKey("039CBB775BFF1AC59FFFBCA9BC5DEC52",     // NetSKEY
                "9D3F0252CA11CC6920F36DE215748093",     // AppSKEY
                "ce3889feb09fa4b536ee9c41ba863364");    // AppKey
    
    if (lora.setDeviceMode(LWOTAA) == false)               // Over The Air Activation
      SerialUSB.print("Set Mode to OTAA failed.\n");
    else
      SerialUSB.print("OTAA mode set.\n");
      
//    lora.setDeciveMode(LWABP);              // pre-shared keys
    lora.setDataRate(DR0, US915HYBRID);             // This resets all the CH and RXWIN1 values
    lora.setAdaptiveDataRate(true); 

//    lora.getChannel();
//    lora.getReceiveWindowFirst();
      
    lora.setDataRate(DR0, EU868);      // 2.2.7  Second receive window
    lora.setPower(14);

//    lora.getChannel();
//    lora.getReceiveWindowFirst();
    
    SerialUSB.print("Starting OTTA Join.\n");
    loopcount = 0;
    while(true) {
      loopcount++;
      if (lora.setOTAAJoin(JOIN))
        break;
//      lora.getChannel();
//      lora.getReceiveWindowFirst();
    }

    SerialUSB.print("Took ");
    SerialUSB.print(loopcount);
    SerialUSB.println(" tries to join.");

    lora.getChannel();
    lora.getReceiveWindowFirst();

  loopcount = 0;
  sentCount = 0;
  ackCount = 0;

  SerialUSB.println("Lähetetään paketti 1");
  send_lora(payload1);
  viive();

  SerialUSB.println("Lähetetään paketti 2");
  send_lora(payload2);
  viive();

  SerialUSB.println("Lähetetään paketti 3");
  send_lora(payload3);
  viive();

  SerialUSB.println("Lähetetään paketti 4");
  send_lora(payload4);
  viive();

  SerialUSB.println("Lähetetään paketti 5");
  send_lora(payload5);
  viive();

  SerialUSB.println("Lähetetään paketti 6");
  send_lora(payload6);
}


void loop(void)
{
    delay(1000);
}

void send_lora(unsigned char* payload)
{
    bool send_ok = false;
    while (send_ok == false) {
        send_ok = lora.transferPacketWithConfirmed(payload, 48, 10);
        sentCount++;
        if (send_ok == true) {
            ackCount++;
            SerialUSB.println("Viesti lähetetty!");
        } else {
            SerialUSB.println("Viestiä ei lähetetty!");
        }
    }
}

void viive() {
    for (int j = 0; j < 3; j++) {
        for (int i = 0; i < 20; i++) {
            SerialUSB.print(". ");
            delay(viive_ms);
        }
        SerialUSB.println();
    }
}

/*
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
*/  