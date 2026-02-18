import { app, HttpRequest, output, InvocationContext } from "@azure/functions";

type RequestBody = {
  devEui?: string;
  payload?: string;
};

// Kovakoodatut muuttujat testausta varten
const DEFAULT_ID = 'DevEui_ei_ole_tiedossa';
// Muhoksen testikoordinaatit
const DEFAULT_LAT = 64.8087;
const DEFAULT_LON = 25.9967;

// Queue-output binding
const outQueue = output.storageQueue({
  queueName: "weather-ingest",          // luo/valitse jonon nimi
  connection: "AzureWebJobsStorage",    // käyttää local.settings.json / Azure App Settings
});

// Funktio, joka ottaa vastaan pyynnön, käsittelee sen ja palauttaa oikean vastauksen
async function getWeatherData(req: HttpRequest, context: InvocationContext) {

  // Huom: req.text() lukee bodyn kerran -> ÄLÄ käytä req.json() tämän jälkeen.
  const rawBody = await req.text();

  let parsed: any;
  try {
    parsed = JSON.parse(rawBody);
  } catch (e) {
    context.log("Body is not valid JSON");
    // Palautetaan heti, jotta curl/Netmore ei jää jumiin
    return { status: 400, body: "Invalid JSON" };
  }

  // Netmore lähettää kai arrayn, jossa on 1 objekti
  const msg = Array.isArray(parsed) ? parsed[0] : parsed;

  const uplink = msg.DevEUI_uplink  //Puretaan DevEUI_uplink kerros pois

  const devEui = uplink?.DevEUI ?? DEFAULT_ID;
  const payload = uplink?.payload_hex;

  context.log("Testi devEui:", devEui);
  context.log("Testi payload:", payload);


  // HUOM: Tämä oli aiemmin req.json() -pohjainen, mutta koska yllä käytetään req.text(), body on jo luettu.
  const body: RequestBody = { devEui, payload };

  /*
  // Käytä Muhosta, jos pyyntö ei sisällä koordinaatteja
  const lat = typeof body.lat === "number" ? body.lat : DEFAULT_LAT;
  const lon = typeof body.lon === "number" ? body.lon : DEFAULT_LON;
  */

  let lat: number;
  let lon: number;

  if (!body.payload || typeof body.payload !== "string") {
    context.log("Ei payloadia tai payload ei ole merkkijono");
    return { status: 400, body: "Payload puuttuu" };
  }

  ({ lat, lon } = getLocationFromHex(body.payload));

  // Tässä kootaan URL-pyyntö
  const url =
    `https://api.open-meteo.com/v1/forecast` +
    `?latitude=${lat}` +
    `&longitude=${lon}` +
    `&current=temperature_2m,wind_speed_10m` +
    `&hourly=precipitation` +
    `&timezone=UTC` +
    `&start_hour=2026-02-16T12:00` +
    `&end_hour=2026-02-16T12:00`;

  // Tässä lähetetään URL-pyyntö sääpalveluun
  const weather = await fetch(url).then(r => r.json());

  // Rakennetaan "enriched" payload. 
  const enriched = {
    device: body.devEui ?? "unknown",
    ts: getTimeFromHex(body.payload),
    lat: Number(lat.toFixed(4)), // Muutetaan merkkijonoksi neljän desimaalin tarkkuudella
    lon: Number(lon.toFixed(4)),
    dust: getDustFromHex(body.payload),
    humidity: getHumidityFromHex(body.payload),
    temperature: weather.current.temperature_2m,
    wind_speed: weather.current.wind_speed_10m,
    rain: weather.hourly.precipitation
  };

  // Työnnetään data Azuren queue härveliin
  context.extraOutputs.set(outQueue, [JSON.stringify(enriched)]);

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
  const lat = parseInt(payload.slice(0, 8), 16) / 100000;
  const lon = parseInt(payload.slice(8, 16), 16) / 100000;
  return { lat, lon };
}


// Puretaan aika hexajonosta
function getTimeFromHex(payload: string) {
  const seconds = parseInt(payload.slice(16, 24), 16);
  const h = Math.floor(seconds / 3600);
  const m = Math.floor((seconds % 3600) / 60);
  const s = seconds % 60;
  return `${h}:${m}:${s}`
}


// Puretaan pölyisyys hexajonosta
function getDustFromHex(payload: string) {
  return parseInt(payload.slice(24, 26), 16);
}


function getHumidityFromHex(payload: string) {
  return parseInt(payload.slice(26, 28), 16);
}