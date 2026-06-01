/* Funktio hakee mittaustiedot Cosmos DB:stä ja palauttaa ne JSON-muodossa.
   Funktio on HTTP-triggeröity, eli se suoritetaan, kun HTTP GET -pyyntö saapuu "getMeasurements" -endpointtiin (grafanassa).
   Funktio käyttää "getMeasurements" -handleria, joka hakee mittaustiedot Cosmos DB:stä ja palauttaa ne JSON-muodossa. 
   autentikointi vaaditaan (authLevel: "function") */


import { app, HttpRequest, HttpResponseInit, InvocationContext } from "@azure/functions";
import { CosmosClient } from "@azure/cosmos";

/* apufunktio, joka hakee vaaditun ympäristömuuttujan. Virhe tulee, jos se puuttuu.
   Tämä auttaa varmistamaan, että kaikki tarvittavat asetukset on määritetty ennen kuin funktio yrittää käyttää niitä. */
function requireEnv(name: string): string {
  const v = process.env[name];
  if (!v) throw new Error(`Missing env var: ${name}`);
  return v;
}

// ympäristömuuttujat Cosmos DB yhteyttä varten
const COSMOS_CONN = requireEnv("COSMOS_CONN");
const DB_NAME = requireEnv("COSMOS_DB");
const CONTAINER_NAME = requireEnv("COSMOS_CONTAINER");

/* Cosmos client ja viittaus tietokantaan ja konttiin, johon mittaustiedot tallennetaan.
   CosmosClient luodaan COSMOS_CONN -yhteysmerkkijonolla, joka on määritetty ympäristömuuttujissa.
   client.database(DB_NAME) hakee viittauksen tietokantaan, jonka nimi on DB_NAME.
   .container(CONTAINER_NAME) hakee viittauksen konttiin, jonka nimi on CONTAINER_NAME. 
   Näitä käytetään myöhemmin mittaustietojen hakemiseen Cosmos DB:stä. */
const client = new CosmosClient(COSMOS_CONN);
const container = client.database(DB_NAME).container(CONTAINER_NAME);


/* Azure Funktio, joka hakee mittaustiedot Cosmos DB:stä ja palauttaa ne JSON-muodossa.
   Funktiota kutsutaan HTTP GET -pyynnöllä, ja se käyttää query-parametreja
   (mode, device, from ja to) suodattaakseen haettavan datan. */

async function getMeasurements(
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

  /* Rakennetaan pohja kyselylle. */ 
  let querySpec: {
    query: string;
    parameters: { name: string; value: any }[];
  };

 /* Vaihtoehtoja haulle on kaksi
    Valittuna on Laite ja Device, jolloin haetaan kyseisen laitteen dataa tietyllä aikavälillä
    Valittuna on Aika, jolloin haetaan kaikkien laitteiden data tietyllä aikavälillä */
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

    /* querySpec määritellään queryllä ja parametreilla, jotka vastaavat dashboardin valintoja.
       @device, @from ja @to ovat query-parametreja, jotka korvataan funktioon syötetyillä arvoilla. */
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
    return {
      status: 200,
      jsonBody: []
    };
  }

  /* Suoritetaan query Cosmos DB:hen.
     fetchAll() palauttaa olion, jonka yksi kenttä on resources. 
     Resources sisältää kaikki palautetut device-tunnisteet. */
  const { resources } = await container.items.query(querySpec).fetchAll();

  return {
    status: 200,
    jsonBody: resources
  };
}


/* Http - triggeröity Azure Funktio, joka suoritetaan, kun HTTP GET -pyyntö saapuu "getMeasurements" -endpointtiin (grafanassa).
   Funktio käyttää "getMeasurements" -handleria, joka hakee mittaustiedot Cosmos DB:stä ja palauttaa ne JSON-muodossa. 
   autentikointi vaaditaan (authLevel: "function") */

app.http("getMeasurements", {
  methods: ["GET"],
  authLevel: "function",
  handler: getMeasurements
});





