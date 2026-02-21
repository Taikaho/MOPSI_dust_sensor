/*
13.2.2026 MK - pävitetty 21.2.

Testikoodi yhdistelmälle Seeduino Lorawan, Honeywell IH-PMC-002 ja DHT22
- Pölynmittaustieto on haettu digitaalisen I2C-liitynnän kautta. 
- Koodin laadinnassa on käytetty apuna AI:n luomaa IHPMC002-kirjastoa.  
- Kytkennässä pitää olla 3,3V/5V logiikkamuunin välissä. 
- Koodi on testattu sekä Arduino IDE:llä että VSCodella.
- Toimii kirjastolla "DHT sensor library" by Adafruit 

Koodi mittaa 10 kertaa, sitten menee standby-tilaan ja käynnistyy 6 sek kuluttua,
jolloin mittaussykli alkaa alusta. Kannattaa havainnoida arvoja tämän sammutuksen
ympärillä. Etenkin isot arvot tipahtavat taas normaaleiksi. 

Mittauksen noutokäskyt (rivi 39) on yhä erilainen kuin datasheetistä (3.3.3)
voisi päätellä (). En ymmärrä miksi. 
*/

#include <Arduino.h>
#include <Wire.h>
#include "DHT.h"

// Koodissa on käytetty omaa "funktiota" Print() selkeyden vuoksi.
// Tällä siis korvataan SerialUSB.print() -komennot. 
#define Print SerialUSB.print
#define Println SerialUSB.println
// Kosteusanturin datapinni
// Oli ennen pinni2, mutta muutettu, kun ei toiminyt VSCodella
#define DHT22_PIN 5

//GLOBAALIT MUUTTUJAT
//Pölyanturin I2C-osoite: 0x08
uint8_t comm_addr = 8; 
// pölyanturilta luettujen tavujen lkm
int returned_bytes = 0;
// taulukko pölyanturin luenta-arvoille 
uint8_t dustbuf[30];
// laskuri mittauskierroksille
int count = 1;
// Määritellään lämpö/kosteusanturin olio ja muuttujat
DHT dht22(DHT22_PIN, DHT22);
float humidity = 0;
float temperature = 0;

//FUNKTIOIDEN ESITTELYT
// Serial monitorin tulostus
void serial_print();
// Mittaa lämpötilan ja kosteuden 
void measure_temp_rh();
// Mittaa pölyarvot ja tallentaa ne dustbufiin
void measure_dust();
// Laskee CRC-tarkistuskoodin data-alkioiden [0,1], [3,4]... perusteella
// Pitää olla sama kuin luetut data-alkiot 2, 5, 8, 11
// Koodi napattu datasheetistä
unsigned char Calc_CRC8(unsigned char *data, unsigned char Num);


void setup()
{
    // Alustetaan dataväylät
    SerialUSB.begin(9600);
    dht22.begin();
    Wire.begin();

    // Käynnistetään pölyanturi measurement moodiin
    Wire.beginTransmission(comm_addr);
    Wire.write(0x00); Wire.write(0x10); Wire.write(0x05); Wire.write(0x00); Wire.write(0xF6);
    Wire.endTransmission();

    delay(1000);
}
 

void loop()
{
    // Pölyanturi sammutetaan joka 10. mittauskerta
    if (count == 11){
        // Sammutetaan pölyanturi stand by moodiin
        Print("\nUUDELLEENKÄYNNISTYS ");
        count = 1;
        Wire.beginTransmission(comm_addr);
        Wire.write(0x01); Wire.write(0x04);
        Wire.endTransmission();
        // Hieman visuaalisuutta. :) 
        for (int i=0;i<20;i++){
            Print(".");
            delay(300);
        }
        Println();
        // Käynnistetään pölyanturi measurement moodiin
        Wire.beginTransmission(comm_addr);
        Wire.write(0x00); Wire.write(0x10); Wire.write(0x05); Wire.write(0x00); Wire.write(0xF6);
        Wire.endTransmission();
        delay(10);
        // Mitataan pölyarvot
        measure_dust();
    }
    else {
        // Mitataan pölyarvot
        measure_dust();
    }
    
    // Mitataan lämpötila ja kosteus
    measure_temp_rh();
    // Tulostetaan mittaukset
    serial_print();
    delay (5000);
}


void serial_print()
{
    Print("\nMittaus nro: "); Println(count++);
    Print("I2C: ");Print(returned_bytes);Println(" tavua luettu.");

    // Tulosteet: ks. järjestys data-sheetistä
    // Mittausarvot ovat dustbuf[0...11], loppu ei käytössä, mutta luettavissa. 
    Print("Tavut 0...11: ");
    for (int i=0;i<12;i++){
        Print(dustbuf[i]);Print(", ");
    } 
    Println();Print("Tavut 12...29: ");
    for (int i=12;i<30;i++){
        Print(dustbuf[i]);Print(", ");
    } 
    Println();
    
    // pölynmittausarvot
    Print("PM 1.0: ");Print(dustbuf[0]*256+dustbuf[1]);
    Print("\t(byte0 [");Print(dustbuf[0]);Print("] * 256 + byte1 [");
    Print(dustbuf[1]);Print("])");
    Print("\t\tCRC: ");Println(Calc_CRC8(&dustbuf[0], 2));

    Print("PM 2.5: ");Print(dustbuf[3]*256+dustbuf[4]); 
    Print("\t(byte3 [");Print(dustbuf[3]);Print("] * 256 + byte4 [");
    Print(dustbuf[4]);Print("])");
    Print("\t\tCRC: ");Println(Calc_CRC8(&dustbuf[3], 2));

    Print("PM 4.0: ");Print(dustbuf[6]*256+dustbuf[7]); 
    Print("\t(byte6 [");Print(dustbuf[6]);Print("] * 256 + byte7 [");
    Print(dustbuf[7]);Print("])");
    Print("\t\tCRC: ");Println(Calc_CRC8(&dustbuf[6], 2));

    Print("PM  10: ");Print(dustbuf[9]*256+dustbuf[10]);
    Print("\t(byte9 [");Print(dustbuf[9]);Print("] * 256 + byte10 [");
    Print(dustbuf[10]);Print("])");
    Print("\t\tCRC: ");Println(Calc_CRC8(&dustbuf[9], 2));

    // lämpötila ja kosteus
    Println("DHT22: "); 
    Print("kosteus: ");Print(humidity, 1);Println(" %");
    Print("lämpötila: ");Print(temperature, 1);Println(" °C");
}


void measure_dust()
{
    // I2C mittauksen aloituskomento
    Wire.beginTransmission(comm_addr);
    Wire.write(0x03); Wire.write(0x00);
    Wire.endTransmission();
    // Noudetaan mittausarvot anturilta
    returned_bytes = Wire.requestFrom(comm_addr, 30);
    // Luetaan anturin tavut 0...29 dustbufiin
    for (int i=0;i<30;i++){
        dustbuf[i] = Wire.read();
    }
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
