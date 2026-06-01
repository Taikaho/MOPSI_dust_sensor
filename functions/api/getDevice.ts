
/* HTTP-triggeröity Azure Funktio, joka hakee Cosmos DB - tietokannasta
   kaikki uniikit device-tunnisteet ja palauttaa ne JSON-muodossa.
   Funktiota voidaan käyttää esimerkiksi laitelistauksen hakemiseen. 
   Funktiota kutsutaan HTTP-pyynnöillä grafanasta, kun grafana hakee laitelistauksen, 
   kun dashboardi avataan*/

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

/* Azure Funktio, joka hakee kaikki uniikit device-tunnisteet Cosmos DB:stä ja palauttaa ne JSON-muodossa
   HttpResponseInit  tarkoitaaa, että funktio palauttaa HTTP-vastauksen */
async function getDevices(
  request: HttpRequest,
  context: InvocationContext
): Promise<HttpResponseInit> {

  try {
    const query = {
      /* Kysely, joka hakee kaikki uniikit device-tunnisteet Cosmos DB:stä.
         Koska kyselyssä on DISTINCT, palautuu vain uniikkeja device-tunnisteita.  */
      query: "SELECT DISTINCT VALUE c.device FROM c"
    };

    /* Suoritetaan query Cosmos DB:hen ja haetaan kaikki uniikit device-tunnisteet.
       fetchAll() palauttaa olion, jonka yksi kenttä on resources. 
       Resources sisältää kaikki palautetut device-tunnisteet. */
    const { resources } = await container.items.query(query).fetchAll();

    return {
      status: 200,
      jsonBody: resources
    };

  } catch (error) {

    context.error("Error fetching devices", error);

    return {
      status: 500,
      jsonBody: { error: "Failed to fetch devices" }
    };
  }
}

/* Http - triggeröity Azure Funktio, joka suoritetaan, kun HTTP GET -pyyntö saapuu "getDevices" -endpointtiin (grafanassa).
   Funktio käyttää "getDevices" -handleria, joka hakee kaikki uniikit device-tunnisteet Cosmos DB:stä ja palauttaa ne JSON-muodossa. 
   autentikointi vaaditaan (authLevel: "function") */

app.http("getDevices", {
  methods: ["GET"],
  authLevel: "function",
  handler: getDevices
});
