/*
13.3.2026 MK

Lopullinen sensoriohjelma

*/

// ASETUKSET
bool gps_on = false;
bool lora_on = false;
// Koodissa on käytetty omaa "funktiota" Pr() selkeyden vuoksi.
// Tällä siis korvataan SerialUSB.print() -komennot. 
#define Pr SerialUSB.print
#define Prln SerialUSB.println
#define LED_PIN 13

#define TIMER_INTERRUPT_DEBUG         0
#define _TIMERINTERRUPT_LOGLEVEL_     0
#define USING_TIMER_TCC             true     
#define TIMER_INTERVAL           200

#define ROUND_TIME  200 // 200 ms

#include <Arduino.h>
#include <Wire.h>
#include <DHT.h>
#include <LoRaWan.h>
#include <TinyGPS++.h>
#include "SAMDTimerInterrupt.h"




// GLOBAALIT MUUTTUJAT JA FUNKTIOT
// YLEISET
// sekuntilaskuri mittauskierroksille
uint16_t count = 1;
uint16_t count_lora = 0;

// HONEYWELL-pölyanturi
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
// Ledin vilkunta
void led_timer();
// Init selected SAMD timer
SAMDTimer ITimer(TIMER_TCC);
volatile bool led_on = false;
volatile int led_count = 0;
// 0 = ei vilku, 1 = hidas, 2 = nopea
uint8_t led_speed = 0;

void led_timer(){
    if (led_speed == 1){
        if (led_count >= 5){
            digitalWrite(LED_PIN, led_on);
            led_count = 0;
            led_on = !led_on;
        }
    } 
    else if (led_speed == 2){
        digitalWrite(LED_PIN, led_on);
        led_on = !led_on;
    }
    led_count++;
    //Prln("*** TIMER ***");
}

void setup()
{    
    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, HIGH);

    ITimer.attachInterruptInterval_MS(TIMER_INTERVAL, led_timer);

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
    Pr("Pölyanturi odottaa ..");
    for (int i=0; i<3; i++){
        dust_start();
        Pr(".");
        delay(1000);
        dust_stop();
        Pr(".");
        delay(1000);
    }
    dust_start();
    Prln(" OK!");
/*
    // Odotetaan GPS-yhteyttä
    Pr("GPS odottaa ..");
    while (lat_new == 0){
        measure_gps();
        Pr(".");
        delay(5000);
    }
    Prln("GPS OK!");
    delay(1000);
*/
    // Mittaa 10. ensimmäistä pölyarvoa ja tulostaa ne
    for (int i=0; i<20; i++){
        dust_measure();      
        delay(500);
    }
    for (int i=0; i<10; i++){
        Pr(dust_values[i]);Pr(" ");
    }
    Prln();
    // lasketaan ja tulostetaan 1. keskiarvo
    int test = dust_mean();
    Pr("Pölyarvo_mean: ");Prln(test);

    digitalWrite(LED_PIN, LOW);
    led_speed = 1;
}
 
void loop()  // ******************** LOOP **************************
{
    // Loop kestää noin 1 sekunnin. 
    // Pölyarvo luetaan 2 s välein ja tallennetaan 10-paikkaiseen jonoon.
    // Jonossa on siis koko ajan 10 viimeisintä mittausta
    // GPS-arvo luetaan 5 s välein

    if (count%100 == 0){   // 20 s
        count_lora++;
        Pr("****** Pölyarvo_mean: ");Pr(dust_mean());Pr(" - ");Prln(count_lora);
    }

    if (count%50 == 0){  // 10 s
        Prln("GPS-mittaus");
        if (led_speed == 1)
            led_speed = 2;
        else
            led_speed = 1;
    }

    if (count%10 == 0){  // 2 s
        dust_measure(); 
    }
    if (count_lora > 6){
        Prln("Lora lähettää...");
        led_speed = 0;
        digitalWrite(LED_PIN, HIGH);
        delay(10000);
        Prln("Lähetys ok!");
        led_speed = 1;
        digitalWrite(LED_PIN, LOW);
        count_lora = 0;
    }

    count++;
    delay(200);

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
    while (send_ok == false){
        send_ok = lora.transferPacketWithConfirmed(payload, 48, 5);
        if (send_ok == true)
            Prln("Viesti lähetetty!");
        else
            Prln("Viestiä ei lähetetty!");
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

    Pr(values_count+1);Pr(". pölyarvo: ");Prln(dust_buffer[10]);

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
    sum = sum - min -max;
    return round(sum/8.0);
}



