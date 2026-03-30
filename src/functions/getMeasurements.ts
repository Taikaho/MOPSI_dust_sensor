import { app, HttpRequest, HttpResponseInit, InvocationContext } from "@azure/functions";
import { CosmosClient } from "@azure/cosmos";

/* apufunktio ympäristömuuttujille */
function requireEnv(name: string): string {
  const v = process.env[name];
  if (!v) throw new Error(`Missing env var: ${name}`);
  return v;
}

const COSMOS_CONN = requireEnv("COSMOS_CONN");
const DB_NAME = requireEnv("COSMOS_DB");
const CONTAINER_NAME = requireEnv("COSMOS_CONTAINER");

const client = new CosmosClient(COSMOS_CONN);
const container = client.database(DB_NAME).container(CONTAINER_NAME);

export async function getMeasurements(
  request: HttpRequest,
  context: InvocationContext
): Promise<HttpResponseInit> {

  // Luetaan dashboardin valinnat
  const mode = request.query.get("mode");
  const device = request.query.get("device");
  
  // Grafanan time picker (ms)
  const fromMsStr = request.query.get("from");
  const toMsStr = request.query.get("to");

  // Muunnetaan Cosmos _ts (sekunnit) -muotoon
  const fromSec = fromMsStr ? Math.floor(Number(fromMsStr) / 1000) : undefined;
  const toSec = toMsStr ? Math.floor(Number(toMsStr) / 1000) : undefined;

  // Rakennetaan Cosmos DB query dashboardin valintojen mukaan
  let querySpec;
  
 /* Valittuna: Laite ja Device (tietty) on valittu haetaan kyseisen laitteen dataa tietyllä aikavälillä
    Valittuna: Aika   haetaan kaikkien laitteiden data tietyllä aikavälillä */
 if (mode === "Laite" && device) {
  let query = `
    SELECT TOP 500
      c.device,
      c.lat,
      c.lon,
      c.temperature,
      c.humidity,
      c.dust,
      c.wind_speed,
      c.rain,
      c.unixTs,
      c.time,
      c._ts
    FROM c
    WHERE c.device = @device
  `;

  const parameters: { name: string; value: any }[] = [
    { name: "@device", value: device }
  ];

  // Aikarajaus jos from/to on annettu
  if (fromSec !== undefined) {
    query += ` AND c.unixTs >= @from`;
    parameters.push({ name: "@from", value: fromSec });
  }

  if (toSec !== undefined) {
    query += ` AND c.unixTs <= @to`;
    parameters.push({ name: "@to", value: toSec });
  }

  query += ` ORDER BY c.unixTs DESC`;
  querySpec = { query, parameters };

}  else if (mode === "Aika" && device) {

  let query = `
    SELECT TOP 500
      c.device,
      c.lat,
      c.lon,
      c.unixTs,
      c.temperature,
      c.humidity,
      c.dust,
      c.wind_speed,
      c.rain,
      c.time,
      c.color,
      c._ts
    FROM c
    WHERE 1=1
  `;

  const parameters: { name: string; value: any }[] = [];

  if (fromSec !== undefined) {
    query += ` AND c.unixTs >= @from`;
    parameters.push({ name: "@from", value: fromSec });
  }

  if (toSec !== undefined) {
    query += ` AND c.unixTs <= @to`;
    parameters.push({ name: "@to", value: toSec });
  }

 // Järjestetään aikaleiman mukaan laskevasti, jotta uusin data tulee ensin
  query += ` ORDER BY c.unixTs DESC`;
  querySpec = { query, parameters };

} else {
    // Näyttötapa = "-" → ei dataa
    return {
      status: 200,
      jsonBody: []
    };
  }

  //  Haetaan data
  const { resources } = await container.items.query(querySpec).fetchAll();

  return {
    status: 200,
    jsonBody: resources
  };
}

app.http("getMeasurements", {
  methods: ["GET"],
  authLevel: "function",
  handler: getMeasurements
});





