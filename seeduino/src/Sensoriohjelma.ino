/*
13.3.2026 MK

Lopullinen sensoriohjelma

Terminologiaa
pölyarvo = yksittäinen pölyanturilta saatu lukuarvo
pölymittaus = 10 pölyarvon keskiarvo, joka lähetetään Grafanaan

*/

// ASETUKSET
// Koodissa on käytetty omaa "funktiota" Pr() selkeyden vuoksi.
// Tällä siis korvataan SerialUSB.print() -komennot. 
#define Pr SerialUSB.print
#define Prln SerialUSB.println
#define LED_PIN 13
#define DHT_PIN 5

#define TIMER_INTERRUPT_DEBUG         0
#define _TIMERINTERRUPT_LOGLEVEL_     0
#define USING_TIMER_TCC             true     
#define TIMER_INTERVAL           200

#define GPS_DISTANCE    100

#include <Arduino.h>
#include <Wire.h>
#include <DHT.h>
#include <LoRaWan.h>
#include <TinyGPS++.h>
#include "SAMDTimerInterrupt.h"

// GLOBAALIT MUUTTUJAT JA FUNKTIOT
// YLEISET
// Testauksen muuttujat
bool gps_on = false;
bool lora_on = false;

// laskurit mittauskierroksille
uint16_t count = 1;
uint16_t count_lora = 0;

// LORAn lähetyspuskuri 
unsigned char payload[48] = {0};
// Payloadiin tallennettujen pölymittausten määrä (0...6)
uint8_t payload_count = 0;
// Lisää mittaustiedon payload-puskuriin
void payload_add();
// Tyhjentää payload-puskurin
void payload_clear();

// HONEYWELL-pölyanturi
// Pölyanturin käynnistys- ja sammutusfunktiot
void dust_start();
void dust_stop();
// Pölyarvon mittausfunktio: lukee PM10-arvon ja 
//  tallentaa sen taulukkooon dust_values[10]: 
void dust_measure();
uint8_t dust_values[10];
// Palauttaa dust_values[10]-taulukon keskiarvon;
uint8_t dust_mean();
// CRC-tarkistus, että pölyanturilta luettu arvo on 
//  siirtynyt oikein I2C-väylällä. 
unsigned char Calc_CRC8(unsigned char *data, unsigned char Num);

// GPS
// GPS-olio ja aika- ja paikkatiedon tallennusmuuttujat
TinyGPSPlus gps; 
float lat_old = 0, lat_new = 0;
float lon_old = 0, lon_new = 0;
uint8_t hours = 0, minutes = 0, seconds = 0;
// Mittaa edellisen ja nykyisen sijainnin välisen matkan
bool if_distance();




// AJAN MITTAUKSEN muuttujat
unsigned long time_start = 0, time_dust = 0, time_gps = 0;
unsigned long time_lora = 0, time_moist = 0, time_payload = 0;

// DHT22-lämpö/kosteusanturin olio
DHT dht22(DHT_PIN, DHT22);



