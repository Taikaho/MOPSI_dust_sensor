/*
Testikoodi yhdistelmälle Seeduino Lorawan ja DFRobot DHT22-moduuli
- DHT22:seen GND, +5V ja pin 5 datalle. 
- toimii kirjastolla "DHT sensor library" by Adafruit 
- Koodi on testattu sekä Arduino IDE:llä että VSCodella. 
- koodin lähde: https://arduinogetstarted.com/tutorials/arduino-dht22
*/

#include "DHT.h"
#define DHT22_PIN 5
// Määrittelee monitoritulostuksen. 
// Koodissa on käytetty omaa "funktiota" Print() selkeyden vuoksi
#define Print SerialUSB.print

DHT dht22(DHT22_PIN, DHT22);

void setup() {
  SerialUSB.begin(9600);
  dht22.begin(); // initialize the DHT22 sensor
}

void loop() {
  // wait a few seconds between measurements.
  delay(5000);

  // read humidity
  float humi  = dht22.readHumidity(false);
  // read temperature as Celsius
  float tempC = dht22.readTemperature(false);

  // check if any reads failed
  if (isnan(humi) || isnan(tempC)) {
    Print("Failed to read from DHT22 sensor!\n");
  } else {
    Print("DHT22# Humidity: ");Print(humi);Print("%");Print("  |  "); 
    Print("Temperature: ");Print(tempC);Print("°C\n");
  }
}
