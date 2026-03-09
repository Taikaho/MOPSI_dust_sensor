import { app, HttpRequest, output, InvocationContext } from "@azure/functions";

type RequestBody = {
  devEui: string;
  payload: string;
};

// MongoDB:n vaatimaa otsikkoa varten
const PROJECT_ID = 1

// Queue-output binding
const outQueue = output.storageQueue({
  queueName: "mopsi-decoded-and-riched-data",   // luo/valitse jonon nimi
  connection: "AzureWebJobsStorage",    // käyttää local.settings.json / Azure App Settings
});

// Funktio, joka ottaa vastaan pyynnön, käsittelee sen ja palauttaa oikean vastauksen
async function processMopsiBinaryAndAddWeather(req: HttpRequest, context: InvocationContext) {

  // Luetaan HTTP pyyntö ja tallennetaan "raakatekstiksi".
  const rawBody = await req.text();

  let parsed: any;
  try {
    parsed = JSON.parse(rawBody);
  } catch (e) {
    context.log("Body is not valid JSON");
    return { status: 400, body: "Invalid JSON" }; // Palautetaan heti, jotta curl/Netmore ei jää jumiin
  }

  // Netmore lähettää objektin { DevEUI_uplink: { DevEUI: string, payload_hex: string } }
  const msg = parsed.DevEUI_uplink;
  const devEui = msg?.DevEUI ?? "DevEui_ei_ole_tiedossa";
  const payload = msg?.payload_hex ?? "payloadia_ei_saatu";

  // Tallennetaan body-objektiin devEui ja payload, jotta ne voidaan käyttää myöhemmin
  const body: RequestBody = { devEui: devEui, payload: payload };

  let lat: number;
  let lon: number;

  ({ lat, lon } = getLocationFromPayload(body.payload));
  if (isNaN(lat) || isNaN(lon)) {
    context.log("Virheelliset koordinaatit payload:ista");
    return { status: 400, body: "Virheelliset koordinaatit" };
  }


  // Tässä kootaan URL-pyyntö sääpalveluun, joka hakee säätiedot koordinaattien ja ajankohdan perusteella
  const deviceTime = msg?.Time ?? new Date().toISOString();
  const isoHour = deviceTime.slice(0, 13); // YYYY-MM-DDTHH muoto

  const url =
    `https://api.open-meteo.com/v1/forecast` +
    `?latitude=${lat}` +
    `&longitude=${lon}` +
    `&hourly=temperature_2m,wind_speed_10m,precipitation` +
    `&timezone=UTC` +
    `&start_hour=${isoHour}:00` +
    `&end_hour=${isoHour}:00`;

  // Tässä lähetetään URL-pyyntö sääpalveluun
  let weather: any;
  try {
    const response = await fetch(url);
    if (!response.ok) {
      context.log(`Weather API virhe: ${response.status} ${response.statusText}`);
      return { status: 502, body: `Sää-API virhe: ${response.status}` };
    }
    weather = await response.json(); //responce.json palauttaa objektin, joka sisältää mm. current ja hourly osiot, joista saadaan lämpötilan, tuulen nopeuden ja sateen määrän
    
    // Validoidaan weather-objekti
    if (!weather.hourly || typeof weather.hourly !== 'object') {
      context.log("Virheellinen weather-vastaus");
      return { status: 502, body: "Säätietoja ei saatu" };
    }
  } catch (error) {
    context.log("Weather API kutsu epäonnistui", error);
    return { status: 502, body: "Sää-palvelun yhteys epäonnistui" };
  }

  // Rakennetaan "enriched" payload
  const time = getTimeFromPayload(body.payload);
  const dust = getDustFromPayload(body.payload);
  const humidity = getHumidityFromPayload(body.payload);
  
  if (time === null || dust === null || humidity === null) {
    context.log("Virhe heksa-datan purkamisessa");
    return { status: 400, body: "Virheellinen aika, pöly tai kosteus" };
  }
  
  const enriched = {
    mopsi: PROJECT_ID,
    device: body.devEui,
    ts: time,
    lat: Number(lat.toFixed(5)),
    lon: Number(lon.toFixed(5)),
    dust,
    humidity,
    temperature: weather.hourly.temperature_2m[0],
    wind_speed: weather.hourly.wind_speed_10m[0],
    rain: weather.hourly.precipitation[0] ?? null
  };

  // Työnnetään data Azuren queue härveliin
  try {
    context.extraOutputs.set(outQueue, [JSON.stringify(enriched)]);
  } catch (error) {
    context.log("Queue-toiminto epäonnistui", error);
    return { status: 500, body: "Datan tallentaminen epäonnistui" };
  }

  return {
    status: 200,
    jsonBody: enriched
  };
}

// Tällä funktio rekisteröidään Azureen
app.http('processMopsiBinaryAndAddWeather', {
  methods: ['POST'],
  authLevel: 'anonymous',
  handler: processMopsiBinaryAndAddWeather,
  extraOutputs: [outQueue],
});


// Muodostaa 8-tavuisen Uint8Arrayn hex-jonosta. Sama kuin C-koodin unsigned char data[8] = {0};
function payloadBytes(payload: string): Uint8Array {
  const b = new Uint8Array(8);
  for (let i = 0; i < 8; i++) b[i] = parseInt(payload.slice(i * 2, i * 2 + 2), 16);
  return b;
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
    return `${h}:${String(m).padStart(2, '0')}:${String(s).padStart(2, '0')}`;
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