/*
12.3.2026 MK

Testiohjelma, jolla mitataan anturien mittausnopeudet 
ja tutkitaan GPS:n hajontaa

Ohjelma mittaa aluksi
- kauanko kestää pölyarvojen luenta Honewell-anturilta
- kauanko kestää GPS-arvojen luenta 
- kauanko kestää kosteusanturin luenta
- kauanko kestää 48 tavun loralähetys
Sitten tulostaa em. tiedot
...
Ja lopuksi siirtyy mittaamaan GPS:n hajontaa

*/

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
#define DHT22_PIN 5

//GLOBAALIT MUUTTUJAT

// HONEYWELL pölyanturi
// pölyanturilta luettujen tavujen lkm
uint8_t returned_bytes = 0;
// Pölyanturin luenta-arvojen taulukko 
uint8_t dustbuf[30];
// DHT22-lämpö/kosteusanturin olio ja muuttujat
DHT dht22(DHT22_PIN, DHT22);
float humidity = 0;
// float temperature = 0;
// GPS-olio ja tallennusmuuttujat
TinyGPSPlus gps; 
float lat_old = 0, lat_new = 0;
float lon_old = 0, lon_new = 0;
uint8_t hours = 0, minutes = 0, seconds = 0;
// laskuri mittauskierroksille
uint8_t count = 1;
// GPS:n hajonnan apumuuttujat
float lat_dif = 0, lon_dif = 0;
float lat_sum = 0, lon_sum = 0;
float lat_max = 0, lon_max = 0;
float dist = 0, dist_sum = 0, dist_max = 0;
// LORAn lähetyspuskuri ja lähetyksen ajastimet
unsigned char payload[48] = {0xFF};
// AJAN MITTAUKSEN muuttujat
unsigned long time_start = 0, time_dust = 0, time_gps = 0;
unsigned long time_lora = 0, time_moist = 0, time_payload = 0;

//FUNKTIOIDEN ESITTELYT
// Pölyarvojen mittaus, sammutus ja käynnistys
void dust_start();
void measure_dust();
// DHT22 - Mittaa lämpötilan ja kosteuden 
void measure_temp_rh();
// GPS-datan mittausfunktio
void measure_gps();
// LoraWanin datapaketin muodostaminen
void create_data();
// LoraWAN-lähetys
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
    lora.setKey("0", "0", ""); 
    while(!lora.setOTAAJoin(JOIN));
    
    // Käynnistetään pölyanturi measurement moodiin
    dust_start();

    delay(5000);

    // Mitataan lukunopeudet vain kerran. 
    // Pölyarvojen mittaus
    Println("Pölynmittaus...");
    time_start = millis();
    measure_dust();
    time_dust = millis() - time_start;
    // Kosteuden mittaus
    Println("Kosteuden mittaus...");
    time_start = millis();
    measure_temp_rh();
    time_moist = millis() - time_start;
    // GPS-arvojen luenta
    Println("GPS luenta...");
    while (lat_new == 0){
        time_start = millis();
        measure_gps();
        time_gps = millis() - time_start;
    }
    // datapaketin muodostus (1 mittaus)
    Println("Datapaketin muodostus...");
    time_start = millis();
    create_data();
    time_payload = millis() - time_start;
    // Lora-lähetyksen mittaus (payload 48 tavua)
    Println("Lora-lähetys...");
    time_start = millis();
    send_lora();
    time_lora = millis() - time_start;

    // Tulostetaan mittausajat
    Print("Pölynmittaus: \t\t");Print(time_dust);Println(" ms");
    Print("Kosteusmittaus: \t");Print(time_moist);Println(" ms");
    Print("GPS-arvot: \t\t");Print(time_gps);Println(" ms");
    Print("Payload (1 tavu): \t");Print(time_payload);Println(" ms");
    Print("Lora-lähetys (48 tavua): \t");Print(time_lora);Println(" ms");

    Println("\nGPS hajonta: ");
    lat_old = lat_new;
    lon_old = lon_new;

    delay(10000);
}
 

void loop()
{
    // Mitataan GPS-anturin arvoa 10s välein
    // ja lasketaan sen arvojen hajontaa
    measure_gps();
    // Lasketaan latitudi-koordinaattien ero metreissä
    lat_dif = abs(lat_old - lat_new)*60*1852; // 1 kulmaminuutti = 1852
    lat_sum += lat_dif;
    if (lat_max < lat_dif)
        lat_max = lat_dif;
    // Lasketaan longitudi-koordinaattien ero metreissä
    lon_dif = abs(lon_old - lon_new)*60*1852*cos(lat_new*PI/180); // 1 kulmaminuutti = 1852
    lon_sum += lon_dif;
    if (lon_max < lon_dif)
        lon_max = lon_dif;
    Print("Mittaus: ");Println(count);

    Print("Latitudi \t");
    Print(lat_old, 7); Print(" "); 
    Print(lat_new, 7); Print("  ero: ");
    Print(abs(lat_old - lat_new), 7); Print("\t");
    Print(lat_dif, 1); Print(" m\t");
    Print("ka: ");Print(lat_sum/count, 1);Print(" m\t");
    Print("max: ");Print(lat_max, 1);Println(" m ");

    Print("Longitudi \t");
    Print(lon_old, 7); Print(" ");
    Print(lon_new, 7); Print("  ero: ");
    Print(abs(lon_old - lon_new), 7); Print("\t");
    Print(lon_dif, 1); Print(" m\t");
    Print("ka: ");Print(lon_sum/count, 1);Print(" m\t");
    Print("max: ");Print(lon_max, 1);Println(" m ");
    
    // Hajonta metreissä
    dist = sqrt(lat_dif*lat_dif + lon_dif*lon_dif);
    dist_sum += dist;
    if (dist_max < dist)
        dist_max = dist;

    Print("Hajonta: ");Print(dist, 1);Print(" m\t");
    Print("ka: ");Print(dist_sum/count, 1);Print(" m\t");
    Print("max: ");Print(dist_max, 1);Println(" m ");

    lat_old = lat_new;
    lon_old = lon_new;
    count++;
    Println();

    delay (5000);
}


void create_data()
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


void send_lora()
{
    //Println();Println("Lähetetään Lora-viestiä!");
    lora.transferPacket(payload, sizeof(payload), 10);
    //Println("Viesti lähetetty!");Println(); 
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
    //temperature = dht22.readTemperature();
}

void dust_start()
{
    // Käynnistetään pölyanturi measurement moodiin
    Wire.beginTransmission(0x08);
    Wire.write(0x00); Wire.write(0x10); Wire.write(0x05); 
        Wire.write(0x00); Wire.write(0xF6);
    Wire.endTransmission();
    delay(10);
}

void measure_dust()
{
    // I2C mittauksen aloituskomento
    Wire.beginTransmission(0x08);
    Wire.write(0x03); Wire.write(0x00);
    Wire.endTransmission();
    // Noudetaan mittausarvot anturilta
    returned_bytes = Wire.requestFrom(0x08, 30);
    // Luetaan anturin tavut 0...11 dustbufiin
    for (uint8_t i=0;i<12;i++){
        dustbuf[i] = Wire.read();
    }
}
