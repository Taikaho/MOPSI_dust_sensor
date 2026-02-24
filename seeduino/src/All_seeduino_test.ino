/*
13.2.2026 MK - pävitetty 24.2.

Testikoodi koko laitteistolle. Koodin vaatii toimiakseen kaikki laitteet. 
Alla on muutamia asetuksia asiaan liittyen. 

Tämä koodi:
1. mittaa pölyn määrän
2. mittaa kosteuden (ja lämpötilan)
3. määrittää gps:n avulla ajan ja paikan
4. Laskee em. tiedoista Loran kautta lähetettävän datajonon
5. Lähettää kyseisen datajonon Netmoreen koodissa määritellyin aikavälein
(Älä lähetä liian usein, koska se 1% duty cycle)

Koodi saattaa aika sjoin hidastella. Syynä on enimmäkseen GPS:n hitaus.
Koodissa ei ole mitään varoituksia, jos se ei toimi. Lisätään niitä vasta
lopulliseen koodiin. Tämä on laitetestausta varten. 

TÄRKEITÄ HUOMATUTUKSIA
HUOM1! Lora-lähetys on kytketty pois. Sen saa päälle loop():sta, kun poistaa
ko. kohdan ympäriltä kommentoinnin ja asettaa sinne sopiva lähetysvälin 
millisekunteina

HUOM2! Aseta alle oma appkeysi.

HUOM3! Aseta seuraava GPS valinta oikein, ennen kokeilemista
*/
// Vaihda tähän false, jos GPS ei toimi
bool gps_yhteys_toimii = true;
#define APPKEY 8CF957200007DC018CF957200007DC01


#include <Arduino.h>
#include <Wire.h>
#include <DHT.h>
#include "LoRaWan.h"
#include <TinyGPS++.h>

// Koodissa on käytetty omaa "funktiota" Print() selkeyden vuoksi.
// Tällä siis korvataan SerialUSB.print() -komennot. 
#define Print SerialUSB.print
#define Println SerialUSB.println
// Kosteusanturin datapinni
// Oli ennen pinni2, mutta muutettu, kun ei toiminyt VSCodella
#define DHT22_PIN 5

//GLOBAALIT MUUTTUJAT
// laskuri mittauskierroksille
uint8_t count = 1;
// Loralla lähetettävä datapaketti
String loradata;
//Pölyanturin I2C-osoite: 0x08
uint8_t comm_addr = 8; 
// pölyanturilta luettujen tavujen lkm
uint8_t returned_bytes = 0;
// Pölyanturin luenta-arvojen taulukko 
uint8_t dustbuf[30];
// DHT22-lämpö/kosteusanturin olio ja muuttujat
DHT dht22(DHT22_PIN, DHT22);
float humidity = 0;
float temperature = 0;
// GPS-olio
TinyGPSPlus gps; 
// GPS-datan tallennusmuuttujat:
float lat_old = 0;
float lon_old = 0;
float lat_new = 0;
float lon_new = 0;
uint8_t hours = 0;
uint8_t minutes = 0;
uint8_t seconds = 0;
// Loran lähetyspuskuri
unsigned char payload[15] = {0};
// Union-tietue, jolla kokonaislukujen yksittäiset tavut
// saadaan siirrettylä payloadiin. (create_data-funktio)
union Data {
    uint32_t i;
    unsigned char c[4];
};
// Lora-lähtysten ajastin
unsigned long time_counter = millis();

//FUNKTIOIDEN ESITTELYT
// Serial monitorin tulostus
void serial_print();
// Pölyarvojen mittaus ja tallennus
void measure_dust();
// Laskee CRC-tarkistuskoodin data-alkioiden [0,1], [3,4]... perusteella
// Pitää olla sama kuin luetut data-alkiot 2, 5, 8, 11
// Koodi napattu datasheetistä
unsigned char Calc_CRC8(unsigned char *data, unsigned char Num);
// DHT22 - Mittaa lämpötilan ja kosteuden 
// Pölyanturin sammutus/käynnistys
void dust_boot();
void measure_temp_rh();
// GPS-datan mittausfunktio
void measure_gps();
// Datapaketin muodostaminen
void create_data();
// LoraWAN-lähetys, palauttaa true, jos ok. 
void send_lora();


