// Polyfill for Node 17 crypto.getRandomValues
const { webcrypto } = require('crypto');
globalThis.crypto = webcrypto;

// Now run the build
const { build } = require('vite');

build({
  configFile: './vite.config.ts',
  mode: 'production',
}).catch((err) => {
  console.error(err);
  process.exit(1);
});