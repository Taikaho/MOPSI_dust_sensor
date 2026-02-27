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
 * Esimerkki mittausarvoista
 * uint32_t lat = 14524;		//	60.4524 N - 59.0		
 * uint32_t lon = 32781;		//	22.2781 E - 19.0
 * uint32_t time = 22288;		//	12:22:57 GMT		
 * uint32_t dust = 37;			//	37  µm/m³	
 * uint32_t moist = 45;			//	81 %RH
*/

#include <stdio.h>
#include <stdint.h>
	
// *************************************************	
//ASETA TÄHÄN MITTAUSARVOT - älä muuta muuta koodia! 
uint32_t lat = 14524;			
uint32_t lon = 32781;		
uint32_t time = 22288;				
uint32_t dust = 37;				
uint32_t moist = 45;	
// *************************************************	
	
	
// Siirrettevä data (LoraWan-payload)							 
unsigned char data[8] = {0};

// Apumuuttujia
uint32_t siirto, lat2, lon2, time2, moist2, dust2;	
	
// Apufunktio tulostamaan koko datajono
void print_data(unsigned char *data);

union U {
	int i;
	unsigned char c[4];
} uni;


int main()
{
	// Alkutulostus
	printf("\nTulostetaan datajono ja mittausarvot\n"); 
	printf("latitudi\t%d\n", lat); 
	printf("longitudi\t%d\n", lon); 
	printf("time\t\t%d\n", time); 
	printf("dust\t\t%d\n", dust); 
	printf("moisture\t%d\n", moist); 
	printf("\nData hexoina\t");					
	for (int i = 0; i<8; i++){					 
		printf("%02X ", data[i]);  						
	}
	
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
	
	// Lopputulostus
	printf("\n\nTulostetaan datajonosta puretut arvot\n"); 
	printf("latitudi\t%d\n", lat2); 
	printf("longitudi\t%d\n", lon2); 
	printf("time\t\t%d\n", time2); 
	printf("dust\t\t%d\n", dust2); 
	printf("moisture\t%d\n", moist2); 
	printf("\nData hexoina\t");					
	for (int i = 0; i<8; i++){					 
		printf("%02X ", data[i]);  						
	}

}


