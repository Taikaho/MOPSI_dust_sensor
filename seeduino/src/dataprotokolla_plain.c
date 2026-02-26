/* 26.2.2026 MK
 * 
 * Tämä ohjelma pakkaa pääohjelman alussa olevat mittausarvot
 * (paikka x2, aika, pöly, kosteus) yhteen "binaarijonoon",
 * jos on "unsigned char" -tyyppiä oleva taulukko. 
 */

#include <stdio.h>
#include <stdint.h>

// Siirrettevä data (LoraWan-payload)							 
unsigned char data[10] = {0};

//Mittausarvot
uint32_t lat = 6213217;		
uint32_t lon = 2500601;		
uint32_t time = 354;			
uint32_t dust = 184;			
uint32_t moist = 31;		

// Apumuuttujia
uint32_t siirto, lat2, lon2, time2, moist2, dust2;	
	
// Apufunktio tulostamaan koko datajono
void print_data(unsigned char *data);


int main()
{
	printf("\nTulostetaan mittaus arvot:\n"); 
	printf("latitudi\t%d\n", lat); 
	printf("longitudi\t%d\n", lon); 
	printf("time\t\t%d\n", time); 
	printf("dust\t\t%d\n", dust); 
	printf("moisture\t%d\n", moist); 
	
	// Tallennetaan tiedot datajonoon
	// latitudi
	data[0] = lat >> 15;
	data[1] = lat >> 7;
	data[2] = lat << 1;
											
	// Longitudi				
	data[2] = data[2] | (lon >> 21);					
	data[3] = lon >> 13;											
	data[4] = lon >> 5;			
	data[5] = lon << 3;	
												
	// Aika
	data[5] = data[5] | (time >> 14);
	data[6] = time >> 6;
	data[7] = time << 2;
											
	// Pöly
	data[7] = data[7] | (dust >> 8);	
	data[8] = data[8] | dust;

	// Kosteus
	data[9] = moist >> 0;


	// VÄLITULOSTUS - datajono hexoina
	printf("\nData hexoina\t");					
	for (int i = 0; i<10; i++){					
		printf("%02X ", data[i]);  					
	}
	printf("\n\n");
		
		
	// HEXA-JONON purku
	// Data purkamisessa hyödynnteään union-tietotyyppiä. Siihen voi tallentaa 
	// kokonaisluvun ja lukea sen neljänä char-tavuna tai toisinpäin. Tavujen 
	// järjestys riippuu siitä onko laite little- vai big endian -tyyppinen
	// Tässä koodisaa on käytössä "little endian"
	union U {
		int i;
		unsigned char c[4];
	} uni;
	
	// Latitudi
	uni.c[0] = data[3];
	uni.c[1] = data[2];
	uni.c[2] = data[1];
	uni.c[3] = data[0];
	lat2 = (uni.i >> 9) & 0x007FFFFF;			
	
	// Longitudi
	uni.c[0] = data[5];
	uni.c[1] = data[4];
	uni.c[2] = data[3];
	uni.c[3] = data[2];
	lon2 = (uni.i >> 3) & 0x003FFFFF;	
	
	// Aika
	uni.c[0] = data[7];
	uni.c[1] = data[6];
	uni.c[2] = data[5];
	uni.c[3] = data[4];
	time2 = uni.i >>2 & 0x0001FFFF;			
								
	// Pöly
	uni.c[0] = data[9];
	uni.c[1] = data[8];
	uni.c[2] = data[7];
	uni.c[3] = data[6];
	dust2 = uni.i >> 8 & 0x000003FF;							
			
	// Kosteus
	uni.c[0] = data[9];
	uni.c[1] = data[8];
	uni.c[2] = data[7];
	uni.c[3] = data[6];
	moist2 = uni.i >> 0 & 0x000000FF;		
	
	printf("\nTulostetaan datajonosta puretut arvot:\n"); 
	printf("\nlatitudi\t%d\n", lat2); 
	printf("longitudi\t%d\n", lon2); 
	printf("time\t\t%d\n", time2); 
	printf("dust\t\t%d\n", dust2); 
	printf("moisture\t%d\n", moist2); 
}


