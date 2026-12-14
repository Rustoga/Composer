// Polyfill for Node 17 crypto.getRandomValues - MUST RUN FIRST
const { webcrypto } = require('crypto');
Object.defineProperty(global, 'crypto', {
  value: webcrypto,
  configurable: true,
  writable: true,
});
Object.defineProperty(globalThis, 'crypto', {
  value: webcrypto,
  configurable: true,
  writable: true,
});

// Now run vite build
const { build } = require('vite');

build({
  configFile: './vite.config.ts',
  mode: 'production',
}).catch((err) => {
  console.error(err);
  process.exit(1);
});