void setup()
{
    // Alustetaan dataväylät
    SerialUSB.begin(9600);
    Serial2.begin(9600);  
    dht22.begin();
    Wire.begin();

    // Alustetaan Lora-radio
    lora.init();
    lora.setDeviceReset();
    lora.setKey("0", "0", "APPKEY"); 
    while(!lora.setOTAAJoin(JOIN));

    // Käynnistetään pölyanturi measurement moodiin
    Wire.beginTransmission(comm_addr);
    Wire.write(0x00); Wire.write(0x10); Wire.write(0x05); Wire.write(0x00); Wire.write(0xF6);
    Wire.endTransmission();

    delay(3000);
}
 

void loop()
{
    // Pölyarvojen mittaus
    // anturi sammutetaan joka 10. mittauskerta
    if (count == 11){
        dust_boot();
    }
    // Mitataan pölyarvot
    measure_dust();
    
    // DHT22 - lämpötilan ja kosteuden mittaus
    measure_temp_rh();

    // GPS - paikan ja ajan mittaus
    measure_gps();

    // Luodaan Loralla lähetettävä datajono
    create_data();
    
    // Tulostetaan mittaukset vasta kun uusi paikkatieto on päivittinyt.
    // Koodin alusta voi valita toiminnan ilman gps:ää.
    if (gps_yhteys_toimii == true){
        if (lat_old != lat_new || lon_old !=lon_new){
            lat_old = lat_new;
            lon_old = lon_new;
            serial_print();
        }
    } else {
        serial_print();
    }

    /* KYTKE LORA-LÄHETYS PÄÄLLE POISTAMALLA TÄSTÄ KOMMENTOINTI
    // Lähettää loraviestin 10 min välein. 
    if (millis() - time_counter > 600000){
        send_lora();
        time_counter = millis();
    } 
    */ 

    delay (7000);
}

