// Polyfill for Node 17 crypto.getRandomValues
import { webcrypto } from 'crypto';
(globalThis as any).crypto = webcrypto;

// Now import and run the build
import { build } from 'vite';

build({
  configFile: './vite.config.ts',
  mode: 'production',
}).catch((err) => {
  console.error(err);
  process.exit(1);
});