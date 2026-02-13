/*
13.2.2026 MK

Testikoodi yhdistelmälle Seeduino Lorawan, Honeywell IH-PMC-002 ja DHT22
Tässä koodissa pölynmittaustieto on haettu digitaalisen I2C-liitynnän kautta. 
Koodin laadinnassa on käytetty apuna AI:n luomaa IHPMC002-kirjastoa.  
Kytkennässä pitää olla 3,3V/5V logiikkamuunin välissä. 

Huom! 
Mittauksen noutokäskyt (rivi 39) on yhä erilainen kuin datasheetistä voisi päätellä. 
En ymmärrä miksi. 

- toimii kirjastolla "DHT sensor library" by Adafruit 
- koodin lähde: https://arduinogetstarted.com/tutorials/arduino-dht22
*/

#include <Wire.h>
#include "DHT.h"
#define DHT22_PIN 2

//MUUTUJAT
//Pölyanturin I2C-osoite: 0x08
uint8_t comm_addr = 8; 
int returned_bytes = 0;
// taulukko anturin luenta-arvoille 
uint8_t buffer[30];
// laskuri mittauskierroksille
int count = 1;
// Määritellään lämpö/kosteusanturn olio ja muuttujat
DHT dht22(DHT22_PIN, DHT22);
float humidity = 0;
float temperature = 0;

//FUNKTIOT
// Laskee CRC-tarkistuskoodin data-alkioiden [0,1], [3,4]... perusteella
// Pitää olla sama kuin luetut data-alkiot 2, 5, 8, 11
// Koodi napattu datasheetistä
unsigned char Calc_CRC8(unsigned char *data, unsigned char Num);
// Mittaa lämpötilan ja kosteuden 
void measure_temp_rh();

void setup()
{
    Serial.begin(9600);

    // Alustaa kosteus/lämpöanturin
    dht22.begin();

    // Käynnistää pölyanturin measurement moodiin
    Wire.begin();
    Wire.beginTransmission(comm_addr);
    Wire.write(0x00); Wire.write(0x10); Wire.write(0x05); Wire.write(0x00); Wire.write(0xF6);
    Wire.endTransmission();

    delay(1000);
}
 
void loop()
{
    // I2C mittauksen aloituskomento
    Serial.print("\nMittaus nro: "); Serial.println(count++);
    Serial.print("I2C test: ");
    Wire.beginTransmission(comm_addr);
    Wire.write(0x03); Wire.write(0x00);
    Wire.endTransmission();
    delay(1000);

    // Noutaa mittausarvot anturilta
    returned_bytes = Wire.requestFrom(comm_addr, 30);
    Serial.print(returned_bytes);
    Serial.println(" read.");

    // Luetaan anturin tavut 0...30 bufferiin
    for (int i=0;i<30;i++){
        buffer[i] = Wire.read();
    }
    
    // Mitataan lämpötila ja kosteus
    measure_temp_rh();

    // Tulosteet: ks. järjestys data-sheetistä
    // Mittausarvot ovat buffer[0...11], loppu ei käytössä, mutta luettavissa. 
    Serial.println("Bytes 0...29: ");
    for (int i=0;i<30;i++){
        Serial.print(buffer[i]);
        Serial.print(", ");
    } 
    Serial.println();

    Serial.print("PM 1.0: "); Serial.print("byte0 [");Serial.print(buffer[0]);    
    Serial.print("] * 256 + byte1 ["); Serial.print(buffer[1]); Serial.print("]  = ");
    Serial.print(buffer[0]*256+buffer[1]); 
    Serial.print(", CRC: ");Serial.println(Calc_CRC8(&buffer[0], 2));

    Serial.print("PM 2.5: "); Serial.print("byte3 [");Serial.print(buffer[3]);    
    Serial.print("] * 256 + byte4 ["); Serial.print(buffer[4]); Serial.print("]  = ");
    Serial.print(buffer[3]*256+buffer[4]); 
    Serial.print(", CRC: ");Serial.println(Calc_CRC8(&buffer[3], 2));

    Serial.print("PM 4.0: "); Serial.print("byte6 [");Serial.print(buffer[6]);    
    Serial.print("] * 256 + byte7 ["); Serial.print(buffer[7]); Serial.print("]  = ");
    Serial.print(buffer[6]*256+buffer[7]); 
    Serial.print(", CRC: ");Serial.println(Calc_CRC8(&buffer[6], 2));

    Serial.print("PM  10: "); Serial.print("byte9 [");Serial.print(buffer[9]);    
    Serial.print("] * 256 + byte10 ["); Serial.print(buffer[10]); Serial.print("] = ");
    Serial.print(buffer[9]*256+buffer[10]); 
    Serial.print(", CRC: ");Serial.println(Calc_CRC8(&buffer[9], 2));

    Serial.print("\nDHT22 kosteus: "); Serial.print(humidity); Serial.print("%, ");
    Serial.print("lämpötila: "); Serial.print(temperature); Serial.println("C");

    delay (10000);
}

void measure_temp_rh() 
{
    humidity = dht22.readHumidity();
    temperature = dht22.readTemperature();
}

unsigned char Calc_CRC8(unsigned char *data, unsigned char Num) 
{
    unsigned char bit,byte,crc=0xFF;
    for(byte=0; byte<Num; byte++){
        crc^=(data[byte]);
        for(bit=8;bit>0;--bit){
            if(crc&0x80)
                crc=(crc<<1)^0x31;
            else
                crc=(crc<<1);
        }
    }
    return crc;
}