void create_data()
{
    // Lukumuunnokset
    // Muunnetaan lat kokonaisluvuksi
    uint32_t lat_i = round(lat_new*100000); // viisi desimaalia
    // Muunnetaan lon kokonaisluvuksi
    uint32_t lon_i = round(lon_new*100000); // viisi desimaalia
    // Lasketaan aika sekunteina
    uint32_t time = hours*3600 + minutes*60 + seconds;
    // Haetaan PM10 mittausarvo
    uint32_t dust = dustbuf[9]*256+dustbuf[10]; 
    // Muunnetaan kosteus kokonaisluvuksi
    uint32_t moisture = round(humidity);
 
    // Sijoitetaan ed. luvut "payload"-taulukkooon
    // LoraWan-siirto hyväksyy vain unsigned char -tyypin. 
    Data uni;
    // Sijoitetaan latitudi-arvo unionin kokonaislukuun
    // luetaan tämä kokonaisluku char[]:lla payloadiin tavuiksi 0...3
    uni.i = lat_i;
    for (int i=3;i>=0;i--){
        payload[i] = uni.c[3-i];
    }
    // luetaan longitudi-arvo -> payloadiin tavuiksi 4...7
    uni.i = lon_i;
    for (int i=3;i>=0;i--){
        payload[i+4] = uni.c[3-i];
    }
    // luetaan aika -> payloadiin tavuiksi 8...11
    uni.i = time;
    for (int i=3;i>=0;i--){
        payload[i+8] = uni.c[3-i];
    }
    // luetaan pölyarvo -> payloadiin tavuiksi 12...13
    uni.i = dust;
    for (int i=1;i>=0;i--){
        payload[i+12] = uni.c[1-i];
    }
    // luetaan kosteusarvo -> payloadiin tavuksi 14
    uni.i = moisture;
    payload[14] = uni.c[0]; 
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
    for (uint8_t i=12;i<30;i++){
        Print(dustbuf[i]);Print(", ");
    } 
    Println();
    
    // pölynmittausarvot
    Print("- PM 1.0: ");Print(dustbuf[0]*256+dustbuf[1]);
    Print("\t(byte0 [");Print(dustbuf[0]);Print("] * 256 + byte1 [");
    Print(dustbuf[1]);Print("])");
    Print("\t\tCRC: ");Println(Calc_CRC8(&dustbuf[0], 2));

    Print("- PM 2.5: ");Print(dustbuf[3]*256+dustbuf[4]); 
    Print("\t(byte3 [");Print(dustbuf[3]);Print("] * 256 + byte4 [");
    Print(dustbuf[4]);Print("])");
    Print("\t\tCRC: ");Println(Calc_CRC8(&dustbuf[3], 2));

    Print("- PM 4.0: ");Print(dustbuf[6]*256+dustbuf[7]); 
    Print("\t(byte6 [");Print(dustbuf[6]);Print("] * 256 + byte7 [");
    Print(dustbuf[7]);Print("])");
    Print("\t\tCRC: ");Println(Calc_CRC8(&dustbuf[6], 2));

    Print("- PM  10: ");Print(dustbuf[9]*256+dustbuf[10]);
    Print("\t(byte9 [");Print(dustbuf[9]);Print("] * 256 + byte10 [");
    Print(dustbuf[10]);Print("])");
    Print("\t\tCRC: ");Println(Calc_CRC8(&dustbuf[9], 2));

    // lämpötila ja kosteus
    Println("DHT22: "); 
    Print("- kosteus: ");Print(humidity, 1);Println(" %");
    Print("- lämpötila: ");Print(temperature, 1);Println(" °C");
    
    // GPS
    Println("GPS:");
    Print("- Lat.: ");Println(lat_new, 6);
    Print("- Lon.: ");Println(lon_new, 6);
    Print("- Mittausaika (GMT): ");
    if (hours<10) Print("0");Print(hours);Print(":");
    if (minutes<10) Print("0");Print(minutes);Print(":");
    if (seconds<10) Print("0");Println(seconds);

    // Lähetettävä datajono
    Println("LoRaWanin datajono: (15 tavua, unsigned char):");
    Println("(latitude (4), longitude (4), time (4), dust (2), moisture(1))");
    for (int i=0;i<15;i++){
        Print(payload[i]);Print(" ");
    }
    Println();
    Println("Samat hexoina:");
    for (int i=0;i<15;i++){
        Print(payload[i], HEX);Print(" ");
    }
    Println(); 
}

void send_lora()
{
    Println();Println("Lähetetään viestiä!");
    lora.transferPacket(payload, sizeof(payload), 10);
    Println("Viesti lähetetty!");Println(); 
}

void measure_gps()
{
    // Tutkitaan, onko GPS:n sarjaportissa dataa
    while (Serial2.available() > 0) {
        // Luetaan dataa sarjaportista
        if (gps.encode(Serial2.read())) {
            // Kun paikkatieto on saatu luettua
            if (gps.location.isValid()) {
                lat_new = gps.location.lat();
                lon_new = gps.location.lng();
            } 
            if (gps.time.isValid()) {
                hours = gps.time.hour();
                minutes= gps.time.minute();
                seconds = gps.time.second();
            } 
        }
    }
}

void measure_temp_rh() 
{
    humidity = dht22.readHumidity();
    temperature = dht22.readTemperature();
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
    for (uint8_t i=0;i<30;i++){
        dustbuf[i] = Wire.read();
    }
}

void dust_boot()
{
    Print("UUDELLEENKÄYNNISTYS ");
    count = 1;
    // Sammutetaan pölyanturi stand by moodiin
    Wire.beginTransmission(comm_addr);
    Wire.write(0x01); Wire.write(0x04);
    Wire.endTransmission();
    // Hieman visuaalisuutta. :) 
    for (uint8_t i=0;i<20;i++){
        Print(".");
        delay(300);
    }
    Println();
    // Käynnistetään pölyanturi measurement moodiin
    Wire.beginTransmission(comm_addr);
    Wire.write(0x00); Wire.write(0x10); Wire.write(0x05); 
        Wire.write(0x00); Wire.write(0xF6);
    Wire.endTransmission();
    delay(10);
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
