/* 27.2.2026 MK
 * 
 * Tämä ohjelma pakkaa pääohjelman alussa olevat mittausarvot
 * (paikka x2, aika, pöly, kosteus) yhteen "binaarijonoon",
 * joka on "unsigned char" -tyyppiä oleva 8 tavun taulukko. 
 * 
 * Pakkauslogiikka on esitetty tarkemmin dokumentissa dataprotokolla.docx, 
 * joka löytyy Drivestä
 * 
 * Mittausarvot, joille kommentointien bittiarvot on laskettu
 * uint32_t lat = 14524;		//	60.4524 N - 59.0		
 * uint32_t lon = 32781;		//	22.2781 E - 19.0
 * uint32_t time = 22288;		//	12:22:57 GMT		
 * uint32_t dust = 37;			//	37  µm/m³	
 * uint32_t moist = 45;		//	81 %RH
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


int main()
{
	// Tallennetaan tiedot datajonoon
	// Tässä bitit ovat muistipaikkoja, eli unit32_t sisältää bitit 0...31
	// Kun char muuttujaan (1 tavu) luetaan int-arvo (4 tavua), niin luetaan vain sen viimeinen tavu
	// Tulostetaan aluksi tyhjä datajono: 
	printf("DATAJONON KASAUS:\n");
	print_data(data);	
	
	// lATITUDI
	// latitudin arvo on tallennettu bitteihin 15...31
	printf("latitudi\t%032b\n", lat); 			//	________ _______0 00111000 10111100 (17b)
	// Luetaan 1. tavu
	// Siiretään lat-arvoa 9 bittiä oikealle, jotta saadaan latitudin 8 ensimmäistä bittiä luettua
	siirto = lat >> 9;
	printf("latitudi >> 9\t%032b\n", siirto); 	//	... 00011100
	data[0] = siirto;
	// Tulostetaan koko datajono, jossa siis vasta tuo 1. tavu
	print_data(data);							//	00011100 ________ ________ ________ ________ ...
	// Luetaan 2. tavu 
	// Siiretään lat-arvoa 1 bitti oikealle, jotta saadaan latitudin 8 seuraavaa bittiä luettua
	siirto = lat >> 1;
	printf("latitudi >> 1\t%032b\n", siirto); 	//	... 01011110
	data[1] = siirto;
	print_data(data);							//	00011100 01011110 ________ ________ ________ ...
	// Siiretään lat-arvoa 7 bittiä vasemmalle, jotta saadaan latitudin viimeinen bitti luettua
	siirto = lat << 7;
	printf("latitudi << 7\t%032b\n", siirto); 	//	... 00000000
	data[2] = siirto;
	print_data(data);							//	00011100 01011110 00000000 ________ ________  ...
												// 	00011100 01011110 0_______ ________ (check)
												// 	latitudi = bitit 0...16 (17b)
																		
	// LONGITUDI
	printf("\nlongitudi\t%032b\n", lon); 			// 	________ _______0 10000000 00001101 (17b)
	// Siiretään lon-arvoa 10 bittiä oikealle, jotta saadaan longitudin 7 ensimmäistä bittiä luettua
	siirto = lon >> 10;
	printf("longitudi >> 10\t%032b\n", siirto); //	... 00100000
	// Yhdistetää data[2]-tavuun lon-arvon 7. viimeistä bittiä					
	data[2] = data[2] | siirto;	
	print_data(data);							//	00011100 01011110 00100000 ________ ________ ...
	// Siiretään lon-arvoa 2 bittiä oikealle, jotta saadaan longitudin 8 seuraavaa bittiä luettua
	siirto = lon >> 2;
	printf("longitudi >> 2\t%032b\n", siirto); //	... 00000011						
	data[3] = siirto;	
	print_data(data);							//	00011100 01011110 00100000 00000011 ________ ...	
	// Siiretään lon-arvoa 6 bittiä vasemmalle, jotta saadaan longitudin 2 viimeistä bittiä luettua					
	siirto = lon << 6;
	printf("longitudi << 6\t%032b\n", siirto); 	//	... 01000000					
	data[4] = siirto;	
	print_data(data);							//	00011100 01011110 00100000 00000011 01000000 ...
												//	________ ________ _0100000 00000011 01_______  (check)
												// 	longitudi bitit 17...33
									
	// AIKA
	printf("\ntime\t\t%032b\n", time); 			//	________ ________ 01010111 00010000 (16b)
	// Siirretään aikaa 10 bittiä oikealle ja luetaan sen 6. ensimmäistä bittiä osaksi tavua 4.
	siirto = time >> 10;
	printf("time >> 10\t%032b\n", siirto); 		//	... 00010101
	data[4] = data[4] | siirto;	
	print_data(data);							//	00011100 01011110 00100000 00000011 01010101 ________ ________ ________ 
	// Siirretään aikaa 2 bittiä oikealle ja luetaan sen 8 seuraavaa bittiä tavuksi 5. 
	siirto = time >> 2;
	printf("time >> 2\t%032b\n", siirto); 		//	... 11000100
	data[5] = siirto;	
	print_data(data);							//	00011100 01011110 00100000 00000011 01010101 11000100 ________ ________ 
	// Siirretään aikaa 6 bittiä vasemmalle ja luetaan sen 2 viimeistä bittiä tavuun 6 
	siirto = time << 6;
	printf("time << 6\t%032b\n", siirto); 		//	... 00000000
	data[6] = siirto;	
	print_data(data);							//	00011100 01011110 00100000 00000011 01010101 11000100 00000000 ________ 
												// 	________ ________ ________ ________ __010101 11000100 00______  (check)
												// 	aika bitit 34...49
											
	// PÖLY
	printf("\ndust\t\t%032b\n", dust); 			//	________ ________ ________ 00100101
	// Siirretään dustia 2 bittiä oikealle ja luetaan sen 6. ensimmäistä bittiä 6. tavuun
	siirto = dust >> 2;
	printf("dust >> 2\t%032b\n", siirto); 		//	... 00001001
	data[6] = data[6] | siirto;	
	print_data(data);							//	00011100 01011110 00100000 00000011 01010101 11000100 00001001 ________
	// Siirretään dustia 6 bittiä vasemmalle ja luetaan sen 2 ensimmäistä bittiä 7. tavuun
	siirto = dust << 6;
	printf("dust << 6\t%032b\n", siirto); 		//	... 01000000
	data[7] = data[7] | siirto;	
	print_data(data);							//	00011100 01011110 00100000 00000011 01010101 11000100 00001001 01000000
												// 	________ ________ ________ ________ ________ ________ __001001 01______ (check)												
												// 	pölyarvo bitit 50...57
  
	// KOSTEUS
	// Kosteusarvo on kokonaisuutenaan viim. tavussa, joten se vain luetaan tavun 7 loppuun
	printf("\nmoisture\t%032b\n", moist); 		//	________ ________ ________ __101101 (6b)
	siirto = moist >> 0;
	printf("moist >> 0\t%032b\n", siirto); 		//	... 00101101
	data[7] = data[7] | siirto;
	print_data(data);							//	00011100 01011110 00100000 00000011 01010101 11000100 00001001 01101101
												// 	________ ________ ________ ________ ________ ________ ________ __101101 (check)
												// 	kosteus bitit 58...63

	// VÄLITULOSTUS - datajono hexoina
	printf("\nData hexoina\t");					//	00011100 01011110 00100000 00000011 01010101 11000100 00001001 01101101
	for (int i = 0; i<8; i++){					//	1C       5E       20       03       55       C4       09       6D 
		printf("%02X ", data[i]);  				//	1C5E200355C4096D		
	}
	printf("\n\n");
				
	// HEXA-JONON purku
	// Data purkamisessa hyödynnteään union-tietotyyppiä. Siihen voi tallentaa 
	// kokonaisluvun ja lukea sen neljänä char-tavuna tai toisinpäin. Tavujen 
	// järjestys riippuu siitä onko laite little- vai big endian -tyyppinen
	// Tässä koodisaa on käytössä "little endian"
	printf("DATAJONON PURKU:\n");
	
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
	printf("Data[0...3]\t%032b\n", uni.i); 		// 	00011100 01011110 00100000 00000011
	// Siirretään bitit 15 pykälää oikealle, 32b kokonaisluvun loppuun: 0...16 -> 15...31 
	// Maskataan bitit 0...14 nolliksi -> kokonaislukuarvo
	lat2 = (uni.i >> 15) & 0x0001FFFF;			//	00000000 00000000 00111000 10111100	>> 15
												//	00000000 00000001 11111111 11111111	mask		
	printf("latitudi (>>15)\t%032b\n", lat2); 	//	00000000 00000000 00111000 10111100
												//	________ _______0 00111000 10111100 (check)
	printf("latitudi \t%0d\n\n", lat2);			// 	14524
	
	// LONGITUDI
	print_data(data);
	//Luetaan data[1...4] (little endian)
	uni.c[0] = data[4];
	uni.c[1] = data[3];
	uni.c[2] = data[2];
	uni.c[3] = data[1];
	// Tulostetaan ed. vastaava bittijono
	printf("Data[1...4]\t%032b\n", uni.i); 		// 	01011110 00100000 00000011 01010101
	// Siirretään bitit 6 pykälää oikealle: 9...25 -> 15...31
	// Maskataan bitit 0...14 nolliksi -> kokonaislukuarvo
	lon2 = (uni.i >> 6) & 0x0001FFFF;			//	00000001 01111000 10000000 00001101  >>6
												//	00000000 00000001 11111111 11111111	mask		
	printf("longitudi (>>6)\t%032b\n", lon2); 	//	00000000 00000000 10000000 00001101
												//	________ _______0 10000000 00001101 (check)
	printf("longitudi \t%0d\n\n", lon2);		// 	32781
	
	// AIKA, PÖLY JA KOSTEUS
	print_data(data);
	// Luetaan data[4...7] (little endian)
	// Näissä kaikissa on sama sijainti: data[4...7]
	uni.c[0] = data[7];
	uni.c[1] = data[6];
	uni.c[2] = data[5];
	uni.c[3] = data[4];
	// Tulostetaan ed. vastaava bittijono
	printf("Data[4...7]\t%032b\n", uni.i); 		// 	01010101 11000100 00001001 01101101
	
	// Siirretään bitit 14 pykälää oikealle: 2...17 -> 16...31
	// Maskataan bitit 0...15 nolliksi -> kokonaislukuarvo
	time2 = uni.i >> 14 & 0x0000FFFF;			//	00000000 00000001 01010111 00010000 >>14
												//	00000000 00000000 11111111 11111111 mask
	printf("time (>>14)\t%032b\n", time2); 		//	00000000 00000000 01010111 00010000
												//	________ ________ 01010111 00010000 (check)
	printf("time \t\t%0d\n", time2);			// 	22288				
	// PÖöly
	// Siirretään bitit 6 pykälää oikealle: 18...25 -> 24...31
	// Mastakataan bitit 0...23 nolliksi -> kokonaislukuarvo
	dust2 = uni.i >> 6 & 0x000000FF;			//	00000001 01010111 00010000 00100101 >>6
												//	00000000 00000000 00000000 11111111 mask
	printf("dust (>>8)\t%032b\n", dust2); 		//	00000000 00000000 00000000 00100101
												//	________ ________ ________ 00100101 (check)
	printf("dust \t\t%0d\n", dust2);			// 	37							
	// Kosteus
	// Ei siirretä bittejä, koska arvo valmiina viimeisessä tavussa: 26...31
	// Mastakataan bitit 0...25 nolliksi -> kokonaislukuarvo
	moist2 = uni.i >> 0 & 0x0000003F;			//	01010101 11000100 00001001 01101101 >>0
												//	00000000 00000000 00000000 00111111 mask
	printf("moist (>>0)\t%032b\n", moist2); 	//	00000000 00000000 00000000 00101101
												//	________ ________ ________ __101101 (check)
	printf("moist \t\t%0d\n", moist2);			// 	45
	
	// Tulostus
	printf("\nTulostetaan datajonosta puretut arvot\n"); 
	printf("latitudi\t%d\n", lat2); 
	printf("longitudi\t%d\n", lon2); 
	printf("time\t\t%d\n", time2); 
	printf("dust\t\t%d\n", dust2); 
	printf("moisture\t%d\n", moist2); 
	printf("\nData hexoina\t");					
	for (int i = 0; i<8; i++){					 
		printf("%02X ", data[i]);  						
	}
	printf("\n\n");

}

void print_data(unsigned char *data){
	// datan tulostus
	printf("\t\t");
	for (int i = 0; i<8; i++){		
		printf("%08b ", data[i]);  	
	}
	printf("\n");
}

