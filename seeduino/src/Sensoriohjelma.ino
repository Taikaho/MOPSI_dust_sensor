/*
13.3.2026 MK - päivitetty 8.5.

Lopullinen sensoriohjelma. 
Toimii testikäyttöön - alun kysely vielä puuttuu
Testattu vain Arduino IDE:llä
Koodiin on päivitetty: 
- liikematka, joka triggeröi mittauksen 100m
- paikollaanolo 2 min ja 24 min (12*2min) aikaraja (muutetaan 5min/1h lopulliseen) 
- gps:n luentaan laitettu rajaksi noin 1km, jota suurempaa muutosta ei hyväksytä
- Lora-lähetyksen jälkeen ei ole viivettä: tutkitaan mittausten "sahalaitaisuus" erikseen. 

Terminologiaa:
- mittausarvo = yksittäinen pölyanturilta saatu PM10-lukuarvo
- mittaus = 10 mittausarvon keskiarvo + aika + paikkatieto + kosteusarvo
- datapaketti = lähetyspaketti, jossa 6 kpl mittaksia
*/

// ASETUKSET
// Koodissa on käytetty omaa "funktiota" Pr() selkeyden vuoksi.
// Tällä siis korvataan SerialUSB.print() -komennot. 
#define Pr SerialUSB.print
#define Prln SerialUSB.println
// Lediä ohjaavan aikakeskeytyksen asetukset
#define TIMER_INTERRUPT_DEBUG      0
#define _TIMERINTERRUPT_LOGLEVEL_  0
#define USING_TIMER_TCC            true     
// Aikakeskeytyksen taajuus: keskeytys joka 200. millisekunti
#define TIMER_INTERVAL             200

// Ohjelman tarvitsemat kirjastot
#include <Arduino.h>
#include <Wire.h>
#include <DHT.h>
#include <LoRaWan.h>
#include <TinyGPS++.h>
#include <SAMDTimerInterrupt.h>

// GLOBAALIT MUUTTUJAT JA FUNKTIOT
// TESTAUS
bool gps_on = true;
bool lora_on = true;
// Hyviä testiarvoja: Kävely 50-100, fillari 100-200, auto 200-400
const uint8_t GPS_DISTANCE = 100;

// OHJELMALUUPPI
// Ohjelmaluupin viive (100 ms), jolla säädetään mittaustaajuutta
// Kaikki ajastukset ovat tämän kerrannaisia 
const uint8_t LOOP_DELAY = 100;
// Ohjelmaluupin laskuri. Määrää tapahtumien ajankohdat. 
uint32_t loop_count = 1;
// Aika edellisestä mittauksesta (x 100ms)
uint16_t previous_count = 1;
// Paikoillaanoloaika, jonka jälkeen tehdään mittaus ilman siirtymää
// (1 = 100ms, 1200 = 2min, 3000 = 5min)
const uint16_t STILL_LIMIT = 1200;
// Laskee paikalla tehtyjä peräkkäisiä mittauksia
uint8_t sleep_count = 0;
// Aika, jonka kuluttua ei enää mitata paikoillaan
const uint8_t SLEEP_LIMIT = 12;

// LORA + Payload
// lähetyspuskuri 
const uint8_t PAYLOAD_LENGTH = 48;
unsigned char payload[PAYLOAD_LENGTH] = {0};
// Payloadiin tallennettujen pölymittausten määrä (0...6)
uint8_t payload_count = 0;
// Funktio, joka lisää yhden mittauksen payload-puskuriin
void payload_add();
// Funktio, joka tyhjentää payload-puskurin
void payload_clear();
// Funktio, joka alustaa Lora-radion
void lora_start();
// Funktio, joka lähettää datapaketin (payload)
void lora_send();

