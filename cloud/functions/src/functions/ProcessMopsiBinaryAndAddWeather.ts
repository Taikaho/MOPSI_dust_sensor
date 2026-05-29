import { app, HttpRequest, output, InvocationContext } from "@azure/functions";

// MongoDB:n vaatimaa otsikkoa varten
const PROJECT_ID = 1
// Tallennetaan data listaan, josta voidaan tarkistaa, että netmoresta tulleet mittaukset eivät tule moneen kertaan
const payloadList: any[] = [];
//const MAX_PAYLOAD_LIST_SIZE = 1000; // raja, jonka jälkeen vanhimmat merkinnät ajetaan pois
// Tyhjennetään lista 5 minuutin välein, jotta muisti ei kasva rajattomasti
setInterval(() => { payloadList.length = 0; }, 5 * 60 * 1000);

// Set parhaillaan käsittelyssä olevista payloadeista. Estää race conditionin, jossa Netmoren
// toinen samanlainen viesti ehtisi käsittelyyn ennen kuin ensimmäinen ehtii merkitä payloadin
// payloadList-tauluun (mikä tapahtuu vasta queue-pushin jälkeen).
const inProcess = new Set<string>();

// Laitekohtainen sääcache. Avaimena devEui, arvona säädata ja hakuhetki millisekunteina.
// Jokaiselle laitteelle säilytetään omat säätiedot, jotka päivittyvät vasta kun edellisestä päivityksestä on kulunut CACHE_TTL_MS verran aikaa.
const weatherCache = new Map<string, { weather: any, fetchedAt: number }>();
const CACHE_TTL_MS = 15 * 60 * 1000; // 15 minuuttia

// Queue-output binding
const outQueue = output.storageQueue({
  queueName: "mopsi-decoded-and-riched-data",   // luo/valitse jonon nimi
  connection: "AzureWebJobsStorage",    // käyttää local.settings.json / Azure App Settings
});