//FUNKTIOIDEN ESITTELYT
// GPS-datan mittausfunktio
void measure_gps();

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
    // SETUP
    // Ledin asetukset ja aikakeskeytyksen määritys
    pinMode(LED_PIN, OUTPUT);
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

    // INITIALISOINTI
    Prln("Initialisointi");
    // Käynnistetaan 100% led initialisoinnin ajaksi
    digitalWrite(LED_PIN, HIGH);
    // Käynnistetään pölyanturi measurement moodiin
    // Usea "buuttaus" alussa auttaa asettamaan pölyarvot oikealle tasolle
    Pr("Pölyanturi odottaa ..");
    for (int i=0; i<3; i++){
        dust_start();
        Pr(".");delay(1000);
        dust_stop();
        Pr(".");delay(1000);
    }
    dust_start();
    Prln("Dust OK!");

    // Odotetaan GPS-yhteyttä
    Pr("GPS odottaa ..");
    delay(2000);
    
    if (gps_on){
        while (lat_new == 0){
            measure_gps();
            Pr("."); delay(5000);
        }
        // Tallennetaan aloituspaikka
        lat_old = lat_new;
        lon_old = lon_new;
    } 
    Prln("GPS OK!");
    delay(1000);

    // 1. Pölymittaus
    // Mitataan 10. ensimmäistä pölyarvoa ja tulostetaan ne - debuggausta
    for (int i=0; i<10; i++){
        dust_measure();      
        delay(1000);
    }

    // Lasketaan ja tulostetaan 1. pölymittaus
    // Tulostetaan pölynmittaus
    Pr("\t");Pr("pölynmittaus: pölyarvojen keskiarvo: ");Prln(dust_mean());

    payload_add();
    Pr("\t");Pr(payload_count);Pr(". payload: ");
    for (int i=0; i<(payload_count*8); i++){
        Pr(payload[i], HEX);Pr("");
    }
    Prln();
 
    // Initialisointi valmis
    // Sammutetaan 100% led siirrytään hitaaseen vilkuntaan
    digitalWrite(LED_PIN, LOW);
    led_speed = 1;
}

 
void loop()  // ******************** LOOP **************************
{
    /* Ohjelman toimintalogiikka: 
     * Kun LED palaa yhtenäisesti alussa, sensori initialisoi itseään ja odottaa 
     *  GPS-sijaintitietoa. Kun tämä on valmis, LED vilkkuu hitaasti merkiksi siitä, 
     *  että laite on toimintavalmis ja mittaa pölyn määrää. 
     * Pölyarvo luetaan 2 s välein ja tallennetaan 10-paikkaiseen vektoriin,
     *  jossa on siis koko ajan 10 viimeisintä mittausta.
     * GPS-arvo luetaan myös 2s välein, mutta se triggeröi pölymittauksen 
     *  keskiarvon laskennan ja muun datan tallennuksen matkan perusteella.
     *  Kun GPS triggeröi:
     *  - vilkkuu led nopeasti 10 sekuntia
     *  - lasketaan 10 viimeisimman pölyarvon keskiarvo
     *  - tallennetaan mittausaika ja -paikka
     *  - luetaan kosteusarvo
     *  - muodostetaan em. tiedoista 8 tavun mittainen datapaketti
     * Kun on mitattu yhteensä 6 datapaketti, ne lähetetään Lora-radiolla Netmoreen
     *  ja homma alkaa alusta. 
     *  Lähetyksen ajan LED palaa yhtenäisesti, eikä laite mittaa mitään.  
    */

    // 2s luuppi
    if (count%10 == 0){
        // Luetaan uusi pölyarvo - tulostus funktiossa
        dust_measure(); 
        // GPS-mittaus
        measure_gps();
        // Tarkistaa etäisyyden ja tarvitatessa luo uuden pölymittauksen
        if(if_distance() && count%100 == 0){
            // Tulostetaan pölynmittaus
            Pr("\t");Pr("pölynmittaus: pölyarvojen keskiarvo: ");Prln(dust_mean());
            // Lasketaan ja tulostetaan pölymittaus
            payload_add();
            Pr("\t");Pr(payload_count);Pr(". payload: ");
            for (int i=0; i<(payload_count*8); i++){
                Pr(payload[i], HEX);Pr("");
            }
            Prln();
        }


    }

    if (payload_count == 6){
        Prln("Lora lähettää...");
        led_speed = 0;
        digitalWrite(LED_PIN, HIGH);
        delay(10000);
        Prln("Lähetys ok!");
        led_speed = 1;
        digitalWrite(LED_PIN, LOW);
        payload_clear();
    }

    count++;
    delay(100);

}


void payload_add()
{
    // Luodaan lähetysarvot
    // Muunnetaan latitude kokonaisluvuksi
    // neljä desimaalia ja vähennetään offset 590000
    uint32_t lat = round(lat_new*10000) - 590000; 
    // Muunnetaan longitude kokonaisluvuksi
    // neljä desimaalia ja vähennetään offset 190000
    uint32_t lon = round(lon_new*10000) - 190000; 
    // Lasketaan aika sekunteina, joka jaetaan kahdella
    uint32_t time = (hours*3600 + minutes*60 + seconds)/2;
    // Haetaan PM10 mittausarvo 0...255
    uint32_t dust = dust_mean();
    // Muunnetaan kosteus kokonaisluvuksi, joka jaetaan kahdella
    uint32_t moist = round(dht22.readHumidity())/2;

    // Pakataan kokonaisluvut payload[48]-taulukkooon
    // siirtää tallennukseen oikeaan aloitustavuun
    uint8_t step = payload_count*8;
    // latitudi
	payload[step + 0] = lat >> 9;
	payload[step + 1] = lat >> 1;
	payload[step + 2] = lat << 7;																	
	// Longitudi
	payload[step + 2] = payload[step + 2] | lon >> 10;						
	payload[step + 3] = lon >> 2;						
	payload[step + 4] = lon << 6;										
	// Aika
	payload[step + 4] = payload[step + 4] | time >> 10;
	payload[step + 5] = time >> 2;
	payload[step + 6] = time << 6;											
	// Pöly
	payload[step + 6] = payload[step + 6] | dust >> 2;
	payload[step + 7] = payload[step + 7] | dust << 6;
	// Kosteus
	payload[step + 7] = payload[step + 7] | moist >> 0;
    payload_count++;
}

