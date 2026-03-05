/* 27.2.2026 MK
 * 
 * Tämä ohjelma pakkaa pääohjelman alussa olevat mittausarvot
 * (paikka x2, aika, pöly, kosteus) yhteen "binaarijonoon",
 * joka on "unsigned char" -tyyppiä oleva 8 tavun taulukko. 
 * 
 * Pakkauslogiikka on esitetty tarkemmin dokumentissa dataprotokolla.docx, 
 * joka löytyy Drivestä. 
 * 
 * Tämä on laskennan pelkistetty esitys ilman kommentointeja! 
 * 
 * HUOM! Tulostuksissa on käytetty riveillä 82..86 ei C-standardin mukaista %b 
 * -muotoilua, mikä voi aiheuttaa ongelmia/varoituksia riippuen C-kääntäjästä. 
 * 
 * Esimerkki mittausarvoista
 * latitude = 604524;		//	60.4524 N		
 * longitude = 222781;		//	22.2781 E
 * time_in_sec = 44577;		//	12:22:57 GMT		
 * dust_PM10= 37;			//	37  µm/m³	
 * moisture = 81;			//	81 % RH
*/

#include <stdio.h>
#include <stdint.h>
	
// *************************************************	
//ASETA TÄHÄN MITTAUSARVOT - älä muuta muuta koodia! 
uint32_t latitude = 	604524;			
uint32_t longitude = 	222781;		
uint32_t time_in_sec = 	44577;				
uint32_t dust_pm10 = 	37;				
uint32_t moisture = 	81;	
// *************************************************	
	
	
// Siirrettevä data (LoraWan-payload)							 
unsigned char data[8] = {0};

// Apumuuttujia
uint32_t lat, lon, time, moist, dust;	
uint32_t lat2, lon2, time2, moist2, dust2;	
	
// Apufunktio tulostamaan koko datajono
void print_data(unsigned char *data);

union U {
	int i;
	unsigned char c[4];
} uni;


int main()
{
	// ALKUMUUNNOKSET
	// Muutetaan mittausarvot lähetysmuotoon (ks. dokumentti)
	// Vähennetään latitudista offset: 59,0000º
	lat = latitude - 590000;
	// Vähennetään longitudista offset: 19,0000º
	lon = longitude - 190000;
	// Jaetaan aika kahdella
	time = time_in_sec/2;
	// Siirretään pölymittausrvo sellaisenaan
	dust = dust_pm10;
	// Vähennetään kosteudesta offset: 37%
	if (moisture > 37)
		moist = moisture - 37;
	else
		moist = 0;
		
	// Alkutulostus
	printf("\nTulostetaan lähettävät mittausarvot\n"); 
	printf("latitudi\t%d\n", latitude); 
	printf("longitudi\t%d\n", longitude); 
	printf("time\t\t%d\n", time_in_sec); 
	printf("dust\t\t%d\n", dust_pm10); 
	printf("moisture\t%d\n", moisture);	
	printf("\nData[8] alussa:\t");				
	for (int i = 0; i<8; i++){					 
		printf("%02X ", data[i]);  						
	}
	printf("\n\nTulostetaan mittausten lähetysmuodot\n"); 
	printf("lat\t\t%d\t\t(17b) %017b\n", lat, lat); 
	printf("lon\t\t%d\t\t(17b) %017b\n", lon, lon); 
	printf("time\t\t%d\t\t(16b) %016b\n", time, time); 
	printf("dust\t\t%d\t\t (8b) %08b\n", dust, dust); 
	printf("moist\t\t%d\t\t (6b) %06b\n", moist, moist); 
	
	// TALLENNUS
	// latitudi
	data[0] = lat >> 9;
	data[1] = lat >> 1;
	data[2] = lat << 7;																	
	// Longitudi
	data[2] = data[2] | lon >> 10;						
	data[3] = lon >> 2;						
	data[4] = lon << 6;										
	// Aika
	data[4] = data[4] | time >> 10;
	data[5] = time >> 2;
	data[6] = time << 6;											
	// Pöly
	data[6] = data[6] | dust >> 2;
	data[7] = data[7] | dust << 6;
	// Kosteus
	data[7] = data[7] | moist >> 0;

	// "LÄHETYS"
	printf("\nTähän tulee Lora-lähetys ... \n\n");
	printf("Data[8]:\t");					
	for (int i = 0; i<8; i++){					 
		printf("%02X ", data[i]); 
	}
	printf("\n\n... ja vihdoin Azuressa\n\n");
	
	// PURKU
	// Latitudi
	uni.c[0] = data[3];
	uni.c[1] = data[2];
	uni.c[2] = data[1];
	uni.c[3] = data[0];
	lat2 = (uni.i >> 15) & 0x0001FFFF;			
	// Longitudi
	uni.c[0] = data[4];
	uni.c[1] = data[3];
	uni.c[2] = data[2];
	uni.c[3] = data[1];
	lon2 = (uni.i >> 6) & 0x0001FFFF;															
	// Aika, pöly ja kosteus
	// Näissä kaikissa on sama sijainti: data[4...7]
	uni.c[0] = data[7];
	uni.c[1] = data[6];
	uni.c[2] = data[5];
	uni.c[3] = data[4];
	time2 = uni.i >> 14 & 0x0000FFFF;			
	// Pöly
	dust2 = uni.i >> 6 & 0x000000FF;						
	// Kosteus
	moist2 = uni.i >> 0 & 0x0000003F;			
	
	// LOPPUMUUNNOKSET
	// Muutetaan mittausarvot takaisin alkuperäiseen muotoon
	// Lisätään latitudiin offset: 59,0000º
	lat = lat2 + 590000;
	// Lisätään lonmgitudiin offset: 19,0000º
	lon = lon2 + 190000;
	// Kerrotaan aika kahdella
	time = time2*2;
	// Siirretään pölymittausrvo sellaisenaan
	dust = dust2;
	// Lisätään kosteuteen offset: 37%
	// Arvo 0 indikoi, että kosteus on < 37%, mutta ei tarkemmin tiedossa. 
	if (moist2 == 0)
		moist = 0;
	else
		moist = moist2 + 37;
		
	// Lopputulostus
	printf("Tulostetaan datajonosta puretut ja offset-korjatut arvot\n"); 
	printf("latitudi\t%d\n", lat); 
	printf("longitudi\t%d\n", lon); 
	printf("time\t\t%d\n", time); 
	printf("dust\t\t%d\n", dust); 
	if (moist == 0)
		printf("moisture\t<37 \x0a\n"); 
	else
		printf("moisture\t%d\n", moist); 
}


