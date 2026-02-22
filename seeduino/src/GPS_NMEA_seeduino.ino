/*
Testikoodi GPS-satelliittien hakemiseen
22.2.2026 MK 

Tämä ohjelma tulostaa suoraan GPS-sirun tuottamaan NMEA0183-koodia
ja tällä voi tutkia, toimiiko gps-laite ylipäätään. 

NMEA-tuloste on hieman hankalaa tulkittavaa, mutta esim. 
- $GPGSV:n 3. arvo (00...12) kertoo havaittujen satelliien määrän. 
Sen pitää olla vähintää 1, jotta laite saa aikatiedon ja vähintään
4, jotta paikkatiedon. 
- $GPGGA taas kertoo ajan, latitudin, longitudin. Muoto on 
Aika: hhmmss (GMT), Paikka ddmm.mmmm (d=aste, m=kulmaminuutti)

$GPxxx -koodien tulkintaohje
https://aprs.gids.nl/nmea/

Signaalin löytyminen voi kestää minuutteja. Ja laitteen pitää olla 
esim. ikkunalla, jossa näkee sateliitit. Oman puhelimen voi 
laittaa viereen ja tsekata sillä, että näkee satelliitteja. 
Puhelimiin saa ladattua erilaisia GPS-datan appeja. 

Koodi toimii Arduino IDEllä ja VSCodella. 
*/

#include <Arduino.h>
#include <LoRaWan.h>

void setup()
{
    Serial2.begin(9600);
    SerialUSB.begin(9600);
}
 
void loop()
{
    
    SerialUSB.println("\n------");
    while(Serial2.available())
    {
        SerialUSB.write(Serial2.read());
    }
    delay (10000);
}