// HONEYWELL-pölyanturi
// Vektori, johon tallennetaan 6 viim. pölyarvoa
uint8_t dust_values[6];
// Pölyarvojen luennan laskin (0...5)
uint8_t values_count = 0;
// Funktio, joka lukee yhden PM10-arvon ja tallentaa sen vektoriin dust_values[6] 
void dust_measure();
// Funktio, joka palauttaa dust_values[6]-vektorin keskiarvon, eli mittauksen arvon
uint8_t dust_mean();
// Pölyanturin käynnistys- ja sammutusfunktiot
void dust_start();
void dust_stop();
// Funktio, joka tekee CRC-tarkistuksen, että pölyanturilta 
//  luettu arvo on siirtynyt oikein I2C-väylällä. 
unsigned char Calc_CRC8(unsigned char *data, unsigned char Num);

// GPS
// GPS-olio
TinyGPSPlus gps; 
// GPS:n aika- ja paikkatiedon tallennusmuuttujat
uint8_t hours = 0, minutes = 0, seconds = 0;
float lat_old = 0, lat_new = 0;
float lon_old = 0, lon_new = 0;
uint32_t value = 0;
// Funktio, joka lukee GPS-datan
void gps_measure();
// Funktio, joka mittaa onko edellisen ja nykyisen sijainnin välinen 
//  matka > GPS_DISTANCE, eli riittävä uuden mittauksen tekemiseen.
bool if_distance();

// DHT22-lämpö/kosteusanturin olio: kytketty pinniin 5
DHT dht22(5, DHT22);

// LEDin toiminta
// Luo aikakeskeytys-timerin olion
SAMDTimer ITimer(TIMER_TCC);
// Ledin vilkutusfunktio (aikakeskeytysfunktio 200ms välein)
void led_timer();
// LED on kiinteä, kytketty pinniin 13
const uint8_t LED_PIN = 13;
// ledin tilan (on/off)
volatile bool led_on = false;
// Keskeytysten lukumäärä, jonka avulla määrätään vilkkumisen taajuus
volatile int led_count = 0;
// pikavilkun aloitusajankohta 
volatile int led_quick_start = 0;
// pikavilkun kestoaika: asetettu 10 sekuntia = 50 x TIMER_INTERVAL (200ms)
const uint8_t LED_QUICK_TIME = 30;
// LEDin toiminta: 0 = ei vilku, 1 = hidas, 2 = nopea
uint8_t led_speed = 0;

void setup()
{    
    // SETUP
    // Määritellään LEDin asetukset ja aikakeskeytysfuntio
    pinMode(LED_PIN, OUTPUT);
    ITimer.attachInterruptInterval_MS(TIMER_INTERVAL, led_timer);
    
    // Alustetaan dataväylät
    SerialUSB.begin(9600);      
    Serial2.begin(9600);  
    dht22.begin();
    Wire.begin();
    delay(5000);

    // Alustetaan Lora-radio
    if (lora_on){                       // poista if lopullisesta
        lora_start();
    }
 
    // INITIALISOINTI
    Prln("Initialisointi");
    // Käynnistetaan 100% led initialisoinnin ajaksi
    led_speed = 0;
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
    if (gps_on){                       // poista if lopullisesta
        while (lat_new == 0){
            gps_measure();
            Pr("."); delay(5000);
        }
        // Tallennetaan aloituspaikka
        lat_old = lat_new;
        lon_old = lon_new;
    } else Prln("GPS OFF!");            // poista if lopullisesta
    Prln("GPS OK!");
    delay(1000);

    // 1. Pölymittaus
    // Mitataan 10. ensimmäistä pölyn mittausarvoa ja tulostetaan ne - tulostus dust_measure()-funktiossa
    for (int i=0; i<6; i++){
        dust_measure();      
        delay(1000);
    }
    // Päivitetään aloituspaikka
    gps_measure();
    Pr("Aloituspaikka: ");Pr(lat_new, 6);Pr("  lon: ");Prln(lon_new, 6);

    // Lasketaan ja tulostetaan 1. mittaus (keskiarvo)
    Pr("\t");Pr("pölynmittaus: pölyarvojen keskiarvo: ");Prln(dust_mean());
    // Lisätään mittaus datapakettiin

    payload_add();                                                      // Poista? 
    // Tulostetaan datapaketti
    Pr("\t");Pr(payload_count);Pr(". payload: ");
    for (int i=0; i<(payload_count*8); i++){
        Pr(payload[i], HEX);Pr("");
    }
    payload_clear();
    payload_count = 0;
    Prln();
    Prln("Payload cleared!");
    Pr("\tlat: ");Pr(lat_new, 4);Pr("  lon: ");Prln(lon_new, 4);
    // Sammutetaan LED ja asetetaan hidas vilkku
    led_speed = 1;
}

