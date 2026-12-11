// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 inputstream.sabr
// Solves one n challenge with yt-dlp-ejs in Node, to compare with the QuickJS answer.
// Usage: node n_node.mjs <ejs dir> <player script url> <challenge>
import fs from 'node:fs';
import path from 'node:path';

const [ejsDir, playerUrl, challenge] = process.argv.slice(2);
const player = await (await fetch(playerUrl)).text();
const lib = fs.readFileSync(path.join(ejsDir, 'lib.min.js'), 'utf8');
const core = fs.readFileSync(path.join(ejsDir, 'core.min.js'), 'utf8');
const data = { type: 'player', player, output_preprocessed: false, requests: [{ type: 'n', challenges: [challenge] }] };
const run = new Function('data', `${lib}
function require(name) { const result = (lib?.lib ?? lib)[name]; if (!result) throw 'Missing library: ' + name; return result; }
${core}
return jsc.default(data);`);
const started = Date.now();
const output = run(data);
console.log(JSON.stringify(output.responses[0]), `${Date.now() - started} ms`);
