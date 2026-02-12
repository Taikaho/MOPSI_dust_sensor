/*
12.2.2026 MK

Testikoodi yhdistelmälle Seeduino Lorawan ja Honeywell IH-PMC-002
Tässä koodissa pölynmittaustieto on haettu digitaalisen I2C-liitynnän kautta. 
Kytkennässä pitää olla 3,3V/5V logiikkamuunin välissä. 

*/

#include <Wire.h>

uint8_t comm_addr = 8; //communication address 0x08
uint8_t read_cmd = 17;  //reading command 0x11
int returned_bytes = 0;
int returned_value = 0;

uint8_t buffer[30];
int count = 1;

void setup()
{
    Serial.begin(9600);
    Wire.begin();

    // Käynnistää pölyanturin measurement moodiin
    Wire.beginTransmission(comm_addr);
    Wire.write(0x00); Wire.write(0x10); Wire.write(0x05); Wire.write(0x00); Wire.write(0xF6);
    Wire.endTransmission();
    delay(1000);
}
 
void loop()
{
    // Mittauksen aloituskomento
    Serial.print("\nI2C test: ");
    Wire.beginTransmission(comm_addr);
    Wire.write(0x03); Wire.write(0x00);
    Wire.endTransmission();
    delay(1000);
    
    // Noutaa mittausarvot anturilta
    returned_bytes = Wire.requestFrom(comm_addr, 12);
    Serial.print(returned_bytes);
    Serial.println(" read.");

    // Luetaan anturin tavut 0...11 bufferiin
    for (int i=0;i<12;i++){
        buffer[i] = Wire.read();
    }
    // tulosteet: ks. järjestys data-sheetistä
    Serial.print("Mittaus nro: "); Serial.println(count++);

    Serial.print("PM 1.0: "); Serial.print("byte0 [");Serial.print(buffer[0]);    
    Serial.print("] * 256 + byte1 ["); Serial.print(buffer[1]); Serial.print("] = ");
    Serial.println(buffer[0]*256+buffer[1]); 

    Serial.print("PM 2.5: "); Serial.print("byte3 [");Serial.print(buffer[3]);    
    Serial.print("] * 256 + byte4 ["); Serial.print(buffer[4]); Serial.print("] = ");
    Serial.println(buffer[3]*256+buffer[4]); 

    Serial.print("PM 4.0: "); Serial.print("byte6 [");Serial.print(buffer[6]);    
    Serial.print("] * 256 + byte7 ["); Serial.print(buffer[7]); Serial.print("] = ");
    Serial.println(buffer[6]*256+buffer[7]); 

    Serial.print("PM  10: "); Serial.print("byte9 [");Serial.print(buffer[9]);    
    Serial.print("] * 256 + byte10 ["); Serial.print(buffer[10]); Serial.print("] = ");
    Serial.println(buffer[9]*256+buffer[10]); 

    delay (5000);
}
