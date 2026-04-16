/* 27.2.2026 MK
 * 
 * Tämä ohjelma purkaa 48 tavuisen payloadin osiin
 * Payload-hexa pitää koodata manuaalisesti data[48] muuttujaan mallin mukaan
*/

#include <stdio.h>
#include <stdint.h>
	

// Purettava data 
// 76FC3F05D46EC20E 76FB3F06D47082CE 76FABF07D472428E 76FABF091474018E 76FA3F0A1475C14E 76F9BF0B547781CE				 
unsigned char data[48] = {0x76, 0xFC, 0x3F, 0x05, 0xD4, 0x6E, 0xC2, 0x0E, 
	                      0x76, 0xFB, 0x3F, 0x06, 0xD4, 0x70, 0x82, 0xCE, 
	                      0x76, 0xFA, 0xBF, 0x07, 0xD4, 0x72, 0x42, 0x8E, 
	                      0x76, 0xFA, 0xBF, 0x09, 0x14, 0x74, 0x01, 0x8E, 
	                      0x76, 0xFA, 0x3F, 0x0A, 0x14, 0x75, 0xC1, 0x4E, 
	                      0x76, 0xF9, 0xBF, 0x0B, 0x54, 0x77, 0x81, 0xCE};

// Apumuuttujia
uint32_t lat, lon, time, moist, dust;	
uint32_t lat2, lon2, time2, moist2, dust2;	
	

union U {
	int i;
	unsigned char c[4];
} uni;


int main()
{
	
	printf("Tulostetaan datajonosta puretut ja offset-korjatut arvot\n"); 
		
	for (int j = 0; j<6; j++){
		// Latitudi
		uni.c[0] = data[j*8+3];
		uni.c[1] = data[j*8+2];
		uni.c[2] = data[j*8+1];
		uni.c[3] = data[j*8+0];
		lat2 = (uni.i >> 15) & 0x0001FFFF;			
		// Longitudi
		uni.c[0] = data[j*8+4];
		uni.c[1] = data[j*8+3];
		uni.c[2] = data[j*8+2];
		uni.c[3] = data[j*8+1];
		lon2 = (uni.i >> 6) & 0x0001FFFF;															
		// Aika, pöly ja kosteus
		// Näissä kaikissa on sama sijainti: data[4...7]
		uni.c[0] = data[j*8+7];
		uni.c[1] = data[j*8+6];
		uni.c[2] = data[j*8+5];
		uni.c[3] = data[j*8+4];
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
		int hh = time/3600;
		int mm = (time - hh*3600)/60;
		int ss = time - hh*3600 - mm*60;
		// Siirretään pölymittausrvo sellaisenaan
		dust = dust2;
		// Kerrotaan kosteus kahdella
		moist = moist2*2;
			
		// Lopputulostus
		printf("\nMittaus %d\n", j+1); 
		printf("latitudi\t%.4f\n", lat/10000.0); 
		printf("longitudi\t%.4f\n", lon/10000.0); 
		//printf("time\t\t%d\n",time); 
		printf("time\t\t%d:%d:%d\n",hh, mm, ss); 
		printf("dust\t\t%d\n", dust); 
		printf("moisture\t%d\n", moist); 
		
		uni.i = 0;
	}

}

