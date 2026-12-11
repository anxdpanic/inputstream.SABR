// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 inputstream.sabr
// Reference harness: the same BotGuard steps as bg.mjs, in Node.
// Usage: node node-bg.mjs <jsdom|shim> <jsdom-module-dir> [video_id ...]
import fs from 'node:fs';
import path from 'node:path';
import { createRequire } from 'node:module';
import { fileURLToPath } from 'node:url';

const [mode, jsdomDir, ...videoIds] = process.argv.slice(2);
const here = path.dirname(fileURLToPath(import.meta.url));
const UA = 'Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36';
const GOOG_API_KEY = 'AIzaSyDyT5W0Jh49F30Pqqtyfdf7pDLFKLJoAnw';
const REQUEST_KEY = 'O43z0dpjhgX20SCx4KAo';

async function homepage() {
  const page = await (await fetch('https://www.youtube.com', {
    headers: { 'user-agent': UA, accept: '*/*', 'accept-language': 'en-US,en;q=0.7' } })).text();
  const ytcfg = JSON.parse(page.match(/ytcfg\.set\(({.+?})\);/s)[1]);
  const att = (0, eval)('(' + page.match(/window\.ytAtN\(\s*({[\s\S]*?})\s*\)/)[1] + ')');
  const response = typeof att.R === 'string' ? JSON.parse(att.R) : att.R;
  return { ytcfg, challenge: response.bgChallenge };
}

function installJsdom(ytcfg) {
  const { JSDOM } = createRequire(path.join(jsdomDir, 'package.json'))('jsdom');
  const dom = new JSDOM('<!DOCTYPE html><html lang="en"><head><title></title></head><body></body></html>', {
    url: 'https://www.youtube.com/', referrer: 'https://www.youtube.com/' });
  Object.assign(globalThis, { window: dom.window, document: dom.window.document,
    location: dom.window.location, origin: dom.window.origin });
  Object.defineProperty(globalThis, 'navigator', { value: dom.window.navigator, writable: true, configurable: true });
  globalThis.yt = { config_: ytcfg };
  dom.window.yt = globalThis.yt;
  // Deno's global is an EventTarget like a browser window; Node's is not.
  for (const name of ['addEventListener', 'removeEventListener', 'dispatchEvent'])
    globalThis[name] = dom.window[name].bind(dom.window);
}

function installShim(ytcfg) {
  (0, eval)(fs.readFileSync(path.join(here, 'shim-props.js'), 'utf8') + fs.readFileSync(path.join(here, 'shim.js'), 'utf8') + '\nglobalThis.installDom = installDom; globalThis.shimTouched = shimTouched;');
  globalThis.installDom(globalThis, ytcfg, UA);
}

// Deep tracing proxy: logs each property read and call, keeps `this` real.
const proxyTargets = new WeakMap();
const traceLog = [];
function describe(v) {
  if (v === null || v === undefined) return String(v);
  if (typeof v === 'function') return 'fn';
  if (typeof v === 'object') return Object.prototype.toString.call(v);
  return typeof v + ':' + String(v).slice(0, 40);
}
function unwrap(v) { return (v && proxyTargets.get(v)) || v; }
function traced(target, label) {
  if (target === null || (typeof target !== 'object' && typeof target !== 'function')) return target;
  if (target === globalThis || /contentWindow$/.test(label)) return target;
  const p = new Proxy(target, {
    get(t, key) {
      const v = Reflect.get(t, key, t);
      const name = typeof key === 'symbol' ? key.toString() : key;
      traceLog.push(`${label}.${name} = ${describe(v)}`);
      if (typeof v === 'function') {
        return function (...args) {
          const r = v.apply(unwrap(this) === p ? t : unwrap(this), args.map(unwrap));
          traceLog.push(`${label}.${name}(${args.map(describe).join(', ')}) -> ${describe(r)}`);
          return traced(r, `${label}.${name}()`);
        };
      }
      return traced(v, `${label}.${name}`);
    },
    set(t, key, value) { traceLog.push(`${label}.${String(key)} := ${describe(value)}`); return Reflect.set(t, key, unwrap(value), t); },
    has(t, key) { traceLog.push(`${String(key)} in ${label}`); return Reflect.has(t, key); },
    ownKeys(t) { traceLog.push(`ownKeys(${label})`); return Reflect.ownKeys(t); },
    getPrototypeOf(t) { traceLog.push(`getPrototypeOf(${label})`); return Reflect.getPrototypeOf(t); },
    getOwnPropertyDescriptor(t, k) { traceLog.push(`descriptor(${label}, ${String(k)})`); return Reflect.getOwnPropertyDescriptor(t, k); }
  });
  proxyTargets.set(p, target);
  return p;
}
process.on('exit', () => { if (traceLog.length) fs.writeFileSync(path.join(here, 'trace.txt'), traceLog.join('\n')); });