void payload_clear()
{
    // Funktio nollaa payload-lähetyspuskurin
    for (int i=0;i<48;i++)
        payload[i] = 0;
    payload_count = 0;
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

bool if_distance()
{
    // Funktio mittaa onko laite liikkunut riittävästi
    // Lasketaan matkaerot metreissä

    if (gps_on){
        int lat_dif = abs(lat_old - lat_new)*60*1852;
        int lon_dif = abs(lon_old - lon_new)*60*1852*cos(lat_new*PI/180);
        // Lasketaan ylittyykö vaadittava etäisyyden muutos
        int dist = sqrt(lat_dif*lat_dif + lon_dif*lon_dif);
        Prln(dist); 
        if (dist < 2) //GPS_DISTANCE
            return false;
        else
            return true;
    } else {
        return true;
    }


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
    // Funktio lukee PM10-mittausarvon Honeywell-anturilta ja tallentaa 
    //  sen taulukkoon dust_values[10]. Tallennus tapahtuu jatkuvana 
    //  luuppina 0,1,...9,0,1,..., jolloin taulukossa on koko ajan 10 
    //  viimeisintä mittausarvoa.
    // PM10-arvo saadaan anturilta kahtena 8-bittisenä lukuarvona seuraavasti: 
    //  PM10 = dust_buffer[9] * 256 + dust_buffer[10]
    // Jos dust_buffer[9] > 0, eli mittausarvo on yli 255, tallennetaan 255, 
    //  eli funktio lukee vain arvoja 0...255. 

    // Mittauskierrosten laskin
    static uint8_t values_count = 0;
    // Pölysensorin arvojen luentataulukko 
    uint8_t dust_buffer[12] = {0};

    // Haetaan mittausarvo pölyanturilta ja tarkastetaan sen CRC
    do {
        // I2C-luennan aloituskomento
        Wire.beginTransmission(0x08);
        Wire.write(0x03); Wire.write(0x00);
        Wire.endTransmission();
        // Noudetaan mittausarvot anturilta, 12 tavua
        Wire.requestFrom(0x08, 12);
        // Tallennetaan anturin tavut bufferiin
        for (uint8_t i=0;i<12;i++){
            dust_buffer[i] = Wire.read();
        }
    } while(Calc_CRC8(&dust_buffer[9], 2) != dust_buffer[11]);

    // Debuggaustulostus - poistetaan
    Pr(values_count+1);Pr(". pölyarvo: ");Prln(dust_buffer[10]);

    // Tallentaa mittausarvon taulukkoon
    if (dust_buffer[9] > 0)
        dust_values[values_count] = 255;
    else
        dust_values[values_count] = dust_buffer[10];
    // Luuppi, jolla mittausarvoja tallennetaan uusiutuvasti paikkoihin 0...9
    if (values_count < 9)
        values_count++;
    else
        values_count = 0;
}

uint8_t dust_mean()
{
    // Funktio palauttaa mittauskeskiarvon dust_values[10]-taulukosta
    // Arvoista poistetaan pienin ja suurin, ja lasketaan lopun 8:n keskiarvo.
    uint8_t min = 255, max = 0;
    uint16_t sum = 0;

    for (int i=0; i<10; i++){
        if (dust_values[i] < min)
            min = dust_values[i];
        if (dust_values[i] > max)
            max = dust_values[i];
        sum += dust_values[i];
    }
    sum = sum - min -max;
    return round(sum/8.0);
}

unsigned char Calc_CRC8(unsigned char *data, unsigned char Num) 
{
    // Honeywell-pölyanturin datasiirron tarkistus
    // Kopioitu Honeywell-pölyanturin datasheetistä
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

