/*
22.2. MK
Testikoodi yhdistelmälle Seeduino Lorawan ja GPS. Ohjelma tulostaa 
GPS-anturin kertoman ajan ja paikan niin usein, kun uusi paikkatieto
on tarjolla. Käytännöässä 1-5s välein, mutta voi olla harvemminkin. 
GPS:n lukemisen ongelma on, että se luetaan sarjaväylästä 
epäsäännöllisenä datajonona, josta sitten parsitaan kasaan. 

Kannattaa ensin tutkia tuolla NMEA-ohjelmalla, että gps-mokkula
ylipäätään löytää signaalin. Siitä näkee mm. satelliittien määrän 
ja muuta infoa. Sitten kun signaali löytyy taivaalta, tämä ohjelma 
tulostaa ihan selkokielisiä arvoja. 

Signaalin löytyminen voi kestää minuutteja. Ja laitteen pitää olla 
esim. ikkunalla, jossa näkee sateliitit, mieluummin ulkona. 
Oman puhelimen voi laittaa viereen ja tsekata sillä, että näkee 
satelliitteja. Puhelimiin saa ladattua erilaisia GPS-datan appeja. 

Ohjelma toimii Arduino IDE:llä, mutta en saanut käntymään
VSCodella. Ei tunnista LoRaWan.h -kirjastoa, vaikka tunnistaa
sen toisissa koodeissa. 

Ohjelma tarvitsee kirjaston TinyGPSplus. 
Ohjelmakoodi, josta tämä on alunperin muokattu:
https://arduinogetstarted.com/tutorials/arduino-gps
*/

#include <Arduino.h>
#include <LoRaWan.h>
#include <TinyGPS++.h>

// Koodissa on käytetty omaa "funktiota" Print() selkeyden vuoksi.
// Tällä siis korvataan SerialUSB.print() -komennot. 
#define Print SerialUSB.print
#define Println SerialUSB.println

// Luodaan gps-olio
TinyGPSPlus gps; 
// Suomen aika
int timezone = 2;
// mittausmäärän laskuri
int counter = 1;
// GPS-data:
float lat_old = 0;
float lon_old = 0;
float lat_new = 0;
float lon_new = 0;
int hours = 0;
int minutes = 0;
int seconds = 0;

// GPS-datan mittausfunktio
void measure_gps();
// Tulostusfunktio
void data_print();


void setup() 
{
    SerialUSB.begin(9600);
    // Avataan GPS:n sarjaportti
    Serial2.begin(9600);  
    randomSeed(analogRead(0));
}


void loop() 
{
    measure_gps();
    if (lat_old != lat_new || lon_old !=lon_new){
        data_print();
        lat_old = lat_new;
        lon_old = lon_new;
    }
    // Vaihtelee GPS:n tietojen lukuaikaa 10-30s välillä
    // Ilman delayta lukee niin usein kun voi. 
    //delay(random(10000, 30000));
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

void data_print()
{
    Print("Mittaus nro: ");Println(counter++);
    Print("Lat.: ");Println(lat_new, 6);
    Print("Lon.: ");Println(lon_new, 6);
    Print("Mittausaika: ");
    if (hours<10) Print("0");Print(hours+timezone);Print(":");
    if (minutes<10) Print("0");Print(minutes);Print(":");
    if (seconds<10) Print("0");Println(seconds);Println();        
}
