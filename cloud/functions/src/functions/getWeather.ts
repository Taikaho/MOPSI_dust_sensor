import { app, HttpRequest, output, InvocationContext } from "@azure/functions";
import { timeStamp } from "console";

/*
type RequestBody = {
  deviceId?: string;
  lat?: number;   // <-- kysymerkit tarkoittaa valinnaista muuttujaa. Korjaa lopilliseen tarkat muuttujat
  lon?: number;   
};
*/

type RequestBody = {
  deviceId?: string;
  payloadHex?: string;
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


  /*
  // Käytä Muhosta, jos pyyntö ei sisällä koordinaatteja
  const lat = typeof body.lat === "number" ? body.lat : DEFAULT_LAT;
  const lon = typeof body.lon === "number" ? body.lon : DEFAULT_LON;
*/

  let lat: number;
  let lon: number;
  ({lat, lon} = getLocationFromHex(body.payloadHex));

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

  // Rakennetaan "enriched" payload. Pitäisi olla influxDB ystävällinen
  const enriched = {
    device: body.deviceId ?? "unknown",
    ts: getTimeFromHex(body.payloadHex),
    lat: Number(lat.toFixed(4)), // Muutetaan merkkijonoksi neljän desimaalin tarkkuudella
    lon: Number(lon.toFixed(4)),
    dust: getDustFromHex(body.payloadHex),
    humidity: getHumidityFromHex(body.payloadHex),
    temperature: weather.current.temperature_2m,
    wind_speed: weather.current.wind_speed_10m,
    rain: weather.hourly.precipitation

    // Aika
    //ts: new Date().toISOString()
};
  // Tämä on diagnostiikkaa varten
  //context.log("Jonottava viesti:", JSON.stringify(enriched));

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
function getLocationFromHex(payloadHex: string): {lat: number, lon: number}  {
  // otetaan merkkijonon 8 ensimmäistä merkkiä. Muutetaan jono hexasta integeriksi. Siirretään lopuksi desimaalia oikeaan kohtaan
  const lat = parseInt(payloadHex.slice(0, 8), 16) / 100000; 
  // otetaan merkkijonon seuraavat 8 merkkiä ja tehdään samat temput, kuin edellisessä
  const lon = parseInt(payloadHex.slice(8, 16), 16) / 100000;

  return {lat, lon};
}


// Puretaan aika hexajonosta
function getTimeFromHex(payloadHex: string){
  const seconds = parseInt(payloadHex.slice(16, 24), 16);
  // floor pyöristää alimpaan kokonaislukuun
  const h = Math.floor(seconds / 3600);
  const m = Math.floor((seconds % 3600) / 60);
  const s = seconds % 60;
  return `${h}:${m}:${s}`
}


// Puretaan pölyisyys hexajonosta
function getDustFromHex(payloadHex: string) {
  return parseInt(payloadHex.slice(24, 26), 16);
}


function getHumidityFromHex(payloadHex: string) {
  return parseInt(payloadHex.slice(26, 28), 16);
}