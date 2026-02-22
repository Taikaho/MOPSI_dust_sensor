/*
22.2. MK
Testikoodi yhdistelmälle Seeduino Lorawan ja GPS. 

Kannattaa ensin tutkia tuolla NMEA-ohjelmalla, että gps-mokkula
ylipäätään löytää signaalin. Siitä näkee mm. satelliittien määrän 
ja muuta infoa. Sitten kun signaali löytyy taivaalta, tämä ohjelma 
tulostaa ihan selkokielisiä arvoja. 

Signaalin löytyminen voi kestää minuutteja. Ja laitteen pitää olla 
esim. ikkunalla, jossa näkee sateliitit, mieluummin ulkona. 
Oman puhelimen voi laittaa viereen ja tsekata sillä, että näkee 
satelliitteja. Puhelimiin saa ladattua erilaisia GPS-datan appeja. 

Ohjelma saattaa tulostaa samaa paikkatietoa muutamaan kertaan, 
mikä johtunee Serial2-portin epäsäännöllisestä päivittymisestä
tai jostain ohjelmakirjaston puskuroinnista, joka ei tyhjene 
lukematta. Tätä ongelmaa pitää vielä tutkia (22.2. MK)

Ohjelma toimii Arduino IDE:llä, mutta en saanut käntymään
VSCodella. Ei tunnista LoRaWan.h -kirjastoa, vaikka tunnistaa
sen toisissa koodeissa. 

Ohjelma tarvitsee kirjaston TinyGPSplus. 
Ohjelmakoodi, josta tämä on muokattu:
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

void setup() 
{
    SerialUSB.begin(9600);
    // Avataan GPS:n sarjaportti
    Serial2.begin(9600);  
}

// GPS-datan mittausfunktio
void measure_gps();

void loop() 
{
    measure_gps();
    delay(7000);
}

void measure_gps()
{
// Tutkitaan, onko GPS:n sarjaportti auki
while (Serial2.available() > 0) {
    // Luetaan dataa sarjaportista
    if (gps.encode(Serial2.read())) {
        // Kun paikkatieto on saatu luettua
        if (gps.location.isValid()) {
            //...se tulostetaan
            Print("Mittaus nro: ");Println(counter++);
            Print("Lat: ");Println(gps.location.lat(), 6);
            Print("Lon: ");Println(gps.location.lng(), 6);
        } else {
            Println("Ei paikkatietoa saatavilla");
        }

        Print("Mittausaika: ");
        if (gps.time.isValid()) {
            Print(gps.time.hour()+timezone);Print(":");Print(gps.time.minute());
            Print(":");Println(gps.time.second());Println();
            return;
        } else {
            Println("Ei aikatietoa saatavilla");
        }
        Println();
    }
}

if (millis() > 5000 && gps.charsProcessed() < 10)
    Serial.println(F("No GPS data received: check wiring"));

}
