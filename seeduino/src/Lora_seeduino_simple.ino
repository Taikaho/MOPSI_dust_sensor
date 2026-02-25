/*
Minimaalinen testikoodi Lora-lähetyksille
- lähettää yhden kerran "00FF00FF" viestin 
- Koodi on testattu sekä Arduino IDE:llä että VSCodella. 
- Laita Serial monitori päälle, kirjasto tulostaa tietoja
- koodin lähde ja tarvittava kirjasto:
  https://github.com/toddkrein/OTAA-LoRaWAN-Seeed/tree/master
*/

#include "LoRaWan.h"

// Lähetettävä testikoodi
unsigned char test_payload[] = {0x00, 0xFF, 0x00, 0xFF};
// Lähetysen salausavain 
// Pitää olla sama kuin netmoressa
char appkey[] = "8CF957200007DC018CF957200007DC01";  

void setup(void)
{
    SerialUSB.begin(115200);
    delay (10000);

    SerialUSB.println("Alustetaan Loraa");
    lora.init();
    lora.setDeviceReset();
    lora.setKey("0", "0", appkey); 

    while(!lora.setOTAAJoin(JOIN)){
        SerialUSB.println("Odotetaan yhteyttä Digitaan...");
        delay (2000);
    }

    if (lora.transferPacket(test_payload, sizeof(test_payload), 10)){
        SerialUSB.println("Lähetys onnistui!");
    } else {
        SerialUSB.println("Lähetys epäonnistui!");
    }
}

void loop(void)
{   
    delay(1000);
}
