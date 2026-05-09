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
  const fromMs = request.query.get("from");
  const toMs = request.query.get("to");

  // Grafanan from/to ovat ms, käytetään suoraan unixTs-kenttää, joka on myös ms
  const fromTime = fromMs ? Number(fromMs) : undefined;
  const toTime = toMs ? Number(toMs) : undefined;

  // Rakennetaan Cosmos DB query dashboardin valintojen mukaan  
  let querySpec: {
    query: string;
    parameters: { name: string; value: any }[];
  };

 /* Valittuna: Laite ja Device (tietty) on valittu haetaan kyseisen laitteen dataa tietyllä aikavälillä
    Valittuna: Aika   haetaan kaikkien laitteiden data tietyllä aikavälillä */
 if (mode === "Laite" && device && fromTime !== undefined && toTime !== undefined) {
  
    const query = `
      SELECT TOP 5000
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
        AND c.unixTs >= @from
        AND c.unixTs <= @to
      ORDER BY c.unixTs ASC
    `;

    querySpec = {
      query,
      parameters: [
        { name: "@device", value: device },
        { name: "@from", value: fromTime },
        { name: "@to", value: toTime }
      ]
    };


  } else if (mode === "Aika" && fromTime !== undefined && toTime !== undefined) {

    const query = `
        SELECT TOP 5000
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
        WHERE c.unixTs >= @from
          AND c.unixTs <= @to
        ORDER BY c.unixTs ASC
    `;

    querySpec = {
      query,
      parameters: [
        { name: "@from", value: fromTime },
        { name: "@to", value: toTime }
      ]
    };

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





