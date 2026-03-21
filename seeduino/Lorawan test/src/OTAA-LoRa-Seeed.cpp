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

unsigned char data[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 0xA,};
char buffer[256];

int loopcount = 0;

int sentCount;
int ackCount;

unsigned char test_payload[48] = {
  0x71, 0x64, 0x44, 0x35, 0x4F, 0xD2, 0x07, 0x1C,
  0x71, 0x85, 0xC4, 0x5F, 0x10, 0x2C, 0x0A, 0xA3,
  0x72, 0x53, 0x43, 0xEF, 0xD0, 0xB3, 0x04, 0xD5,
  0x71, 0x11, 0x45, 0x90, 0x91, 0x85, 0x0D, 0xEC,
  0x71, 0xAC, 0x44, 0xD9, 0x12, 0x4F, 0x88, 0x60,
  0x70, 0x99, 0x43, 0x94, 0x13, 0x56, 0x0B, 0xE8
};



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
}

    
void loop(void)
{   
    bool result = false;


    if(SerialUSB.available()) {
      SerialUSB.print("--Entering Debug--\n");
      lora.loraDebug();
      SerialUSB.print("--Exit Debug--\n");
    }

    result = lora.transferPacket(test_payload, sizeof(test_payload), 10);   // HEX payload (unconfirmed)
    sentCount++;
    if (!result) SerialUSB.println("Send failure");
    /*
    result = lora.transferPacket("testi");
    result = lora.transferPacketWithConfirmed("testi"); 
    sentCount++;
    */

    if(result)
    {
        short length;
        short rssi;
        
        ackCount++;      
        memset(buffer, 0, 256);
        length = lora.receivePacket(buffer, 256, &rssi);
        
        if(length)
        {
            SerialUSB.print("Length is: ");
            SerialUSB.println(length);
            SerialUSB.print("RSSI is: ");
            SerialUSB.println(rssi);
            SerialUSB.print("Data is: ");
            for(unsigned char i = 0; i < length; i ++)
            {
                SerialUSB.print("0x");
                SerialUSB.print(buffer[i], HEX);
                SerialUSB.print(" ");
            }
            SerialUSB.println();
        }
    }
    else {
      SerialUSB.print("Send failure\n");
    }

    SerialUSB.print("Sent/ack ");
    SerialUSB.print(sentCount);
    SerialUSB.print("/");
    SerialUSB.println(ackCount);
    delay(60000);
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