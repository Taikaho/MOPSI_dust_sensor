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
/*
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
*/

// Testidata: 21 uniikkia pistettä suoralla viivalla Muhoksen alueen yli (LO→KO)
// Viiva: lat 64.70→64.90, lon 25.70→26.30, askel Δlat=0.01, Δlon=0.03
// Parillinen piste = kosteus >90%, pariton = kosteus <70%
//
// #  lat     lon     aika      pöly  kosteus
//  1 64.7000 25.7000 10:00:00  20    45%
//  2 64.7100 25.7300 10:02:00  22    92%
//  3 64.7200 25.7600 10:04:00  24    50%
//  4 64.7300 25.7900 10:06:00  26    95%
//  5 64.7400 25.8200 10:08:00  28    55%
//  6 64.7500 25.8500 10:10:00  30    98%
//  7 64.7600 25.8800 10:12:00  32    42%
//  8 64.7700 25.9100 10:14:00  34    91%
//  9 64.7800 25.9400 10:16:00  36    60%
// 10 64.7900 25.9700 10:18:00  38    93%
// 11 64.8000 26.0000 10:20:00  40    48%
// 12 64.8100 26.0300 10:22:00  42    96%
// 13 64.8200 26.0600 10:24:00  44    65%
// 14 64.8300 26.0900 10:26:00  46    94%
// 15 64.8400 26.1200 10:28:00  48    52%
// 16 64.8500 26.1500 10:30:00  50    97%
// 17 64.8600 26.1800 10:32:00  48    44%
// 18 64.8700 26.2100 10:34:00  46    99%
// 19 64.8800 26.2400 10:36:00  44    58%
// 20 64.8900 26.2700 10:38:00  42    95%
// 21 64.9000 26.3000 10:40:00  40    63%

// payload1: piste 1 + 5 tyhjää
unsigned char payload1[48] = {0x6F,0x54,0x41,0x6E,0x11,0x94,0x05,0x08,  // piste  1
                              0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
                              0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
                              0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
                              0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
                              0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00};

// payload2: pisteet 2–3 + 4 tyhjää
unsigned char payload2[48] = {0x6F,0x86,0x41,0xB9,0x11,0xA3,0x05,0xB7,  // piste  2
                              0x6F,0xB8,0x42,0x04,0x11,0xB2,0x06,0x0D,  // piste  3
                              0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
                              0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
                              0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
                              0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00};

// payload3: pisteet 4–6 + 3 tyhjää
unsigned char payload3[48] = {0x6F,0xEA,0x42,0x4F,0x11,0xC1,0x06,0xBA,  // piste  4
                              0x70,0x1C,0x42,0x9A,0x11,0xD0,0x07,0x12,  // piste  5
                              0x70,0x4E,0x42,0xE5,0x11,0xDF,0x07,0xBD,  // piste  6
                              0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
                              0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
                              0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00};

// payload4: pisteet 7–10 + 2 tyhjää
unsigned char payload4[48] = {0x70,0x80,0x43,0x30,0x11,0xEE,0x08,0x05,  // piste  7
                              0x70,0xB2,0x43,0x7B,0x11,0xFD,0x08,0xB6,  // piste  8
                              0x70,0xE4,0x43,0xC6,0x12,0x0C,0x09,0x17,  // piste  9
                              0x71,0x16,0x44,0x11,0x12,0x1B,0x09,0xB8,  // piste 10
                              0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
                              0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00};

// payload5: pisteet 11–15 + 1 tyhjä
unsigned char payload5[48] = {0x71,0x48,0x44,0x5C,0x12,0x2A,0x0A,0x0B,  // piste 11
                              0x71,0x7A,0x44,0xA7,0x12,0x39,0x0A,0xBB,  // piste 12
                              0x71,0xAC,0x44,0xF2,0x12,0x48,0x0B,0x1C,  // piste 13
                              0x71,0xDE,0x45,0x3D,0x12,0x57,0x0B,0xB9,  // piste 14
                              0x72,0x10,0x45,0x88,0x12,0x66,0x0C,0x0F,  // piste 15
                              0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00};

// payload6: pisteet 16–21 (täysi paketti)
unsigned char payload6[48] = {0x72,0x42,0x45,0xD3,0x12,0x75,0x0C,0xBC,  // piste 16
                              0x72,0x74,0x46,0x1E,0x12,0x84,0x0C,0x07,  // piste 17
                              0x72,0xA6,0x46,0x69,0x12,0x93,0x0B,0xBE,  // piste 18
                              0x72,0xD8,0x46,0xB4,0x12,0xA2,0x0B,0x15,  // piste 19
                              0x73,0x0A,0x46,0xFF,0x12,0xB1,0x0A,0xBA,  // piste 20
                              0x73,0x3C,0x47,0x4A,0x12,0xC0,0x0A,0x1A}; // piste 21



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
    unsigned long t = millis();
    while(!SerialUSB && millis() - t < 3000);
    SerialUSB.println("Kaynnistyy!");
    while(true) { delay(1000); }  // TESTI: pysaytetaan taahan

    lora.init();
    //lora.setDeviceReset();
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