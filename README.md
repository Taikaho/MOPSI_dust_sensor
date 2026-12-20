# MOPSI – mobiili pölynmittaus

MOPSI on liikkuvan pölymittalaitteen prototyyppi. Laite mittaa PM10-pölypitoisuutta, ilmankosteutta ja sijaintia liikkeen aikana ja lähettää mittaukset LoRaWAN-verkon kautta Azureen. Pilvessä mittauksiin liitetään säätiedot, ja tulokset näytetään kartalla Grafanassa.

Projekti tehtiin keväällä 2026 Jyväskylän yliopiston Kokkolan yliopistokeskus Chydeniuksen TIES4571 IoT-projektikurssilla viiden hengen ryhmätyönä.

<!-- Lisää tähän kuvakaappaus Grafanasta, esim. ![Grafana-näkymä](docs/grafana.png) -->

## Arkkitehtuuri

```mermaid
flowchart LR
    A["Mittalaite<br/>Seeeduino + anturit"] -->|"LoRaWAN, 48 tavua"| B["Netmore"]
    B -->|"HTTP POST"| C["processMopsiBinaryAndAddWeather<br/>purku + säätiedot"]
    W["Open-Meteo"] --> C
    C --> Q["Azure Storage Queue"]
    Q --> D["storageQueueTrigger1"]
    D --> DB[("Cosmos DB")]
    DB --> API["getMeasurements<br/>getDevices"]
    API --> G["Grafana"]
```

1. Laite kokoaa kuusi mittausta yhteen 48 tavun pakettiin ja lähettää sen LoRaWAN-verkkoon.
2. Netmore välittää paketin HTTP POST -pyyntönä Azure Functioniin.
3. `processMopsiBinaryAndAddWeather` purkaa paketin, hakee säätiedot Open-Meteosta ja kirjoittaa mittaukset jonoon.
4. `storageQueueTrigger1` tallentaa jonon viestit Cosmos DB:hen.
5. Grafana hakee datan `getMeasurements`- ja `getDevices`-rajapinnoista.

## Mittalaite

- Seeeduino LoRaWAN + GPS -kortti (LoRa-radio ja GPS samalla kortilla)
- Honeywell IH-PMC-002 -hiukkasanturi (PM10, I2C)
- DHT22-kosteusanturi
- 3D-tulostettu kotelo

Laite mittaa 100 metrin välein. Paikallaan ollessaan se mittaa kahden minuutin välein, kuitenkin enintään 12 kertaa. Yksi mittaus on kuuden peräkkäisen PM10-lukeman keskiarvo, johon liitetään aika, sijainti ja kosteus. Kun kuusi mittausta on koossa, laite lähettää ne vahvistettuna (confirmed) LoRaWAN-viestinä.

Verkkoon liitytään OTAA:lla. Koodissa ei ole LoRaWAN-avaimia, vaan modeemi käyttää siihen tallennettuja avaimia.

Mittausväli ja muut säädettävät arvot ovat `Sensoriohjelma.ino`-tiedoston alussa kohdassa KÄYTTÄJÄN ASETUKSET.

## Dataprotokolla (dataprotokolla8)

Jokainen mittaus pakataan 8 tavuun (64 bittiä, eniten merkitsevä bitti ensin). Paketissa on kuusi mittausta peräkkäin.

| Bitit | Kenttä | Pituus | Purku |
|---|---|---|---|
| 63–47 | Leveysaste | 17 b | (arvo + 590000) / 10000 ° |
| 46–30 | Pituusaste | 17 b | (arvo + 190000) / 10000 ° |
| 29–14 | Aika | 16 b | arvo × 2 = sekuntia UTC-vuorokauden alusta |
| 13–6 | Pöly (PM10) | 8 b | µg/m³, 0–255 |
| 5–0 | Kosteus | 6 b | 0 = alle 37 %, muuten arvo + 37 % |

Offsetit rajaavat koordinaatit Suomen alueelle (noin 59–72 °N ja 19–32 °E). Sijainnin tarkkuus on 0,0001 astetta ja ajan kaksi sekuntia.

Protokollan suunnitteli Markku Kalima. Tarkempi kuvaus on loppuraportin liitteissä.

## Pilvipalvelu (Azure Functions, TypeScript)

| Funktio | Laukaisin | Tehtävä |
|---|---|---|
| `processMopsiBinaryAndAddWeather` | HTTP POST (Netmore) | Purkaa paketin, lisää säätiedot ja kirjoittaa mittaukset jonoon |
| `storageQueueTrigger1` | Storage Queue | Tarkistaa pakolliset kentät ja tallentaa mittauksen Cosmos DB:hen |
| `getMeasurements` | HTTP GET | Palauttaa mittaukset Grafanalle laitteen ja aikavälin mukaan |
| `getDevices` | HTTP GET | Palauttaa laitteiden listan |

