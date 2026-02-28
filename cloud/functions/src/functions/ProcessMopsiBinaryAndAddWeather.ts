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

  ({ lat, lon } = getLocationFromHex(body.payload));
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
  const time = getTimeFromHex(body.payload);
  const dust = getDustFromHex(body.payload);
  const humidity = getHumidityFromHex(body.payload);
  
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


// Puretaan sijainti hexajonosta
function getLocationFromHex(payload: string): { lat: number, lon: number } {
  try {
    const lat = parseInt(payload.slice(0, 8), 16) / 100000;
    const lon = parseInt(payload.slice(8, 16), 16) / 100000;
    
    if (isNaN(lat) || isNaN(lon)) {
      throw new Error("Virheelliset koordinaatit");
    }
    
    return { lat, lon };
  } catch (error) {
    throw new Error(`Sijainnin purkaminen epäonnistui: ${error}`);
  }
}

// Puretaan aika hexajonosta
function getTimeFromHex(payload: string): string | null {
  try {
    const seconds = parseInt(payload.slice(16, 24), 16);
    
    if (isNaN(seconds)) {
      return null;
    }
    
    const h = Math.floor(seconds / 3600);
    const m = Math.floor((seconds % 3600) / 60);
    const s = seconds % 60;
    return `${h}:${m}:${s}`;
  } catch (error) {
    return null;
  }
}

// Puretaan pölyisyys hexajonosta
function getDustFromHex(payload: string): number | null {
  try {
    const dust = parseInt(payload.slice(24, 26), 16);
    return isNaN(dust) ? null : dust;
  } catch (error) {
    return null;
  }
}

// Puretaan kosteus hexajonosta
function getHumidityFromHex(payload: string): number | null {
  try {
    const humidity = parseInt(payload.slice(26, 28), 16);
    return isNaN(humidity) ? null : humidity;
  } catch (error) {
    return null;
  }
}