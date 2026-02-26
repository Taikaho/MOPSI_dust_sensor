/* 26.2.2026 MK
 * 
 * Tämä ohjelma pakkaa pääohjelman alussa olevat mittausarvot
 * (paikka x2, aika, pöly, kosteus) yhteen "binaarijonoon",
 * jos on "unsigned char" -tyyppiä oleva taulukko. 
 * 
 * Maksimiarvoja mittauksille ja niiden vaatima tila biteissä
 * lat = 7020000;		//	00000000 01101011 00011101 11100000	(23b)
 * lon = 3150000;		//	00000000 00110000 00010000 10110000	(22b)
 * time = 86400;		//	00000000 00000001 01010001 10000000	(17b)
 * dust = 1000;			//	00000000 00000000 00000011 11101000	(10b)
 * moist = 100;			//	00000000 00000000 00000000 01100100	(7b)
						//  Yhteensä	 79b => 10 tavua
*/

#include <stdio.h>
#include <stdint.h>

// Siirrettevä data (LoraWan-payload)							 
unsigned char data[10] = {0};

/*Mittausarvot, joille kommentointien bittiarvot on laskettu
uint32_t lat = 6043533;		//	00000000 01011100 00110111 10001101			
uint32_t lon = 2222848;		//	00000000 00100001 11101011 00000000	
uint32_t time = 86400;		//	00000000 00000001 01010001 10000000		
uint32_t dust = 1000;		//	00000000 00000000 00000011 11101000		
uint32_t moist = 100;		//	00000000 00000000 00000000 01100100
*/

