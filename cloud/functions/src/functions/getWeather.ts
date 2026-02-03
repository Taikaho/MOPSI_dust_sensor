import { app, HttpRequest } from "@azure/functions";

type RequestBody = {
  deviceId?: string;
  lat?: number;   // <-- kysymerkit tarkoittaa valinnaista muuttujaa. Korjaa lopilliseen tarkat muuttujat
  lon?: number;   
};

// Muhoksen testikoordinaatit
const DEFAULT_LAT = 64.8087;
const DEFAULT_LON = 25.9967;

// Funktio, joka ottaa vastaan pyynnön, käsittelee sen ja palauttaa oikean vastauksen
async function getWeatherData(req: HttpRequest) {

  const body = (await req.json()) as RequestBody;

  // Käytä Muhosta, jos pyyntö ei sisällä koordinaatteja
  const lat = typeof body.lat === "number" ? body.lat : DEFAULT_LAT;
  const lon = typeof body.lon === "number" ? body.lon : DEFAULT_LON;

  const url =
    `https://api.open-meteo.com/v1/forecast` +
    `?latitude=${lat}` +
    `&longitude=${lon}` +
    `&current=temperature_2m,relative_humidity_2m,wind_speed_10m` +
    `&timezone=auto`;

  const weather = await fetch(url).then(r => r.json());

  return {
    status: 200,
    jsonBody: {
      device: body.deviceId ?? "unknown",
      lat,
      lon,
      weather
    }
  };
}

// Tällä funktio rekisteröidään Azureen
app.http('getWeatherData', {
  methods: ['GET', 'POST'],
  authLevel: 'anonymous',
  handler: getWeatherData
});
