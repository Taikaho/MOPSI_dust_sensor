/*
13.3.2026 MK

Lopullinen sensoriohjelma

*/

// ASETUKSET
bool gps_on = false;
bool lora_on = false;


#include <Arduino.h>
#include <Wire.h>
#include <DHT.h>
#include "LoRaWan.h"
#include <TinyGPS++.h>

// Koodissa on käytetty omaa "funktiota" Print() selkeyden vuoksi.
// Tällä siis korvataan SerialUSB.print() -komennot. 
#define Print SerialUSB.print
#define Println SerialUSB.println

// GLOBAALIT MUUTTUJAT JA FUNKTIOT
// YLEISET
// sekuntilaskuri mittauskierroksille
uint16_t count = 1;

// HONEYWELL pölyanturi
// Pölyanturin käynnistys- ja sammutusfunktiot
void dust_start();
void dust_stop();
// Pölyarvon mittausfunktio: lukee PM10-arvon ja ... 
void dust_measure();
// ... tallentaa sen taulukkooon: 
uint8_t dust_values[10];
// Palauttaa dust_values[10]-taulukon keskiarvon
uint8_t dust_mean();


// DHT22-lämpö/kosteusanturin olio ja muuttujat
// Kytketty pinniin 5
DHT dht22(5, DHT22);
float humidity = 0;
// float temperature = 0;

// GPS-olio ja tallennusmuuttujat
TinyGPSPlus gps; 
float lat_old = 0, lat_new = 0;
float lon_old = 0, lon_new = 0;
uint8_t hours = 0, minutes = 0, seconds = 0;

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


// DHT22 - Mittaa lämpötilan ja kosteuden 
void moist_measure();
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
    delay(5000);
/*    
    // Alustetaan Lora-radio
    lora.init();
    lora.setDeviceReset();
    lora.setAdaptiveDataRate(true);
    lora.setKey("0", "0", "0"); 
    while(!lora.setOTAAJoin(JOIN));
*/    
    // Käynnistetään pölyanturi measurement moodiin
    // Usean käynnistys alussa auttaa asettamaan mittausarvot oikealle tasolle
    Print("Pölyanturi odottaa ..");
    for (int i=0; i<3; i++){
        dust_start();
        Print(".");
        delay(2000);
        dust_stop();
        Print(".");
        delay(2000);
    }
    dust_start();
    Println(" OK!");
/*
    // Odotetaan GPS-yhteyttä
    Print("GPS odottaa ..");
    while (lat_new == 0){
        measure_gps();
        Print(".");
        delay(5000);
    }
    Println("GPS OK!");
    delay(1000);
*/
    // Mittaa 10. ensimmäistä pölyarvoa ja tulostaa ne
    for (int i=0; i<15; i++){
        dust_measure();      
        delay(2000);
    }
    for (int i=0; i<10; i++){
        Print(dust_values[i]);Print(" ");
    }
    Println();
    // lasketaan ja tulostetaan 1. keskiarvo
    int test = dust_mean();
    Print("Pölyarvo_mean: ");Println(test);
}
 
void loop()  // ******************** LOOP **************************
{
    // Loop kestää noin 1 sekunnin. 
    // Pölyarvo luetaan 2 s välein ja tallennetaan 10-paikkaiseen jonoon.
    // Jonossa on siis koko ajan 10 viimeisintä mittausta
    // GPS-arvo luetaan 5 s välein

    if (count%2 == 0){
        dust_measure(); 
        /*
        for (int i=0; i<10; i++){
            Print(dust_values[i]);Print(" ");
        }
        Println();
        */
    }
    if (count%20 == 0){
        Print("****** Pölyarvo_mean: ");Println(dust_mean());
    }
        


    count++;
    delay(1000);

/*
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

    if (count%20 == 0)
        send_lora();
*/ 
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
    uint32_t dust = 10; //dust_buffer[10]; 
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
    bool send_ok = false;
    Println();Println("Lähetetään Lora-viestiä...");
    // lora.transferPacket(payload, sizeof(payload), 10);
    while (send_ok == false){
        time_start = millis();
        send_ok = lora.transferPacketWithConfirmed(payload, sizeof(payload), 5);
        if (send_ok == true)
            Println("Viesti lähetetty!");
        else
            Println("Viestiä ei lähetetty!");
        time_lora = millis() - time_start;
        Print("Lora-lähetys (48 tavua): \t");Print(time_lora);Println(" ms");
    }

    //lora.printBuffer();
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

void moist_measure() 
{
    // Funktio mittaa kosteuden DHT22-anturilta
    humidity = dht22.readHumidity();
    //temperature = dht22.readTemperature();
}

void dust_start()
{
    // Funktio käynnistää pölyanturin measurement moodiin
    Wire.beginTransmission(0x08);
    Wire.write(0x00); Wire.write(0x10); Wire.write(0x05); 
        Wire.write(0x00); Wire.write(0xF6);
    Wire.endTransmission();
    delay(10);
}

void dust_stop()
{
    // Funktio sammuttaa pölyanturin stand by moodiin
    Wire.beginTransmission(0x08);
    Wire.write(0x01); Wire.write(0x04);
    Wire.endTransmission();
    delay(10);
}

void dust_measure()
{
    // Funktio lukee PM10 mittausarvon Honeywell-anturilta ja tallentaa 
    // sen taulukkoon dust_values[10] luuppimaisesti paikkoihin 0...9

    // Mittauskierrosten laskin
    static uint8_t values_count = 0;
    // Pölysensorin arvojen luentataulukko 
    uint8_t dust_buffer[12] = {0};

    // I2C mittauksen aloituskomento
    Wire.beginTransmission(0x08);
    Wire.write(0x03); Wire.write(0x00);
    Wire.endTransmission();
    // Noudetaan mittausarvot anturilta
    Wire.requestFrom(0x08, 12);
    // Luetaan anturin tavut 0...11 dust_bufferiin
    for (uint8_t i=0;i<12;i++){
        dust_buffer[i] = Wire.read();
    }

    // CRC-tarkastus puuttuu

    Print(values_count+1);Print(". pölyarvo: ");Println(dust_buffer[10]);

    // Tallentaan mittausarvon taulukkoon
    dust_values[values_count] = dust_buffer[10];
    // Luuppi, jolla mittausarvoja tallennetaan uusituvasti paikkoihin 0...9
    if (values_count < 9)
        values_count++;
    else
        values_count = 0;
}


uint8_t dust_mean()
{
    // Funktio laskee mittauskeskiarvon dust_values[10]-taulukosta
    // Arvoista poistetaan pienin ja suurin lasketaan 8:n keskiarvo
    uint8_t min = 255, max = 0;
    uint16_t sum = 0;

    for (int i=0; i<10; i++){
        if (dust_values[i]<min)
            min = dust_values[i];
        if (dust_values[i]>max)
            max = dust_values[i];
        sum += dust_values[i];
    }
    /*
    Print("min:\t\t");Println(min);
    Print("max:\t\t");Println(max);
    Print("summa 10:\t");Println(sum);
    sum = sum - min -max;
    Print("summa 8:\t");Println(sum);
    */
    sum = sum - min -max;
    return round(sum/8.0);
}
