/*
12.3.2026 MK - päivitetty 24.3.

Testikoodi koko laitteistolle. Koodin vaatii toimiakseen kaikki laitteet. 

Tämä koodi:
1. mittaa pölyn määrän
2. mittaa kosteuden (ja lämpötilan)
3. määrittää gps:n avulla ajan ja paikan
4. Laskee em. tiedoista Loran kautta lähetettävän 8 tavuisen datajonon 
5. Lähettää kyseisen datajonon Netmoreen koodissa määritellyin aikavälein
(Älä lähetä liian usein, koska se 1% duty cycle)

Koodi saattaa aika sjoin hidastella. Syynä on enimmäkseen GPS:n hitaus.
Koodissa ei ole mitään varoituksia, jos se ei toimi. Lisätään niitä vasta
lopulliseen koodiin. Tämä on laitetestausta varten. 

TÄRKEITÄ HUOMATUTUKSIA
HUOM 1! Aseta alle oma appkeysi. Se tulee olla sama kuin Netmoressa

HUOM 2! Aseta seuraava GPS valinta oikein, ennen kokeilemista. 
Jos käytätä laitetta sisllä, GPS ei luultavasti saa signaalia. 

HUOM 3! Lora-lähetys on kytketty pois. Aseta "true", jos haluat että 
Lora lähettää. Aseta myös aika (sekunteina), miten usein. Oletus on 600s/10min. 

HUOM 4! Jos käytät ohjelmaa VSCodella, niin Serial2.xxx pitää vaihtaa muotoon Serial.xxx
Näitä on 3kpl, riveillä: 108, 279 ja 281.
*/

// ASETUKSET - MUUTA TARVITTAESSA
//#define APPKEY 8CF957200007DC018CF957200007DC01
// Aseta käytön mukaan: GPS ei toimi juurikaan sisätiloissa. 
bool gps_yhteys_toimii = true;
bool lora_radio_lahettaa = true;
int loran_lahtysvali = 60;


#include <Arduino.h>
#include <Wire.h>
#include <DHT.h>
#include <LoRaWan.h>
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
// Loran lähetyspuskuri 15 tavua
unsigned char payload[8] = {0};
// Lora-lähtysten ajastin
unsigned long send_time = millis();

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
void create_data_8();
// LoraWAN-lähetys, palauttaa true, jos ok. 
void send_lora();


void setup()
{
    // Alustetaan dataväylät
    SerialUSB.begin(9600);
    Serial2.begin(9600);  
    dht22.begin();
    Wire.begin();

    if (lora_radio_lahettaa == true){
        // Alustetaan Lora-radio
        lora.init();
        lora.setDeviceReset();
        lora.setKey("0", "0", "0"); 
        while(!lora.setOTAAJoin(JOIN));
    }

    // Käynnistetään pölyanturi measurement moodiin
    Wire.beginTransmission(comm_addr);
    Wire.write(0x00); Wire.write(0x10); Wire.write(0x05); 
        Wire.write(0x00); Wire.write(0xF6);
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
    create_data_8();
    
    // Tulostetaan mittaukset vasta kun uusi paikkatieto on päivittinyt.
    // Koodin alusta voi valita toiminnan ilman gps:ää.
    if (gps_yhteys_toimii == true){
        if (lat_old != lat_new || lon_old !=lon_new){
            lat_old = lat_new;
            lon_old = lon_new;
            serial_print();
        }
    } else {
        //serial_print();
    }

    if (lora_radio_lahettaa == true){
        // Lähettää lora-viestin 10 min välein (ks. alun asetukset). 
        if (millis() - send_time > loran_lahtysvali*1000){
            send_lora();
            send_time = millis();
        } 
    }

    delay (7000);
}

void create_data_8()
{
    // Muunnetaan latitude kokonaisluvuksi
    // neljä desimaalia ja vähennetään offset 590000
    uint32_t lat = round(lat_new*10000) - 590000; 
    // Muunnetaan longitude kokonaisluvuksi
    // neljä desimaalia ja vähennetään offset 190000
    uint32_t lon = round(lon_new*10000) - 190000; 
    // Lasketaan aika sekunteina, joka jaetaan kahdella
    uint32_t time = (hours*3600 + minutes*60 + seconds)/2;
    // Haetaan PM10 mittausarvo 0...255
    uint32_t dust = dustbuf[10]; 
    // Muunnetaan kosteus kokonaisluvuksi, joka jaetaan kahdella
    uint32_t moist = round(humidity)/2;

    Println("Tulostetaan lähetettävät arvot:");
    Print(lat);Print("\t");Print(lon);Print("\t");Print(time);Print("\t");
    Print(dust);Print("\t");Print(moist);Println();
    // Sijoitetaan ed. kokonaisluvut "payload"-taulukkooon
    // LoraWan-siirto hyväksyy vain unsigned char -tyypin. 
    // latitudi
	payload[0] = lat >> 9;
	payload[1] = lat >> 1;
	payload[2] = lat << 7;																	
	// Longitudi
	payload[2] = payload[2] | lon >> 10;						
	payload[3] = lon >> 2;						
	payload[4] = lon << 6;										
	// Aika
	payload[4] = payload[4] | time >> 10;
	payload[5] = time >> 2;
	payload[6] = time << 6;											
	// Pöly
	payload[6] = payload[6] | dust >> 2;
	payload[7] = payload[7] | dust << 6;
	// Kosteus
	payload[7] = payload[7] | moist >> 0;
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
    Println("LoRaWanin datajono: (8 tavua, unsigned char):");
    Println("(latitude, longitude, time, dust, moisture)");
    for (int i=0;i<8;i++){
        Print(payload[i]);Print(" ");
    }
    Println();
    Println("Samat hexoina:");
    for (int i=0;i<8;i++){
        Print(payload[i], HEX);Print(" ");
    }
    Println(); 
}

void send_lora()
{
    Println();Println("Lähetetään Lora-viestiä!");
    bool send_ok = false;
    while (send_ok == false){
        send_ok = lora.transferPacketWithConfirmed(payload, 8, 5);
        if (send_ok == true)
            Println("Viesti lähetetty!");
        else
            Println("Viestiä ei lähetetty!");
    }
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
    Println();Print("UUDELLEENKÄYNNISTYS ");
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

// Kopioitu Honeywell-pölyanturin datasheetistä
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