// Funktio, joka vastaanottaa Netmoren hexapayloadin, purkaa siitä Mopsi-mittaukset, 
// hakee Open-Meteosta säätiedot ja yhdistää kaiken "enriched" dataksi, 
// joka lopulta tallennetaan MongoDB:hen Azuren queue:n kautta.
async function processMopsiBinaryAndAddWeather(req: HttpRequest, context: InvocationContext) {

  // Luetaan HTTP-pyynnön body merkkijonona. Netmore lähettää JSON-datan, joka parsitaan seuraavalla rivillä.
  const rawBody = await req.text();

  // Parsitaan merkkijono JSON:ksi.
  let parsed: any;
  try {
    parsed = JSON.parse(rawBody);
  } catch (e) {
    context.log("JSON-parsiminen epäonnistui", e);
    return { status: 400, body: "JSON-parsiminen epäonnistui" }; 
  }

  // Netmore lähettää objektin { DevEUI_uplink: { DevEUI: string, payload_hex: string } }
  // Tallennetaan devEUI ja payload omiin muuttujiinsa.
  const msg = parsed.DevEUI_uplink;
  const devEui = msg?.DevEUI ?? "DevEui_ei_ole_tiedossa";
  const payload = msg?.payload_hex ?? "payloadia_ei_saatu";

  // Tehdään tarkistus, onko sama payload tullut jo aiemmin tai parhaillaan käsittelyssä.
  // Tämä estää päällekkäiset mittaukset, jos Netmore lähettää saman viestin uudestaan.
  // dedupeKey yhdistää devEUI:n ja payloadin yhdeksi merkkijonoksi vertailua varten.
  const dedupeKey = `${devEui}:${payload}`;
  context.log(`Tarkistetaan payload: DevEUI=${devEui}, payload=${payload}`);
  // .some() käy listan läpi ja palauttaa true, jos löytyy vastaavuus. (item) => on nuolifunktio, joka ohjaa alkion vertailuun.
  if (inProcess.has(dedupeKey) || payloadList.some((item) => item.devEui === devEui && item.payload === payload)) {
    context.log("Payload on jo käsitelty tai parhaillaan käsittelyssä");
    return { status: 200, body: "Payload on jo käsitelty tai parhaillaan käsittelyssä" };
  }
  // Merkitään payload käsittelyyn HETI ennen kuin alkaa async-työ. Tarkistus + add tapahtuu
  // atomisesti yhden event loop -tikin sisällä (ei await:ia välissä), joten samanaikainen
  // duplikaatti näkee tämän merkinnän ja palaa heti.
  inProcess.add(dedupeKey);

  try {
    // Payload sisältää 6 peräkkäistä 8-tavuista mittausta (48 tavua = 96 hex-merkkiä).
    // Pilkotaan se 6:een 16-merkkiseen osaan.
    const SECTION_SIZE = 16;
    const SECTION_COUNT = 6;
    const sections: string[] = []; // taulukko johon tulee pilkotut mittaukset
    for (let i = 0; i < SECTION_COUNT; i++) {
      sections.push(payload.slice(i * SECTION_SIZE, i * SECTION_SIZE + SECTION_SIZE));
    }

    // Päivämäärä otetaan Netmoren aikaleimasta kerran — sama kaikille yhden viestin mittauksille.
    // Jos aikaleimaa ei ole, käytetään nykyhetkeä Date() moduulista.
    const date = (msg?.Time ?? new Date().toISOString()).slice(0, 10); // YYYY-MM-DD

    // Ensimmäinen mittaus määrittää ajankohdan ja sijainnin säähakua varten.
    let firstLoc: { lat: number, lon: number };
    try {
      firstLoc = getLocationFromPayload(sections[0]);
    } catch {
      context.log("Ensimmäisen mittauksen sijainnin purku epäonnistui");
      return { status: 400, body: "Virheellinen payload" };
    }
    const firstTime = getTimeFromPayload(sections[0]);
    if (firstTime === null) {
      context.log("Ensimmäisen mittauksen ajan purku epäonnistui");
      return { status: 400, body: "Virheellinen payload" };
    }
    // Tarkistetaan ensin laitekohtainen sääcache. Jos edellisestä hausta on alle 15 min, käytetään cachen tietoja eikä kutsuta Open-Meteoa ollenkaan.
    let weather: any = null;
    const cached = weatherCache.get(devEui);
    const now = Date.now();
    if (cached && (now - cached.fetchedAt) < CACHE_TTL_MS) {
      weather = cached.weather;
      const ageSeconds = Math.floor((now - cached.fetchedAt) / 1000); // lasketaan cachen ikä sekunteina. Tämä on vain loggausta varten
      context.log(`Käytetään cachen säätietoja laitteelle ${devEui} (ikä ${ageSeconds}s)`);
    } else {
      // Muodostetaan aikaleima 15 minuutin tarkkuudella, joka on Open-Meteon minutely_15 vaatimuksena.
      const [fh, fm] = firstTime.split(':').map(Number);
      const payloadHour = String(fh).padStart(2, '0'); // padStart lisää tarvittaessa etunollan, jotta saadaan aina 2 numeroa
      const roundedMin = String(Math.floor(fm / 15) * 15).padStart(2, '0'); // pyöristetään alas lähimpään 15 min. Muuten open meteo antaa virheen
      const isoMinute = `${date}T${payloadHour}:${roundedMin}`; // YYYY-MM-DDTHH:MM muoto

      // Muodostetaan Open-Meteo apin URL.
      const url =
        `https://api.open-meteo.com/v1/forecast` +
        `?latitude=${firstLoc.lat}` +
        `&longitude=${firstLoc.lon}` +
        `&minutely_15=temperature_2m,wind_speed_10m,precipitation` +
        `&timezone=UTC` +
        `&start_minutely_15=${isoMinute}` +
        `&end_minutely_15=${isoMinute}`;

      // Cache on vanhentunut tai sitä ei ole. Lähetetään URL-pyyntö sääpalveluun, yritetään enintään 3 kertaa.
      // Jos kaikki yritykset epäonnistuvat, weather jää null:ksi ja sääkentät tallennetaan null-arvoina.
      for (let attempt = 1; attempt <= 3; attempt++) {
        try {
          // fetch on Node.js sisäänrakennettu funktio HTTP-pyyntöjen tekemiseen. Se palauttaa Promise-olion, jolloin voidaan käsitellä asynkronisesti.
          // Tässä odotetaan vastauksen saapumista ja tallennetaan se response-muuttujaan.
          // AbortController katkaisee haun 3 sekunnin jälkeen, jotta 3 yritystä mahtuu Netmoren 10s ikkunaan
          const controller = new AbortController();
          const timeout = setTimeout(() => controller.abort(), 3000);
          const response = await fetch(url, { signal: controller.signal });
          clearTimeout(timeout);
          if (!response.ok) {
            context.log(`Weather API virhe (yritys ${attempt}): ${response.status} ${response.statusText}`);
            continue;
          }
          // response.json palauttaa asynkronisesti objektin, joka sisältää pyydetyt säätiedot.
          const json = await response.json();
          // Katsotaan, että saatiin weather-objekti
          if (!json.minutely_15 || typeof json.minutely_15 !== 'object') {
            context.log(`Virheellinen weather-vastaus (yritys ${attempt})`);
            continue;
          }
          weather = json;
          break;
        } catch (error) {
          context.log(`Weather API kutsu epäonnistui (yritys ${attempt})`, error);
        }
      }
      if (weather === null) {
        context.log("Säätiedot tallennettiin null-arvoilla, koska API ei vastannut kolmella yrityksellä");
      } else {
        // Tallennetaan onnistunut haku laitekohtaiseen cacheen, jotta seuraavat samalta laitteelta tulevat mittaukset voivat käyttää sitä 15 minuuttia.
        weatherCache.set(devEui, { weather, fetchedAt: Date.now() });
        context.log(`Säätiedot haettiin ja tallennettiin cacheen laitteelle ${devEui}`);
      }
    }

    // Käydään seuraavaksi jokainen mittaus läpi ja rakennetaan enriched-lista.
    const enrichedDataList: object[] = []; // <---- TODO: määrittele tarkemmin kentät ja tyypit, joka vastaa MongoDB:n rakennetta. Se on vähän niin kuin ts:n idea. Nyt mitkä vain tyypit pääsevät läpi

    for (let i = 0; i < sections.length; i++) {
      const section = sections[i];

      // Puretaan ensin sijainti payloadista.
      let lat: number;
      let lon: number;
      try {
        ({ lat, lon } = getLocationFromPayload(section));
      } catch {
        context.log(`Mittauksen ${i}: sijainnin purku epäonnistui, ohitetaan`);
        continue;
      }

      // Puretaan aika payloadista ja muutetaan Unix-ajaksi
      let unixTime: number;
      let time: string;
      try {
        const result = getTimeFromPayload(section);
        if (result === null) throw new Error("null");
        // Päivämäärä + aika yhdistetään ISO-muotoon ja muunnetaan Unix-ajaksi millisekunteina.
        // Sensori tallentaa UTC-aikaa, joten käytetään Z-suffiksia ja saadaan oikea unixTs.
        const utcDate = new Date(`${date}T${result}Z`);
        unixTime = utcDate.getTime();
        // Muodostetaan luettava aikaleima Suomen aikaan muunnettuna (DD-MM-YYYY HH:MM:SS)
        const parts = new Intl.DateTimeFormat('fi-FI', {
          timeZone: 'Europe/Helsinki',
          day: '2-digit',
          month: '2-digit',
          year: 'numeric',
          hour: '2-digit',
          minute: '2-digit',
          second: '2-digit',
          hour12: false
        }).formatToParts(utcDate);
        const getPart = (type: string) => parts.find(p => p.type === type)?.value ?? '';
        time = `${getPart('day')}-${getPart('month')}-${getPart('year')} ${getPart('hour')}:${getPart('minute')}:${getPart('second')}`;
      } catch {
        context.log(`Mittauksen ${i}: ajan purku epäonnistui, ohitetaan`);
        continue;
      }

      // Haetaan pöly payloadista
      let dust: number;
      try {
        const d = getDustFromPayload(section);
        if (d === null) throw new Error("null");
        dust = d;
      } catch {
        context.log(`Mittauksen ${i}: pölyn purku epäonnistui, ohitetaan`);
        continue;
      }

      // Haetaan kosteus payloadista
      let humidity: number;
      try {
        const h = getHumidityFromPayload(section);
        if (h === null) throw new Error("null");
        humidity = h;
      } catch {
        context.log(`Mittauksen ${i}: kosteuden purku epäonnistui, ohitetaan`);
        continue;
      }

      // Rakennetaan "enriched" payload, joka sisältää Mopsi-datan lisäksi säätiedot.
      // Tämä on se muoto, joka lopulta tallennetaan MongoDB:hen Azuren queue:n kautta.
      enrichedDataList.push({
        mopsi: PROJECT_ID,
        device: devEui,
        time,
        unixTs: unixTime,
        lat: Number(lat.toFixed(5)),
        lon: Number(lon.toFixed(5)),
        dust,
        humidity,
        temperature: weather?.minutely_15.temperature_2m[0] ?? null,
        wind_speed: weather ? Math.round((weather.minutely_15.wind_speed_10m[0] / 3.6) * 10) / 10 : null,
        rain: weather?.minutely_15.precipitation[0] ?? null,
      });
      context.log(`Mittaus ${i + 1}/6 purettu ja lisätty jonoon: lat=${lat.toFixed(5)}, lon=${lon.toFixed(5)}, time=${time}, dust=${dust}, humidity=${humidity}`);
    }

    if (enrichedDataList.length === 0) {
      context.log("Yhtään mittausta ei voitu purkaa");
      return { status: 400, body: "Yhtään mittausta ei voitu purkaa" };
    }

    // Työnnetään kaikki mittaukset Azuren queue härveliin
    // .map(e => JSON.stringify(e)) muuttaa jokaisen objektin JSON muotoon.
    try {
      context.extraOutputs.set(outQueue, enrichedDataList.map(e => JSON.stringify(e)));
    } catch (error) {
      context.log("Queue-toiminto epäonnistui", error);
      return { status: 500, body: "Datan tallentaminen epäonnistui" };
    }

    payloadList.push({ devEui, payload }); // <-- Lisätään uusi payload listaan objektina vasta onnistuneen queue-pushin jälkeen
    //  if (payloadList.length > MAX_PAYLOAD_LIST_SIZE) {
    //  payloadList.shift(); // Poistaa vanhimman alkion listanalusta
    //}

    return {
      status: 200,
      jsonBody: enrichedDataList
    };
  } finally {
    // Poistetaan inProcess-merkintä aina, onnistuipa käsittely tai ei. Näin Netmoren retry voi tulla
    // uudelleen käsittelyyn, jos esim. queue-push epäonnistui tai payload-purku heitti virheen.
    inProcess.delete(dedupeKey);
  }
}

