// TIES4571 IoT-projekti
// Git'n branch-merge-harjoitus
// 3.11.2025

// OHJEET
// 1. Luo mainista oma haara (branch)
// 2. Muokkaa tätä tiedostoa oman funktiosi osalta niin, 
//    että se voidaan yhdistää yhteiseen tiedostoon mergellä. 
// 3. Muokkaa vain alla erikseen maninitut kohdat

#include <stdio.h>
#include <stdbool.h>

// Funktioiden esittelyt
void markun_funktio();
void tiinan_funktio();
void tonin_funktio();

// Globaalit muuttujat
// 4. Muuta omaan nimimuuttujasi oma nimesi
// esim: char *pekka = "Pekka";
char *nobody = "Nobody";
char *nimi_markku = "Markku";
char *nimi_tiina = "Tiina";
char *nimi_toni = "nobody3";

// Älä muuta näitä
bool bool_markku;
bool bool_tiina;
bool bool_toni;

// Setup-funktio Arduinon hengessä
// 5. Muuta oma bool-muuttujasi -> true 
void setup(){
	bool_markku = true;
	bool_tiina = true;
	bool_toni = false;
}

// Vastaa Arduinon loop-funktiota
// Älä muuta mitään
int main(){
	
	setup();
	
	if (bool_markku == true){
		markun_funktio();
	}
	if (bool_tiina == true){
		tiinan_funktio();
	}
	if (bool_toni == true){
		tonin_funktio();
	}
	return 0;	
}

// 6. Muuta tulostukseen oma nimimuuttujasi
// esim. printf("Hello from %s\n", nimi_pekka);

void markun_funktio(){
	
	printf("Hello from %s\n", nimi_markku);
}

void tiinan_funktio(){
	
	printf("Hello from %s\n", nimi_tiina);
}

void tonin_funktio(){
	
	printf("Hello from %s\n", nobody);
}

// Kun olet muuttanut omat tietosi, ohjelman pitäisi tulostaa
// vain oma tervehdyksesi
// ---
// Hello from Pekka

// Onnistuneiden muutosten ja kaikkien haarojen mergejen jälkeen 
// main-haaran ohjelman pitäisi tulostaa tällaista:
// ---
// Hello from Markku
// Hello from Tiina
// Hello from Toni

// ---
// tehty tämä kommenttimuutos -> markun_banchiin
// tehty 2. kommenttimuutos -> markun_banchiin
// tehty 3. kommenttimuutos -> markun_banchiin: merge-versio
// tehty 4. kommenttimuutos -> markun_banchiin: merge-versio 2
