/*
Testikoodi yhdistelmälle Seeduino Lorawan ja Honeywell IH-PMC-002
Tässä koodissa pölynmittaustieto on haettu analogisen pwm-liitynnän kautta. 
Mittausarvo on siis pinnin jännitevastavuus asteikolla 0...1023, 
jossa arvo 1023 vastaa 3,3V jännitettä. 
Pölyarvovastaavuus pitää tutkia Honywellin datasheetistä 
Kytkennässä pitää olla 3,3V/5V logiikkamuunin välissä. 
*/

int HWpin = A0;
int value = 0;

void setup()
{
    Serial.begin(9600);
    pinMode(HWpin, INPUT);
}
 
void loop()
{
    value = analogRead(HWpin);
    Serial.print("value arvo: ");
    Serial.print(value);
    Serial.println();
    delay (3000);
}