void loop()  // ******************** LOOP **************************
{
    /* Ohjelman toimintalogiikka: 
     * 1. Alussa sensori initialisoi pölyanturin ja odottaa GPS-sijaintitietoa. 
     * -  LED palaa koko ajan
     * 2. Kun laite on mittausvalmis:
     * -  LED vilkkuu hitaasti 
     * -  Pölyarvo luetaan n. 1s välein ja tallennetaan 6-paikkaiseen vektoriin,
     *    jossa on siis koko ajan 6 viimeisintä pölyarvoa.
     * -  GPS-arvo luetaan myös 1s välein. 
     * a) Jos etäisyys edelliseen mittauseen on riittävän suuri, GPS triggeröi mittauksen. 
     * b) Jos GPS-arvo ei muutu (laite paikoillaan) niin ajastin triggeröi mittauksen 5 min välein
     * -  Jos laite on ollut paikoillaan 1 tunnin, niin se ei enää mittaa ajan perusteella, 
     *    vaan odottaa GPS:n triggeröintiä ei liikkeelle lähtöä.   
     * 3. Kun GPS tai aikamääritys triggeröi:
     * -  LED vilkkuu nopeasti 6 sekuntia
     * -  Lasketaan 6 viimeisimmän pölyarvon keskiarvo, suurin ja pienin poistaen
     * -  Tallennetaan mittausaika ja -paikka
     * -  Luetaan ja tallennetaan kosteusarvo
     * -  Muodostetaan em. tiedoista 8 tavun kokoinen mittaus-tieto payloadiin
     * 4. Kun on tehty yhteensä 6 mittausta, aktivoituu Lora-radio:
     * -  LED palaa jatkuvasti
     * a) Payload (6 mittausta) lähetetään Netmoreen
     * -  Nollataan payload
     * -  Laite ei mittaa mitään lähetyksen aikana.
     * b) Jos Payloadin lähetys ei onnistu (3 yritystä), Lora initialisoidaan uudelleen
     * c) Jos uudelleeninitialisointi ei auta, laite restoidaan ja sen toiminta alkaa alusta,  
     *    ja kaikki aiemmat tiedot menetetään.
     * 5. Palataan kohtaan 2, eli laite on mittausvalmis  
    */

    // Mittausluuppi (ajetaan 1s välein)
    if (loop_count%10 == 0){
        // Luetaan uusi pölyarvo - tulostus funktiossa
        dust_measure(); 
        // Luetaan GPS-anturin lukema
        gps_measure();
        // Päätetään tehdäänkö uusi mittaus:
        // - jos etäisyyden muutos edelliseen mittauspaikkaan riittävä
        // - jos paikallaanoloaika on täynnä (5 min / 3000 loop_countia), mutta
        //   ei ole kulunut tuntia paikoillaan (12 mittausta / 12 sleep_countia)
        if(if_distance() || previous_count >= STILL_LIMIT){
            // Nollataan edellinen mittaus
            previous_count = 0;
            // Kasvatetaan sleep_count - if_distance()==true nollaa
            sleep_count++;
            // if (sleep_count == 15)               //debugging
            //    sleep_count = 0;
            // Ei mittaa, jos sleep_count > 10
            Pr("Sleep_count: ");Prln(sleep_count);
            if (sleep_count >= SLEEP_LIMIT)
                goto Break;                         // Poistuu ylemmän if-lauseen koodista
            // Asetetaan nopea vilkku 10s ajaksi
            led_speed = 2;
            // Lisätään uusi mittaus datapaketiiin
            payload_add();
            // Tulostetaan pölynmittaus
            Pr("\t");Pr("pölynmittaus: pölyarvojen keskiarvo: ");Prln(dust_mean());
            // Lasketaan ja tulostetaan datapaketti
            Pr("\t");Pr(payload_count);Pr(". payload: ");
            for (int i=0; i<(payload_count*8); i++){
                Pr(payload[i], HEX);Pr("");
            }
            Prln();
            Pr("\tlat: ");Pr(lat_new, 4);Pr("  lon: ");Prln(lon_new, 4);
            
            // Päätetään lähetetäänkö payload
            // Osio ajetaan, kun 6 mittausta kasassa
            if (payload_count == 6){
                // Asetetaan LED päälle
                led_speed = 0;
                // Sammutetaan pölyanturi
                //Prln("Dust OFF");
                //dust_stop();
                // Lähetetään datapaketti
                Prln("Lora lähettää...");
                if (lora_on)                            // poista if lopullisesta versiosta
                    lora_send();
                else {
                    delay(10000);
                    Prln("Lora fake ok");
                }
                // Nollataan datapaketti ja laskuri
                payload_clear();
                //delay(40000);
                // Käynnistetään pölyanturi
                //Prln("Dust ON");
                //dust_start();
                // Sammutetaan LED ja asetetaan hidas vilkku
                led_speed = 1;
            }
        }
        Break:;
    }
    // Ajastetaan yhden luupin pituus (100 ms)
    delay(LOOP_DELAY);
    loop_count++;
    previous_count++;
}

