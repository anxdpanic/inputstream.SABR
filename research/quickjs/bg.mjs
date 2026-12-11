// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 inputstream.sabr
// Prototype: run YouTube's BotGuard challenge in QuickJS and mint PO tokens.
// Usage: qjs bg.mjs <ytcfg.json> <att.txt> <interpreter.js> <binding>...
// Loads shim-props.js and shim.js from its own directory for the fake page.
// Talks to the driver over stdio: prints "SNAPSHOT <b64>", reads the GenerateIT
// reply as one JSON line, prints "TOKEN <binding> <token>" per binding.
import * as std from 'qjs:std';
import * as os from 'qjs:os';

const [ytcfgPath, attPath, interpreterPath, ...bindings] = scriptArgs.slice(1);
const here = scriptArgs[0].replace(/[^/]*$/, '') || './';
const UA = 'Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36';

function log(msg) { std.err.puts(msg + '\n'); std.err.flush(); }
function emit(msg) { std.out.puts(msg + '\n'); std.out.flush(); }

function installTimers() {
  globalThis.setTimeout = os.setTimeout;
  globalThis.clearTimeout = os.clearTimeout;
  globalThis.setInterval = os.setInterval;
  globalThis.clearInterval = os.clearInterval;
}

function installPage(ytcfg) {
  (0, eval)(std.loadFile(here + 'shim-props.js') + std.loadFile(here + 'shim.js') +
    '\nglobalThis.installDom = installDom;');
  globalThis.installDom(globalThis, ytcfg, UA);
}

function base64ToBytes(b64) {
  const s = atob(b64.replace(/-/g, '+').replace(/_/g, '/').replace(/\./g, '='));
  const out = new Uint8Array(s.length);
  for (let i = 0; i < s.length; i++) out[i] = s.charCodeAt(i);
  return out;
}

function bytesToWebsafe(bytes) {
  let s = '';
  for (const b of bytes) s += String.fromCharCode(b);
  return btoa(s).replace(/\+/g, '-').replace(/\//g, '_');
}

function asciiBytes(text) {
  return Uint8Array.from(text, (c) => c.charCodeAt(0));
}

function withTimeout(promise, ms, what) {
  return Promise.race([promise, new Promise((_, reject) =>
    os.setTimeout(() => reject(new Error(what + ' timed out')), ms))]);
}

function loadVm(challenge) {
  return new Promise((resolve, reject) => {
    const vm = globalThis[challenge.globalName];
    if (!vm || !vm.a) return reject(new Error('BotGuard VM missing after the interpreter ran'));
    const noop = () => {};
    try {
      vm.a(challenge.program, (asyncSnapshot) => resolve(asyncSnapshot), true, undefined, noop,
        [[], []], undefined, false, [noop, noop, noop, noop, noop]);
    } catch (e) { reject(e); }
  });
}

function snapshot(asyncSnapshot, webPoSignalOutput) {
  return new Promise((resolve) =>
    asyncSnapshot(resolve, [undefined, undefined, webPoSignalOutput, undefined]));
}

function readChallenge() {
  const att = (0, eval)('(' + std.loadFile(attPath) + ')');
  const response = typeof att.R === 'string' ? JSON.parse(att.R) : att.R;
  if (!response.bgChallenge) throw new Error('no bgChallenge; keys: ' + Object.keys(response));
  return response.bgChallenge;
}

async function main() {
  installTimers();
  const challenge = readChallenge();
  installPage(JSON.parse(std.loadFile(ytcfgPath)));

  let t = Date.now();
  (0, eval)(std.loadFile(interpreterPath));
  const asyncSnapshot = await withTimeout(loadVm(challenge), 20000, 'VM load');
  const webPoSignalOutput = [];
  const botguardResponse = await withTimeout(snapshot(asyncSnapshot, webPoSignalOutput), 20000, 'snapshot');
  log(`challenge ran in ${Date.now() - t} ms, snapshot ${botguardResponse.length} chars`);
  emit('SNAPSHOT ' + botguardResponse);

  const reply = JSON.parse(std.in.getline());
  const [integrityToken, ttl] = reply;
  if (!integrityToken) throw new Error('no integrity token');
  log(`integrity token, ttl ${ttl}s`);

  t = Date.now();
  const mint = await webPoSignalOutput[0](base64ToBytes(integrityToken));
  if (typeof mint !== 'function') throw new Error('BotGuard gave no minter');
  for (const binding of bindings) {
    const token = await mint(asciiBytes(binding));
    emit(`TOKEN ${binding} ${bytesToWebsafe(token)}`);
  }
  log(`minted ${bindings.length} tokens in ${Date.now() - t} ms`);
}

main().catch((e) => { log('ERROR ' + e + '\n' + (e && e.stack)); std.exit(1); });
