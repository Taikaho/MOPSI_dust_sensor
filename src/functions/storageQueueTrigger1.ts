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

// luodaan CosmosClient ja määritetään tietokanta ja kontti, johon dokumentit tallennetaan
const client = new CosmosClient(COSMOS_CONN);


/*  Haetaan viittaus tietokantaan ja konttiin
    Jos ne ovat undefined, tämä kaatuu käynnistyksessä. Varmista että ympäristömuuttujat on määritetty oikein. */
const container = client.database(DB_NAME).container(CONTAINER_NAME);

/* Queue trigger -handler
   queueItem: "any" koska Azure voi antaa stringin tai jo parsitun objektin asetuksista riippuen */
export async function storageQueueTrigger1(
        queueItem: any, 
        context: InvocationContext
    ): Promise<void> {
        context.log("Queue message received:", queueItem);  //kirjataan lokiin saatu viesti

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

        /*  Message Id triggerMetadatasta
            Käytetään viestintunnistetta dokumentin id:nä, jos se on saatavilla. Muuten luodaan uusi UUID. */
        const messageId = context.triggerMetadata?.messageId;

        // luodaan id dokumentille, joka on muotoa "device_unixTs", jotta sama mittausarvo ei tallennu useaan kertaan, koska Cosmos DB:n id-kenttä on uniikki.
        //const id = `${data.device}_${data.unixTs}`;

      //  const document = {
      //      id,
      //      ...data
//};

        /*  Rakennetaan dokumentti, joka tallennetaan Cosmos DB:hen. 
            Sisältää joko viestintunnisteen tai uuden UUID:n id-kenttään, sekä kaikki data-kentät. */
        const document = {
              id: crypto.randomUUID(),
              ...data
          };

        /* Tallennetaan dokumentti Cosmos DB:hen. Asynkroninen operaatio, joka odottaa valmistumistaan. */
        await container.items.create(document);

    } 
    
    //catch (error) {


    //if (
    //    error.code === 409 ||     // HTTP 409 Conflict, joka Cosmos DB:ssä tarkoittaa, että dokumentti id:llä on jo olemassa
    //    error.code === 11000 ||   // duplicate key error MongoDB:ssä
    //    error.message?.includes("duplicate")
    //)  
    catch (error: any) {
            context.error("Error saving to Cosmos:", error);
            throw error;
    }

    
    //{
    //    context.log(
    //        "Duplicate measurement ignored:",
    //        `${data?.device}_${data?.unixTs}`
    //    );
    //    return; // ei heitetä virhettä, vaan vain logataan ja palataan, koska tämä on odotettu tilanne, joka tarkoittaa että sama mittausarvo on jo tallennettu aiemmin.
    //}

    //context.error("Error saving to Cosmos:", error);
   // throw error;
//}


} 

/* Määritellään Azure Functio, joka suoritetaan, kun uusi viesti saapuu "weather-ingest" -jonoon.
   Tämä funktio käyttää "AZURE_STORAGE_CONNECTION" -yhteysstringiä Azure Storage -tiliin, 
   jossa jono sijaitsee, ja kutsuu storageQueueTrigger1-handleria jokaiselle saapuneelle viestille. */
app.storageQueue('storageQueueTrigger1', {
    queueName:'mopsi-decoded-and-riched-data',
    connection: 'AZURE_STORAGE_CONNECTION',
    handler: storageQueueTrigger1
});
