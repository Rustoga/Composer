// Patch crypto.getRandomValues BEFORE any other imports
const crypto = require('crypto');
if (!crypto.getRandomValues) {
  crypto.getRandomValues = function(buffer) {
    return crypto.randomFillSync(buffer);
  };
}

// Also patch global
if (!global.crypto) {
  global.crypto = crypto;
}
if (!globalThis.crypto) {
  globalThis.crypto = crypto;
}

// Now require and run vite
const { build } = require('vite');

build({
  configFile: './vite.config.ts',
  mode: 'production',
}).catch((err) => {
  console.error(err);
  process.exit(1);
});