// The shim with chosen pieces replaced by JSDOM's, e.g. "mix:document,navigator".
function installMix(ytcfg, parts) {
  installShim(ytcfg);
  const { JSDOM } = createRequire(path.join(jsdomDir, 'package.json'))('jsdom');
  const dom = new JSDOM('<!DOCTYPE html><html lang="en"><head><title></title></head><body></body></html>', {
    url: 'https://www.youtube.com/', referrer: 'https://www.youtube.com/' });
  dom.window.yt = globalThis.yt;
  const w = dom.window;
  if (parts.includes('window')) globalThis.window = w;
  if (parts.includes('document')) globalThis.document = w.document;
  if (parts.includes('tracedshim')) globalThis.document = traced(globalThis.document, 'document');
  if (parts.includes('sameiframe')) {
    const real = w.document.createElement.bind(w.document);
    w.document.createElement = (tag) => {
      const el = real(tag);
      if (String(tag).toLowerCase() === 'iframe')
        Object.defineProperty(el, 'contentWindow', { get() { return el.isConnected ? globalThis : null; } });
      return el;
    };
  }
  if (parts.includes('tracedoc')) globalThis.document = traced(w.document, 'document');
  if (parts.includes('location')) globalThis.location = w.location;
  if (parts.includes('navigator'))
    Object.defineProperty(globalThis, 'navigator', { value: w.navigator, writable: true, configurable: true });
  if (parts.includes('events'))
    for (const name of ['addEventListener', 'removeEventListener', 'dispatchEvent'])
      globalThis[name] = w[name].bind(w);
}

function loadVm(challenge) {
  return new Promise((resolve, reject) => {
    const vm = globalThis[challenge.globalName];
    if (!vm?.a) return reject(new Error('BotGuard VM missing'));
    const noop = () => {};
    vm.a(challenge.program, (snap) => resolve(snap), true, undefined, noop, [[], []], undefined, false,
      ['event','clientError','payloadSize','latency','eventCount'].map((n) => (...a) => console.error('bg', n, ...a.map(String))));
  });
}

async function main() {
  const { ytcfg, challenge } = await homepage();
  const visitorData = ytcfg.INNERTUBE_CONTEXT.client.visitorData;
  const interpreter = await (await fetch('https:' +
    challenge.interpreterUrl.privateDoNotAccessOrElseTrustedResourceUrlWrappedValue)).text();
  if (mode === 'jsdom') installJsdom(ytcfg);
  else if (mode.startsWith('mix:')) installMix(ytcfg, mode.slice(4).split(','));
  else installShim(ytcfg);
  new Function(interpreter)();
  const asyncSnapshot = await loadVm(challenge);
  const webPoSignalOutput = [];
  const snapshot = await new Promise((resolve) =>
    asyncSnapshot(resolve, [undefined, undefined, webPoSignalOutput, undefined]));
  console.error(`snapshot ${snapshot.length} chars`);
  const reply = await (await fetch('https://jnn-pa.googleapis.com/$rpc/google.internal.waa.v1.Waa/GenerateIT', {
    method: 'POST', body: JSON.stringify([REQUEST_KEY, snapshot]),
    headers: { 'content-type': 'application/json+protobuf', 'x-goog-api-key': GOOG_API_KEY,
      'x-user-agent': 'grpc-web-javascript/0.1', 'user-agent': UA } })).json();
  console.error(`GenerateIT: ${JSON.stringify(reply).slice(0, 90)} itlen=${reply[0] ? reply[0].length : 0}`);
  if (globalThis.shimTouched) console.error('touched: ' + [...globalThis.shimTouched].sort().join(', '));
  if (!reply[0]) process.exit(1);
  const it = Uint8Array.from(atob(reply[0].replace(/-/g, '+').replace(/_/g, '/')), (c) => c.charCodeAt(0));
  const mint = await webPoSignalOutput[0](it);
  for (const binding of [visitorData, ...videoIds]) {
    const token = await mint(new TextEncoder().encode(binding));
    console.log(`TOKEN ${binding} ${Buffer.from(token).toString('base64url')}`);
  }
}

main().then(() => process.exit(0), (e) => { console.error(e); process.exit(1); });