bool if_distance()
{
    // Funktio mittaa onko laite liikkunut riittävästi
    // Lasketaan matkaerot metreissä
    if (gps_on){                                                        // poista if lopullisesta
        // Määritellään etäisyyden erot metreissä ja lasketaan 
        //  etäisyyden muutos edelliseen mittauspaikkaan
        // 1 aste = 60 minuuttia
        // 1 leveysminuutti (latitudi) = 1852m
        // 1 pituusminuutti (longitudi) = 1852m * leveyspiirin kosini 
        int lat_dif = abs(lat_old - lat_new)*60*1852;
        int lon_dif = abs(lon_old - lon_new)*60*1852*cos(lat_new*PI/180);
        int distance = sqrt(lat_dif*lat_dif + lon_dif*lon_dif);
        //Pr("Latitudi: "); Prln(lat_new, 7); 
        //Pr("Longitudi: "); Prln(lon_new, 7); 
        Pr("\tDistance: "); Pr(distance);Pr("m, previous_count: ");Prln(previous_count);
        Pr("\tlat: ");Pr(lat_new, 8);Pr("  lon: ");Prln(lon_new, 8);
        Pr("\tTime: ");Pr(minutes);Pr(":");Prln(seconds);
        // Jos asetusarvo ylittyy...
        if (distance >= GPS_DISTANCE){ 
            // ...tallennetaan mittauspaikka, johon etäisyyttä verrataan
            lat_old = lat_new;
            lon_old = lon_new;
            sleep_count = 0;
            return true;
        }
        else
            return false;
    } else {                                                               // poista if lopullisesta                                    
        if (loop_count%100 == 0)
            return true;
        else
            return false;
    }
}