// ASETA TÄHÄN OMAT ARVOT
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
	// Tallennetaan tiedot datajonoon
	// lATITUDI
	printf("latitudi\t%032b\n", lat); 			//	00000000 01011100 00110111 10001101 - latitudi 32b kokonaislukuna
	// latitudin arvo on tallennettu bitteihin 9...31
	// Siiretään lat-arvoa 15 bittiä oikealle, jotta saadaan latitudin 8 ensimmäistä bittiä luettua
	siirto = lat >> 15;
	printf("latitudi >> 15\t%032b\n", siirto); 	//	... 10111000
	// Kun char muuttujaan (1 tavu) luetaan int-arvo (4 tavua), niin luetaan vain sen viimeinen tavu
	data[0] = siirto;
	// Tulostetaan koko datajono, jossa siis vasta tuo 1. tavu
	print_data(data);							//	10111000 00000000 00000000 00000000 00000000 ...
	// Luetaan toinen tavu 
	siirto = lat >> 7;
	printf("latitudi >> 7\t%032b\n", siirto); 	//	... 01101111
	data[1] = siirto;
	print_data(data);							//	10111000 01101111 00000000 00000000 00000000 ...
	// Luetaan kolmas tavu, minkä jälkeen latitudi on datajonon biteissä 0...22
	siirto = lat << 1;
	printf("latitudi << 1\t%032b\n", siirto); 	//	... 00011010
	data[2] = siirto;
	print_data(data);							//	10111000 01101111 00011010 00000000 00000000 ...
												// 	10111000 01101111 0001101_ ________ ________ (check)
												// 	latitudi = bitit 0...22
												
	// LONGITUDI
	printf("\nlongitudi\t%032b\n", lon); 			// 	00000000 00100001 11101011 00000000
	// Luetaan longitudin 10. bitti datajonoon paikalle 23 
	siirto = lon >> 21;
	printf("longitudi >> 21\t%032b\n", siirto); //	... 00000001	
	// Yhdistetää data[2]-tavuun sen viimeinen bitti					
	data[2] = data[2] | siirto;	
	print_data(data);							//	10111000 01101111 0001101 1 00000000 00000000 ...
	// Luetaan longitudin bitit 11...18
	siirto = lon >> 13;
	printf("longitudi >> 13\t%032b\n", siirto); //	... 00001111						
	data[3] = siirto;	
	print_data(data);							//	10111000 01101111 00011011 00001111 00000000 ...	
	// Luetaan longitudin bitit 19...27							
	siirto = lon >> 5;
	printf("longitudi >> 5\t%032b\n", siirto); 	//	... 01011000					
	data[4] = siirto;	
	print_data(data);							//	10111000 01101111 00011011 00001111 01011000 ...
	// Luetaan longitudin bitit 28...31	
	siirto = lon << 3;
	printf("longitudi << 3\t%032b\n", siirto); 	//	... 00000000				
	data[5] = siirto;	
	print_data(data);							//	10111000 01101111 00011011 00001111 01011000 00000000 00000000 00000000 ...
												//	________ ________ _______1 00001111 01011000 00000___ ________ ________ (check)
												// 	longitudi bitit 23...44
												
	// AIKA
	printf("\ntime\t\t%032b\n", time); 			//	00000000 00000001 01010001 10000000
	// Yhdistetää data[5]-tavuun sen 3. viimeistä bittiä (5 ensimmäistä kuuluu longitudiin)	
	siirto = time >> 14;
	printf("time >> 14\t%032b\n", siirto); 		//	... 00000101
	data[5] = data[5] | siirto;	
	print_data(data);							//	10111000 01101111 00011011 00001111 01011000 00000 101 00000000 00000000 ...
	// Luetaan ajan bitit 18...26
	siirto = time >> 6;
	printf("time >> 6\t%032b\n", siirto); 		//	... 01000110
	data[6] = siirto;	
	print_data(data);							//	10111000 01101111 00011011 00001111 01011000 00000 101 01000110 00000000 ...
	// Luetaan ajan bitit 26...31
	siirto = time << 2;
	printf("time << 2\t%032b\n", siirto); 		//	... 00000000
	data[7] = siirto;	
	print_data(data);							//	10111000 01101111 00011011 00001111 01011000 00000101 01000110 00000000 ...
												// 	________ ________ ________ ________ ________ _____101 01000110 000000__  (check)
												// 	aika bitit 25...61
												
	// PÖLY
	printf("\ndust\t\t%032b\n", dust); 			//	00000000 00000000 00000011 11101000
	// Luetaan pölyarvon 2. ensimmäistä bitti data[7]-tavuuń
	siirto = dust >> 8;
	printf("dust >> 8\t%032b\n", siirto); 		//	... 00000011
	data[7] = data[7] | siirto;	
	print_data(data);							//	10111000 01101111 00011011 00001111 01011000 00000101 01000110 000000 11 00000000 00000000
	// Luetaan pölyarvon bitit 3...9 data[8]-tavuuń
	siirto = dust >> 0;
	printf("dust >> 0\t%032b\n", siirto); 		//	... 11101000
	data[8] = data[8] | siirto;	
	print_data(data);							//	10111000 01101111 00011011 00001111 01011000 00000101 01000110 00000011 11101000 00000000
												// 	________ ________ ________ ________ ________ ________ ________ ______11 11101000 ________ (check)
												
												// 	pölyarvo bitit 62...71
	// KOSTEUS
	// Kosteusarvo on valiina viim. tavussa, joten se vain luetaan data[9]-arvoksi 
	siirto = moist >> 0;
	printf("\nmoist >> 0\t%032b\n", siirto); 	//	... 01100100
	data[9] = siirto;	
	print_data(data);							//	10111000 01101111 00011011 00001111 01011000 00000101 01000110 00000011 11101000 01100100
												// 	________ ________ ________ ________ ________ ________ ________ ________ ________ 01100100 (check)
												// 	kosteus bitit 72...79

	// VÄLITULOSTUS - datajono hexoina
	printf("\nData hexoina\t");					//	10111000 01101111 00011011 00001111 01011000 00000101 01000110 00000011 11101000 01100100
	for (int i = 0; i<10; i++){					//	B8       6F       1B       0F       58       05       46       03       E8       64 
		printf("%02X ", data[i]);  				//	B86F1B0F58054603E864		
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
	
	// LATITUDI
	print_data(data);
	//Luetaan data[0...3]
	uni.c[0] = data[3];
	uni.c[1] = data[2];
	uni.c[2] = data[1];
	uni.c[3] = data[0];
	// Tulostetaan ed. vastaava bittijono
	printf("Data[0...3]\t%032b\n", uni.i); 		// 	10111000 0110111 10001101 100001111
	// Siirretään bitit 9 pykälää oikealle, 32b kokonaisluvun loppuun: 0...22 -> 9...31 
	// Maskataan bitit 0...8 nolliksi -> kokonaislukuarvo
	lat2 = (uni.i >> 9) & 0x007FFFFF;			//	11111111 11011100 00110111 10001101	>> 9
												//	00000000 01111111 11111111 11111111	mask		
	printf("latitudi (>> 9)\t%032b\n", lat2); 	//	00000000 01011100 00110111 10001101
												//	00000000 01011100 00110111 10001101 (check)
	printf("latitudi \t%0d\n", lat2);			// 	6043533
	
	// LONGITUDI
	print_data(data);
	//Luetaan data[2...5] (little endian)
	uni.c[0] = data[5];
	uni.c[1] = data[4];
	uni.c[2] = data[3];
	uni.c[3] = data[2];
	// Tulostetaan ed. vastaava bittijono
	printf("Data[2...5]\t%032b\n", uni.i); 		// 	00011011 00001111 01011000 00000101
	// Siirretään bitit 3 pykälää oikealle: 7...28 -> 10...31
	// Maskataan bitit 0...9 nolliksi -> kokonaislukuarvo
	lon2 = (uni.i >> 3) & 0x003FFFFF;			//	00000000 00100001 11101011 00000000  >>3
												//	00000000 00111111 11111111 11111111	mask		
	printf("longitudi (>>3)\t%032b\n", lon2); 	//	00000000 00100001 11101011 00000000
												//	________ __100001 11101011 00000000 (check)
	printf("longitudi \t%0d\n", lon2);			// 	2222848
	
	// AIKA
	print_data(data);
	//Luetaan data[4...7] (little endian)
	uni.c[0] = data[7];
	uni.c[1] = data[6];
	uni.c[2] = data[5];
	uni.c[3] = data[4];
	// Tulostetaan ed. vastaava bittijono
	printf("Data[4...7]\t%032b\n", uni.i); 		// 	01011000 00000101 01000110 00000011
	// Siirretään bitit 2 pykälää oikealle: 13...29 -> 15...31
	// Maskataan bitit 0...14 nolliksi -> kokonaislukuarvo
	time2 = uni.i >>2 & 0x0001FFFF;				//	00010110 00000001 01010001 10000000 >>2
												//	00000000 00000001 11111111 11111111 mask
	printf("time (>>2)\t%032b\n", time2); 		//	00000000 00000001 01010001 10000000
												//	________ _______1 01010001 10000000 (check)
	printf("time \t\t%0d\n", time2);			// 	86400
								
	// PÖLY
	print_data(data);
	//Luetaan data[6...9] (little endian)
	uni.c[0] = data[9];
	uni.c[1] = data[8];
	uni.c[2] = data[7];
	uni.c[3] = data[6];
	// Tulostetaan ed. vastaava bittijono
	printf("Data[6...9]\t%032b\n", uni.i); 		// 	01000110 00000011 11101000 01100100
	// Siirretään bitit 8 pykälää oikealle: 14...23 -> 22...31
	// Mastakataan bitit 0...21 nolliksi -> kokonaislukuarvo
	dust2 = uni.i >> 8 & 0x000003FF;			//	00000000 01000110 00000011 11101000 >>8
												//	00000000 00000000 00000011 11111111 mask
	printf("dust (>>8)\t%032b\n", dust2); 		//	00000000 00000000 00000011 11101000
												//	________ ________ ______11 11101000 (check)
	printf("dust \t\t%0d\n", dust2);			// 	1000							
			
	// KOSTEUS
	print_data(data);
	//Luetaan data[6...9] (little endian)
	uni.c[0] = data[9];
	uni.c[1] = data[8];
	uni.c[2] = data[7];
	uni.c[3] = data[6];
	// Tulostetaan ed. vastaava bittijono
	printf("Data[6...9]\t%032b\n", uni.i); 		// 	01000110 00000011 11101000 01100100
	// Ei siirretä bittejä, koska arvo valmiin aviimeisessä tavussa: 24...31
	// Mastakataan bitit 0...23 nolliksi -> kokonaislukuarvo
	moist2 = uni.i >> 0 & 0x000000FF;			//	01000110 00000011 11101000 01100100
												//	00000000 00000000 00000000 11111111 mask
	printf("dust (>>8)\t%032b\n", moist2); 		//	00000000 00000000 00000000 01100100
												//	________ ________ ________ 01100100 (check)
	printf("dust \t\t%0d\n", moist2);			// 	100
	
	
	// Tulostetaan datajonosta puretut arvot
	printf("\nlatitudi\t%d\n", lat2); 
	printf("longitudi\t%d\n", lon2); 
	printf("time\t\t%d\n", time2); 
	printf("dust\t\t%d\n", dust2); 
	printf("moisture\t%d\n", moist2); 
	printf("\nData hexoina\t");					
	for (int i = 0; i<10; i++){					 
		printf("%02X ", data[i]);  						
	}
	printf("\n\n");
	
}

void print_data(unsigned char *data){
	// datan tulostus
	printf("\t\t");
	for (int i = 0; i<10; i++){		
		printf("%08b ", data[i]);  	
	}
	printf("\n");
}

