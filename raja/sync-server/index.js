import { Server } from '@hocuspocus/server';
import { SQLite } from '@hocuspocus/extension-sqlite';
import { Logger } from '@hocuspocus/extension-logger';

const port = parseInt(process.env.PORT || '1234', 10);

Server.configure({
  port,
  extensions: [
    new SQLite({
      database: 'sqlite://./raja.db',
    }),
    new Logger(),
  ],
  
  async onAuthenticate(data) {
    const tailnetKey = data.request.headers.get('x-tailscale-node-key');
    if (!tailnetKey) {
      console.warn('[Hocuspocus] No Tailscale node key, allowing anyway (dev mode)');
      return { userId: 'anonymous' };
    }
    return { userId: tailnetKey };
  },
  
  async onConnect(data) {
    console.log('[Hocuspocus] Client connected:', data.documentName, 'user:', data.userId);
  },
  
  async onDisconnect(data) {
    console.log('[Hocuspocus] Client disconnected:', data.documentName);
  },
  
  async onLoadDocument(data) {
    console.log('[Hocuspocus] Loading document:', data.documentName);
  },
  
  async onStoreDocument(data) {
    console.log('[Hocuspocus] Storing document:', data.documentName);
  },
});

console.log(`[Raja Sync] Hocuspocus server running on port ${port}`);
console.log(`[Raja Sync] WebSocket endpoint: ws://localhost:${port}`);
console.log(`[Raja Sync] For Tailscale: wss://<magicdns-host>.ts.net (configure TLS via Tailscale)`);