void led_timer(){              
    // Timerin toiminta:
    // Tämä funktio ajetan aikakeskeytyksellä joka 200. millisekunti
    // Case 0 = LED päällä, case 1 = hidas vilkku, case 2 = nopea vilkku 6s ajan.
    switch (led_speed){
        case 0:
            // LED palaa jatkuvasti
            if (digitalRead(LED_PIN) == LOW)
                digitalWrite(LED_PIN, HIGH);
            break;
        case 1:
            // Hidas vilkku, vaihtaa ledin tilaa joka sekunti: 5. count (= 5x 200ms)
            if (led_count >= 5){
                digitalWrite(LED_PIN, led_on);
                led_on = !led_on;
                led_count = 0;
            }
            break;
        case 2:
            // Nopea vilkku: Vaihtaa Ledin tilaa joka count, eli 200ms välein
            // Sammutetaan 6s kuluttua -> hidas vilkku
            digitalWrite(LED_PIN, led_on);
            led_on = !led_on;
            led_quick_start++;
            if (led_quick_start >= LED_QUICK_TIME){
                led_speed = 1;
                led_quick_start = 0;
            }
            break;
    }
    led_count++;
}

void lora_start()
{
    // Funktio alustaa Lora-radion. 
    lora.init();
    lora.setDeviceReset();
    lora.setAdaptiveDataRate(true);
    lora.setKey(NULL, NULL, NULL); 
    while(!lora.setOTAAJoin(JOIN));
}

void lora_send()                                                            // Lisää aikakatkaisu ??
{
    // Funktio lähettää datapaketin Lora-radiolla
    // Se odottaa vahvistusta lähetyksen onnistumisesta
    // Lähetyksen timeout on 5 sekuntia
    // Jos 3 yritystä epäonnistuu, Lora initialisoidaan uudelleen
    // Jos 2 initialisointia epäonnistuu, laite buutataan kokonaan
    bool send_ok = false;
    uint8_t send_count = 0;
    while (send_ok == false){
        send_ok = lora.transferPacketWithConfirmed(payload, PAYLOAD_LENGTH, 5);
        if (send_ok == true)
            Prln("Viesti lähetetty!");
        else
            Prln("Viestiä ei lähetetty!");
        send_count++;
        Pr("Lora send count: ");Prln(send_count);

        if (send_count%3 == 0 && send_ok == false){
            Prln("Lora failure - NEW INIT");
            lora_start();
            delay(1000);
        }  
        if (send_count == 10){
            Prln("Lora failure - RESET");
            NVIC_SystemReset();
        } 
    }
}

void payload_add()
{
    // Funktio luo anturiarvoista 8 tavun kokoisen pakatun mittauksen datapakettiin 
    // Toimintalogiikka on selitetty dokumentissa "dataprotokolla"

    // Muunnetaan latitude (float, 4 desimaalia) kokonaisluvuksi ja vähennetään offset 590000
    uint32_t lat = round(lat_new*10000) - 590000; 
    // Muunnetaan longitude (float, 4 desimaalia) kokonaisluvuksi ja vähennetään offset 190000
    uint32_t lon = round(lon_new*10000) - 190000; 
    // Lasketaan aika sekunteina, joka jaetaan kahdella
    uint32_t time = (hours*3600 + minutes*60 + seconds)/2;
    // Haetaan PM10 mittausarvo 0...255
    uint32_t dust = dust_mean();
    // Muunnetaan kosteus kokonaisluvuksi, joka jaetaan kahdella
    uint32_t moist = round(dht22.readHumidity())/2;

    // Pakataan kokonaisluvut payload[48]-taulukkooon
    // step-muuttuja siirtää tallennukseen oikeaan aloitustavuun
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
    // Funktio nollaa payload-lähetyspuskurin ja mittausten laskurin
    for (int i=0;i<48;i++)
        payload[i] = 0;
    payload_count = 0;
}