Vastaanottofunktion toiminta:

- Netmore voi lähettää saman viestin useamman kerran. Funktio tunnistaa jo käsitellyt ja parhaillaan käsiteltävät paketit, joten samaa dataa ei tallenneta kahdesti.
- Säätiedot (lämpötila, tuulen nopeus, sade) haetaan Open-Meteosta 15 minuutin tarkkuudella. Haulla on 3 sekunnin aikakatkaisu ja enintään kolme yritystä, jotta vastaus ehtii Netmoren 10 sekunnin aikarajaan. Säätiedot pidetään laitekohtaisessa välimuistissa 15 minuuttia.
- Jos yksittäistä mittausta ei voi purkaa, se ohitetaan ja muut mittaukset tallennetaan.

Tallennettavan mittauksen kentät:

| Kenttä | Sisältö |
|---|---|
| `mopsi` | Projektin tunniste |
| `device` | Laitteen DevEUI |
| `time` | Mittausaika Suomen aikaa (PP-KK-VVVV hh:mm:ss) |
| `unixTs` | Mittausaika Unix-aikana (ms) |
| `lat`, `lon` | Sijainti asteina |
| `dust` | PM10 (µg/m³) |
| `humidity` | Ilmankosteus (%) |
| `temperature` | Lämpötila (°C, Open-Meteo) |
| `wind_speed` | Tuulen nopeus (m/s, Open-Meteo) |
| `rain` | Sade (mm, Open-Meteo) |

Funktiot tarvitsevat sovellusasetukset `AzureWebJobsStorage`, `COSMOS_CONN`, `COSMOS_DB` ja `COSMOS_CONTAINER`. Repossa on funktioiden lähdekoodi, mutta ei Functions-projektin runkoa (`package.json`, `host.json`).

## Grafana

`grafana/grafan-dashboard.json` näyttää mittaukset kartalla, kuvaajana ja taulukkona. Data haetaan Infinity-lisäosalla. Kartalla harmaa rasti merkitsee pölyarvoa, johon yli 75 %:n kosteus on voinut vaikuttaa.

## Kansiorakenne

```
functions/
  api/        getDevice.ts, getMeasurements.ts – Grafanan rajapinnat
  ingest/     ProcessMopsiBinaryAndAddWeather.ts, storageQueueTrigger1.ts
  seeduino/   Sensoriohjelma.ino – mittalaitteen ohjelma
grafana/      grafan-dashboard.json
Documents/    projektisuunnitelma, vaatimusmäärittely, anturiraportti,
              testaussuunnitelma ja -raportti, kaupallistamissuunnitelma, loppuraportti
```

## Tiimi

| Nimi | Rooli | Vastuualue |
|---|---|---|
| Markku Kalima | Kehittäjä | Mittalaitteen ohjelma ja anturit, dataprotokolla, LoRa-lähetys |
| Toni Taikina-aho | Kehittäjä | LoRa-yhteydet ja Netmore-profiili, datan vastaanotto ja purku Azuressa, säätiedot, kotelo |
| Tiina Kauvosaari | Kehittäjä | Tallennus jonosta tietokantaan, Cosmos DB, rajapinnat, Grafana |
| Mirella Heinvirta | Tuoteomistaja | Vaatimusmäärittely, testaussuunnitelma |
| Mari Kämäräinen | Scrum master | Projektin seuranta, testausraportointi |

## Tunnetut rajoitukset

Laite ja ohjelmisto ovat prototyyppejä. Tiedossa olevat puutteet:

- Kosteuden koodaus ei ole yhtenäinen: laiteohjelma lähettää arvon RH / 2, mutta purkufunktio olettaa protokollan mukaisen muodon RH − 37.
- Duplikaattien tunnistus ja sääcache ovat funktion muistissa. Ne eivät säily uudelleenkäynnistyksen yli eivätkä ole yhteisiä useammalle instanssille.
- Päivämäärä otetaan Netmoren vastaanottoajasta. Jos paketin mittaukset on tehty ennen UTC-keskiyötä ja lähetetty sen jälkeen, ne saavat seuraavan päivän päivämäärän.
- Vastaanottofunktiossa ei ole autentikointia.

## Lisenssi

`Sensoriohjelma.ino` on julkaistu MIT-lisenssillä (ks. tiedoston otsake).
