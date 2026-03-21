import { app, HttpRequest, HttpResponseInit, InvocationContext } from "@azure/functions";
import { CosmosClient } from "@azure/cosmos";

/* apufunktio ympäristömuuttujille */
function requireEnv(name: string): string {
  const v = process.env[name];
  if (!v) throw new Error(`Missing env var: ${name}`);
  return v;
}

// Cosmos asetukset
const COSMOS_CONN = requireEnv("COSMOS_CONN");
const DB_NAME = requireEnv("COSMOS_DB");
const CONTAINER_NAME = requireEnv("COSMOS_CONTAINER");

// Cosmos client
const client = new CosmosClient(COSMOS_CONN);
const container = client.database(DB_NAME).container(CONTAINER_NAME);

// Azure Function
export async function getDevices(
  request: HttpRequest,
  context: InvocationContext
): Promise<HttpResponseInit> {

  try {
    const query = {
      query: "SELECT DISTINCT VALUE c.device FROM c"
    };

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

app.http("getDevices", {
  methods: ["GET"],
  authLevel: "function",
  handler: getDevices
});