// Tällä koodi rekisteröidään Azuren Functions -ympäristöön
app.http('processMopsiBinaryAndAddWeather', {
  methods: ['POST'],
  authLevel: 'anonymous',
  handler: processMopsiBinaryAndAddWeather,
  extraOutputs: [outQueue],
});

// --- Apufunktiot ---------------------------------------------------------------------------------------------------

// Muodostaa 8-tavuisen Uint8Arrayn hex-jonosta. Sama kuin C-koodin unsigned char data[8] = {0};
function payloadBytes(payload: string): Uint8Array {
  const intArr = new Uint8Array(8);
  for (let i = 0; i < 8; i++) {
    intArr[i] = parseInt(payload.slice(i * 2, i * 2 + 2), 16);
  }
  return intArr;
}

// Muodostaa unsigned 32-bit BigEndian-luvun neljästä tavusta
function data32Bit(b0: number, b1: number, b2: number, b3: number): number {
  return ((b0 << 24) | (b1 << 16) | (b2 << 8) | b3) >>> 0; // Bittisiirtojen jälkeen Or-operaatio yhdistää tavut yhdeksi pötköksi ja >>> 0 varmistaa, että tulos on unsigned
}

// Puretaan sijainti hexajonosta (dataprotokolla8)
// lat: tavut 0–3 (17 bittiä, offset +590000, yksikkö astetta×10000)
// lon: tavut 1–4 (17 bittiä, offset +190000, yksikkö astetta×10000)
function getLocationFromPayload(payload: string): { lat: number, lon: number } {
  try {
    const b = payloadBytes(payload);
    const lat2 = (data32Bit(b[0], b[1], b[2], b[3]) >>> 15) & 0x1FFFF; // Kutsutaan data32Bit-funktiota, joka yhdistää tavut 0-3 yhdeksi 32-bittiseksi luvuksi, sitten oikealle 15 bittiä ja maskataan 17 bitillä
    const lon2 = (data32Bit(b[1], b[2], b[3], b[4]) >>> 6)  & 0x1FFFF;
    const lat = (lat2 + 590000) / 10000;
    const lon = (lon2 + 190000) / 10000;
    if (isNaN(lat) || isNaN(lon)) throw new Error("Virheelliset koordinaatit");
    if (lat2 === 0) throw new Error("Latitudi on nolla (tyhjä mittaus), ohitetaan");
    return { lat, lon };
  } catch (error) {
    throw new Error(`Sijainnin purkaminen epäonnistui: ${error}`);
  }
}

