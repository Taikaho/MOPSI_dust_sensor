import { app, HttpRequest, output, InvocationContext } from "@azure/functions";

type RequestBody = {
  devEui: string;
  payload: string;
};

// Kovakoodatut muuttujat testausta varten
// Muhoksen testikoordinaatit
const PROJECT_ID = 1
//const DEFAULT_LAT = 64.8087;
//const DEFAULT_LON = 25.9967;

// Queue-output binding
const outQueue = output.storageQueue({
  queueName: "weather-ingest",          // luo/valitse jonon nimi
  connection: "AzureWebJobsStorage",    // käyttää local.settings.json / Azure App Settings
});

// Funktio, joka ottaa vastaan pyynnön, käsittelee sen ja palauttaa oikean vastauksen
async function getWeatherData(req: HttpRequest, context: InvocationContext) {

  // Luetaan HTTP pyyntö ja tallennetaan "raakatekstiksi".
  const rawBody = await req.text();

  let parsed: any;
  try {
    parsed = JSON.parse(rawBody);
  } catch (e) {
    context.log("Body is not valid JSON");
    // Palautetaan heti, jotta curl/Netmore ei jää jumiin
    return { status: 400, body: "Invalid JSON" };
  }

  // Netmore lähettää kai arrayn, jossa on 1 objekti. Tarkistetaan, onko array ja otetaan ensimmäinen objekti, muuten käytetään suoraan parsed-objektia.
  const msg = Array.isArray(parsed) ? parsed[0] : parsed;

  const uplink = msg.DevEUI_uplink  //Puretaan DevEUI_uplink kerros pois

  const devEui = uplink?.DevEUI ?? "DevEui_ei_ole_tiedossa";
  const payload = uplink?.payload_hex;

  context.log("Testi devEui:", devEui);
  context.log("Testi payload:", payload);


  // yllä käytetään req.text() ja body on jo luettu.
  const body: RequestBody = { devEui, payload };

  /*
  // Käytä Muhosta, jos pyyntö ei sisällä koordinaatteja
  const lat = typeof body.lat === "number" ? body.lat : DEFAULT_LAT;
  const lon = typeof body.lon === "number" ? body.lon : DEFAULT_LON;
  */

  let lat: number;
  let lon: number;

  // Tarkistetaan, että payload on olemassa ja on merkkijono
  if (!body.payload || typeof body.payload !== "string") {
    context.log("Ei payloadia tai payload ei ole merkkijono");
    return { status: 400, body: "Payload puuttuu" };
  }

  // Tarkistetaan payload:in pituus (vähintään 29 heksella = 29*4 bittiä)
  //if (body.payload.length < 29) {
  //  context.log("Payload liian lyhyt", body.payload.length);
  //  return { status: 400, body: "Payload liian lyhyt" };
 // }

  ({ lat, lon } = getLocationFromHex(body.payload));
  if (isNaN(lat) || isNaN(lon)) {
    context.log("Virheelliset koordinaatit payload:ista");
    return { status: 400, body: "Virheelliset koordinaatit" };
  }

  // Tässä kootaan URL-pyyntö
  const now = new Date();
  const isoDate = now.toISOString().split('T')[0]; // YYYY-MM-DD muoto
  
  const url =
    `https://api.open-meteo.com/v1/forecast` +
    `?latitude=${lat}` +
    `&longitude=${lon}` +
    `&current=temperature_2m,wind_speed_10m` +
    `&hourly=precipitation` +
    `&timezone=UTC` +
    `&start_hour=${isoDate}T00:00` +
    `&end_hour=${isoDate}T23:59`;

  // Tässä lähetetään URL-pyyntö sääpalveluun
  let weather: any;
  try {
    const response = await fetch(url);
    if (!response.ok) {
      context.log(`Weather API virhe: ${response.status} ${response.statusText}`);
      return { status: 502, body: `Sää-API virhe: ${response.status}` };
    }
    weather = await response.json();
    
    // Validoidaan weather-objekti
    if (!weather.current || typeof weather.current !== 'object') {
      context.log("Virheellinen weather-vastaus");
      return { status: 502, body: "Virheellinen sää-vastaus" };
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
    return { status: 400, body: "Virheellinen payload-data" };
  }
  
  // Haetaan sade mittaushetkellä (tunti payload:n ajasta)
  const hour = parseInt(time.split(':')[0], 10);
  const rainfall = weather.hourly.precipitation[hour] ?? null;
  
  const enriched = {
    mopsi: PROJECT_ID,
    device: body.devEui,
    ts: time,
    lat: Number(lat.toFixed(5)),
    lon: Number(lon.toFixed(5)),
    dust,
    humidity,
    temperature: weather.current.temperature_2m,
    wind_speed: weather.current.wind_speed_10m,
    rain: rainfall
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
app.http('getWeatherData', {
  methods: ['POST'],
  authLevel: 'anonymous',
  handler: getWeatherData,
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
    const dust = parseInt(payload.slice(24, 28), 16);
    return isNaN(dust) ? null : dust;
  } catch (error) {
    return null;
  }
}

// Puretaan kosteus hexajonosta
function getHumidityFromHex(payload: string): number | null {
  try {
    const humidity = parseInt(payload.slice(28, 30), 16);
    return isNaN(humidity) ? null : humidity;
  } catch (error) {
    return null;
  }
}