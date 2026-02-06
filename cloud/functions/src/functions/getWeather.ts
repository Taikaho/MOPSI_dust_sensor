import { app, HttpRequest, output, InvocationContext } from "@azure/functions";

type RequestBody = {
  deviceId?: string;
  lat?: number;   // <-- kysymerkit tarkoittaa valinnaista muuttujaa. Korjaa lopilliseen tarkat muuttujat
  lon?: number;   
};

// Kovakoodatut muuttujat testausta varten
const DEFAULT_ID = 'test123'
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

  // Tässä on varmistus, jos body sattuu olemaan epäkelpo. Saadaan edes jokin vastaus, jos haetaan CURL:lla
  let body: RequestBody = {};
    try {
  body = (await req.json()) as RequestBody;
    } catch (e) {
      context.log("invalid JSON body, using defaults");
      body = {};
  }   

  // Käytä Muhosta, jos pyyntö ei sisällä koordinaatteja
  const lat = typeof body.lat === "number" ? body.lat : DEFAULT_LAT;
  const lon = typeof body.lon === "number" ? body.lon : DEFAULT_LON;

  // Tässä kootaan URL-pyyntö
  const url =
    `https://api.open-meteo.com/v1/forecast` +
    `?latitude=${lat}` +
    `&longitude=${lon}` +
    `&current=temperature_2m,relative_humidity_2m,wind_speed_10m` +
    `&timezone=auto`;

  // Tässä lähetetään URL-pyyntö sääpalveluun
  const weather = await fetch(url).then(r => r.json());

  // Rakennetaan "enriched" payload. Pitäisi olla influxDB ystävällinen
  const enriched = {
    // Tagit
    device: body.deviceId ?? "unknown",
    lat: Number(lat.toFixed(4)), // Muutetaan merkkijonoksi neljän desimaalin tarkkuudella
    lon: Number(lon.toFixed(4)),

    // Fields
    temperature_2m: weather.current.temperature_2m,
    humidity_2m: weather.current.relative_humidity_2m,
    wind_speed_10m: weather.current.wind_speed_10m,

    // Aika
    ts: new Date().toISOString()
};
  // Tämä on diagnostiikkaa varten
  context.log("Jonottava viesti:", JSON.stringify(enriched));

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