void gps_measure()
{
    // Funktio noutaa GPS-sirulta aika- ja paikkatiedot
    // Aluksi luetaan arvo, sitten tarkistetaan, ettei muutos ole liian iso (GPS-virhe)
    float lat_get = 0;
    float lon_get = 0;
    // Tutkitaan, onko GPS:n sarjaportissa dataa
    while (Serial2.available() > 0) {
        // Luetaan dataa sarjaportista
        if (gps.encode(Serial2.read())) {
            // Kun paikkatieto on saatu luettua
            if (gps.location.isValid()) {
                lat_get = gps.location.lat();
                lon_get = gps.location.lng();
            } 
            if (gps.time.isValid()) {
                hours = gps.time.hour();
                minutes= gps.time.minute();
                seconds = gps.time.second();
            } 
        }
    }
    // Alussa lat_new = 0, lon_new = 0
    if (lat_new == 0 || lon_new == 0){
        lat_new = lat_get;
        lon_new = lon_get;
    }
    // Myöhemmin tarkistetaan, ettei paikan muutos ole liian suuri (n.1,1km), syynä GPS:n virhe.
    // 0.01° lat = 1,11km, 0.02° lon = 1,11km 60 leveysasteella.
    else if (abs(lat_get-lat_old) < 0.01 && abs(lon_get-lon_old) < 0.02){
        lat_new = lat_get;
        lon_new = lon_get;
    }
}

void dust_start()
{
    // Funktio käynnistää pölyanturin measurement moodiin
    // Hexa-arvot on saatu laitteen datasheetistä
    Wire.beginTransmission(0x08);
    Wire.write(0x00); Wire.write(0x10); Wire.write(0x05); 
        Wire.write(0x00); Wire.write(0xF6);
    Wire.endTransmission();
    delay(10);
}

void dust_stop()
{
    // Funktio sammuttaa pölyanturin stand by moodiin
    // Hexa-arvot on saatu laitteen datasheetistä
    Wire.beginTransmission(0x08);
    Wire.write(0x01); Wire.write(0x04);
    Wire.endTransmission();
    delay(10);
}

void dust_measure()
{
    /* Funktio lukee PM10-mittausarvon Honeywell-anturilta ja tallentaa 
     *  sen taulukkoon dust_values[6]. Tallennus tapahtuu jatkuvana 
     *  luuppina 0,1,...6,0,1,..., jolloin taulukossa on koko ajan 6 
     *  viimeisintä mittausarvoa.
     * PM10-arvo saadaan anturilta kahtena 8-bittisenä lukuarvona seuraavasti: 
     *  PM10 = dust_buffer[9] * 256 + dust_buffer[10]
     * Funktio lukee vain arvoja 0...255. 
     */
    // Pölysensorin arvojen luentavektori
    uint8_t dust_buffer[12] = {0};

    // Haetaan mittausarvo pölyanturilta ja tarkastetaan sen CRC
    // Hexa-arvot on saatu laitteen datasheetistä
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
    // Tarkistetaan, että luenta on virheetön
    } while(Calc_CRC8(&dust_buffer[9], 2) != dust_buffer[11]);

    // Debuggaustulostus - poistetaan
    Pr(values_count+1);Pr(". pölyarvo: ");Prln(dust_buffer[10]);

    // Tallennetaan mittausarvo taulukkoon
    // Jos dust_buffer[9] > 0, eli mittausarvo on > 255, tallennetaan 255, 
    if (dust_buffer[9] > 0)
        dust_values[values_count] = 255;
    else
        dust_values[values_count] = dust_buffer[10];
    // Luuppi, jolla mittausarvoja tallennetaan uusiutuvasti paikkoihin 0...5
    if (values_count < 5)
        values_count++;
    else
        values_count = 0;
}

uint8_t dust_mean()
{
    // Funktio palauttaa mittauskeskiarvon dust_values[6]-taulukosta
    // Arvoista poistetaan pienin ja suurin, ja lasketaan lopun 4:n keskiarvo.
    uint8_t min = 255, max = 0;
    uint16_t sum = 0;
    for (int i=0; i<6; i++){
        if (dust_values[i] < min)
            min = dust_values[i];
        if (dust_values[i] > max)
            max = dust_values[i];
        sum += dust_values[i];
    }
    sum = sum - min - max;
    return round(sum/4.0);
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
