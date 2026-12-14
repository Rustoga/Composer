// Polyfill for Node 17 crypto.getRandomValues
const { webcrypto } = require('crypto');
global.crypto = webcrypto;
globalThis.crypto = webcrypto;