// Puretaan aika hexajonosta (dataprotokolla8)
// Tavut 4–7, 16 bittiä, kerrotaan kahdella → sekunteja päivän alusta
function getTimeFromPayload(payload: string): string | null {
  try {
    const b = payloadBytes(payload);
    const seconds = ((data32Bit(b[4], b[5], b[6], b[7]) >>> 14) & 0xFFFF) * 2;
    const h = Math.floor(seconds / 3600);
    const m = Math.floor((seconds % 3600) / 60);
    const s = seconds % 60;
    return `${String(h).padStart(2, '0')}:${String(m).padStart(2, '0')}:${String(s).padStart(2, '0')}`;
  } catch (error) {
    return null;
  }
}

// Puretaan pölyisyys hexajonosta (dataprotokolla8)
// Tavut 4–7, 8 bittiä
function getDustFromPayload(payload: string): number | null {
  try {
    const b = payloadBytes(payload);
    return (data32Bit(b[4], b[5], b[6], b[7]) >>> 6) & 0xFF;
  } catch (error) {
    return null;
  }
}

// Puretaan kosteus hexajonosta (dataprotokolla8)
// Tavut 4–7, 6 bittiä, offset +37% (arvo 0 = kosteus < 37%)
function getHumidityFromPayload(payload: string): number | null {
  try {
    const b = payloadBytes(payload);
    const moist2 = data32Bit(b[4], b[5], b[6], b[7]) & 0x3F;
    return moist2 === 0 ? 0 : moist2 + 37;
  } catch (error) {
    return null;
  }
}
