/* Azure Funktio, joka toimii Storage Queue -triggerinä.
   Funktio kuuntelee "mopsi-decoded-and-riched-data" -jonoon saapuvia viestejä,
   muuntaa viestin tarvittaessa JSON-muotoon, tarkistaa pakollisten kenttien
   (mopsi, device ja unixTs) olemassaolon, ja lisää dokumentille yksilöllisen id:n.
   Muutoin viesti tallennetaan sellaisenaan Cosmos DB -tietokantaan. */


import { app, InvocationContext } from "@azure/functions";
import { CosmosClient } from "@azure/cosmos"; 
import crypto from "crypto";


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

/*  Haetaan viittaus tietokantaan ja konttiin
    Jos ne ovat undefined, tämä kaatuu käynnistyksessä. Varmista että ympäristömuuttujat on määritetty oikein. */
const container = client.database(DB_NAME).container(CONTAINER_NAME);

/* Funktio, joka toimii Storage Queue -triggerinä.
   Funktio kuuntelee "mopsi-decoded-and-riched-data" -jonoon saapuvia viestejä,
   muuntaa viestin tarvittaessa JSON-muotoon, tarkistaa pakollisten kenttien
   (mopsi, device ja unixTs) olemassaolon, ja lisää dokumentille yksilöllisen id:n.
   Muutoin viesti tallennetaan sellaisenaan Cosmos DB -tietokantaan.  */
async function storageQueueTrigger1(
        queueItem: any, 
        context: InvocationContext
    ): Promise<void> {
        context.log("Queue message received:", queueItem);  // kirjataan lokiin saatu viesti

    try {
        /* luodaan data-objekti, joka sisältää joko parsitun JSON:n tai suoraan queueItem:n, 
            riippuen siitä onko se string vai ei.
            Jos queueItem on string, yritetään parsia se JSON:iksi. Muuten käytetään suoraan. */
        const data =
            typeof queueItem === "string"
                ? JSON.parse(queueItem)
                : queueItem;

        /* Partition key pakollinen Cosmos DB:ssä, käytetään "mopsi" kenttää partition keynä.
           Varmistetaan että se on olemassa ennen tallennusta. */
        if (!data.mopsi) {
           throw new Error("mopsi field missing from message");
        }
        
        if (!data.device || !data.unixTs) {
            throw new Error("device or unixTs missing from message");
        }

        /*  Rakennetaan dokumentti, joka tallennetaan Cosmos DB:hen. 
            Sisältää joko viestintunnisteen tai uuden UUID:n id-kenttään, sekä kaikki data-kentät. */
        const document = {
              id: crypto.randomUUID(),
              ...data
          };

        /* Tallennetaan dokumentti Cosmos DB:hen. Asynkroninen operaatio, joka odottaa valmistumistaan. */
        await container.items.create(document);

    } 
     
    catch (error: any) {
            context.error("Error saving to Cosmos:", error);
            throw error;
    }

} 

/* Määritellään Azure Funktio, joka suoritetaan, kun uusi viesti saapuu "mopsi-decoded-and-riched-data" -jonoon.
   Funktio käyttää "AZURE_STORAGE_CONNECTION"-nimistä ympäristöasetusta, joka sisältää Azure Storage -tilin 
   yhteysmerkkijonon, ja kutsuu storageQueueTrigger1-handleria jokaiselle saapuvalle viestille. */

app.storageQueue('storageQueueTrigger1', {
    queueName:'mopsi-decoded-and-riched-data',
    connection: 'AZURE_STORAGE_CONNECTION',
    handler: storageQueueTrigger1
});
