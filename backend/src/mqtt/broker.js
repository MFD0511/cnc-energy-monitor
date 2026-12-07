import { Aedes } from 'aedes';
import { createServer } from 'net';

const PORT = parseInt(process.env.MQTT_PORT || '1883', 10);
const HOST = process.env.MQTT_HOST || '0.0.0.0';

const aedes = await Aedes.createBroker();
const server = createServer(aedes.handle);

aedes.on('client', (client) => {
  console.log(`[MQTT Broker] Client connected: ${client?.id || 'unknown'}`);
});

aedes.on('clientDisconnect', (client) => {
  console.log(`[MQTT Broker] Client disconnected: ${client?.id || 'unknown'}`);
});

aedes.on('publish', (packet, client) => {
  if (client && !packet.topic.startsWith('$SYS/')) {
    console.log(`[MQTT Broker] ${client.id} -> ${packet.topic}`);
  }
});

server.listen(PORT, HOST, () => {
  console.log(`[MQTT Broker] Aedes listening on ${HOST}:${PORT}`);
});

function shutdown() {
  console.log('[MQTT Broker] Shutting down...');
  aedes.close(() => {
    server.close(() => process.exit(0));
  });
}

process.on('SIGINT', shutdown);
process.on('SIGTERM', shutdown);
