/*
12.2.2026 MK

Testikoodi yhdistelmälle Seeduino Lorawan ja Honeywell IH-PMC-002
Tässä koodissa pölynmittaustieto on haettu digitaalisen I2C-liitynnän kautta. 
Koodin laadinnassa on käytetty apuna AI:n luomaa IHPMC002-kirjastoa.  
Kytkennässä pitää olla 3,3V/5V logiikkamuunin välissä. 

Huom! 
Mittauksen noutokäskyt (rivi 39) on yhä erilainen kuin datasheetistä voisi päätellä. 
En ymmärrä miksi.  
*/

#include <Wire.h>
#include <Arduino.h>

//Pölyanturin I2C-osoite: 0x08
uint8_t comm_addr = 8; 
int returned_bytes = 0;
// taulukko anturin luenta-arvoille 
uint8_t buffer[30];
// laskuri mittauskierroksille
int count = 1;

// Laskee CRC-tarkistuskoodin data-alkioiden [0,1], [3,4]... perusteella
// Pitää olla sama kuin luetut data-alkiot 2, 5, 8, 11
// Koodi napattu datasheetistä
unsigned char Calc_CRC8(unsigned char *data, unsigned char Num);

void setup()
{
    SerialUSB.begin(9600);
    Wire.begin();

    // Käynnistää pölyanturin measurement moodiin
    Wire.beginTransmission(comm_addr);
    Wire.write(0x00); Wire.write(0x10); Wire.write(0x05); Wire.write(0x00); Wire.write(0xF6);
    Wire.endTransmission();
    delay(1000);
}
 
void loop()
{
    // Mittauksen aloituskomento
    SerialUSB.print("\nI2C test: ");
    Wire.beginTransmission(comm_addr);
    Wire.write(0x03); Wire.write(0x00);
    Wire.endTransmission();
    delay(1000);
    
    // Noutaa mittausarvot anturilta
    returned_bytes = Wire.requestFrom(comm_addr, 30);
    SerialUSB.print(returned_bytes);
    SerialUSB.println(" read.");

    // Luetaan anturin tavut 0...30 bufferiin
    for (int i=0;i<30;i++){
        buffer[i] = Wire.read();
    }
    // Tulosteet: ks. järjestys data-sheetistä
    // Mittausarvot ovat buffer[0...11], loppu ei käytössä, mutta luettavissa. 
    SerialUSB.print("Mittaus nro: "); SerialUSB.println(count++);

    SerialUSB.println("Bytes 0...29: ");
    for (int i=0;i<30;i++){
        SerialUSB.print(buffer[i]);
        SerialUSB.print(", ");
    }
    SerialUSB.println();

    SerialUSB.print("PM 1.0: "); SerialUSB.print("byte0 [");SerialUSB.print(buffer[0]);    
    SerialUSB.print("] * 256 + byte1 ["); SerialUSB.print(buffer[1]); SerialUSB.print("]  = ");
    SerialUSB.print(buffer[0]*256+buffer[1]); 
    SerialUSB.print(", CRC: ");SerialUSB.println(Calc_CRC8(&buffer[0], 2));

    SerialUSB.print("PM 2.5: "); SerialUSB.print("byte3 [");SerialUSB.print(buffer[3]);    
    SerialUSB.print("] * 256 + byte4 ["); SerialUSB.print(buffer[4]); SerialUSB.print("]  = ");
    SerialUSB.print(buffer[3]*256+buffer[4]); 
    SerialUSB.print(", CRC: ");SerialUSB.println(Calc_CRC8(&buffer[3], 2));

    SerialUSB.print("PM 4.0: "); SerialUSB.print("byte6 [");SerialUSB.print(buffer[6]);    
    SerialUSB.print("] * 256 + byte7 ["); SerialUSB.print(buffer[7]); SerialUSB.print("]  = ");
    SerialUSB.print(buffer[6]*256+buffer[7]); 
    SerialUSB.print(", CRC: ");SerialUSB.println(Calc_CRC8(&buffer[6], 2));

    SerialUSB.print("PM  10: "); SerialUSB.print("byte9 [");SerialUSB.print(buffer[9]);    
    SerialUSB.print("] * 256 + byte10 ["); SerialUSB.print(buffer[10]); SerialUSB.print("] = ");
    SerialUSB.print(buffer[9]*256+buffer[10]); 
    SerialUSB.print(", CRC: ");SerialUSB.println(Calc_CRC8(&buffer[9], 2));
    delay (10000);
}

unsigned char Calc_CRC8(unsigned char *data, unsigned char Num)
{
    unsigned char bit,byte,crc=0xFF;
    for(byte=0; byte<Num; byte++)
    {
        crc^=(data[byte]);
        for(bit=8;bit>0;--bit)
        {
            if(crc&0x80)
                crc=(crc<<1)^0x31;
            else
                crc=(crc<<1);
        }
    }
    return crc;
}
