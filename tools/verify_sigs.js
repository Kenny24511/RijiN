// Verify TF2 x64 signatures in c_procedure_tf2_win64.h against the live DLLs.
// 0x00 in a signature is a wildcard (matches the stub's find_signature behaviour).
const fs = require('fs');
const path = require('path');

const TF2 = 'D:\\SteamLibrary\\steamapps\\common\\Team Fortress 2';
const MODULES = {
  'client.dll': path.join(TF2, 'tf', 'bin', 'x64', 'client.dll'),
  'engine.dll': path.join(TF2, 'bin', 'x64', 'engine.dll'),
  'materialsystem.dll': path.join(TF2, 'bin', 'x64', 'materialsystem.dll'),
  'studiorender.dll': path.join(TF2, 'bin', 'x64', 'studiorender.dll'),
  'vstdlib.dll': path.join(TF2, 'bin', 'x64', 'vstdlib.dll'),
  'vgui2.dll': path.join(TF2, 'bin', 'x64', 'vgui2.dll'),
  'gameoverlayrenderer64.dll': path.join(TF2, 'bin', 'x64', 'gameoverlayrenderer64.dll'),
};

function getText(name) {
  const file = MODULES[name.toLowerCase()];
  if (!file || !fs.existsSync(file)) return null;
  const buf = fs.readFileSync(file);
  const peOff = buf.readUInt32LE(0x3c);
  const numSections = buf.readUInt16LE(peOff + 6);
  const optSize = buf.readUInt16LE(peOff + 20);
  const secOff = peOff + 24 + optSize;
  for (let i = 0; i < numSections; i++) {
    const o = secOff + i * 40;
    const secName = buf.toString('ascii', o, o + 8).replace(/\0+$/, '');
    if (secName === '.text') {
      const vsize = buf.readUInt32LE(o + 8);
      const vaddr = buf.readUInt32LE(o + 12);
      const rawSize = buf.readUInt32LE(o + 16);
      const rawPtr = buf.readUInt32LE(o + 20);
      const size = Math.min(vsize, rawSize);
      return { data: buf.subarray(rawPtr, rawPtr + size), rva: vaddr };
    }
  }
  return null;
}

function parseSig(s) {
  const out = [];
  let i = 0;
  while (i < s.length) {
    if (s[i] === '\\' && s[i + 1] === 'x') {
      out.push(parseInt(s.substr(i + 2, 2), 16));
      i += 4;
    } else {
      out.push(s.charCodeAt(i));
      i++;
    }
  }
  return out;
}

function findMatches(data, sig) {
  const hits = [];
  outer: for (let i = 0; i <= data.length - sig.length; i++) {
    for (let j = 0; j < sig.length; j++) {
      if (sig[j] !== 0 && data[i + j] !== sig[j]) continue outer;
    }
    hits.push(i);
    if (hits.length > 50) break;
  }
  return hits;
}

const header = fs.readFileSync('src/loader/loader_stub/load_procedures/c_procedure_tf2_win64.h', 'utf8');
const lines = header.split(/\r?\n/);
let currentModule = 'client.dll';
let total = 0, ok = 0;
const bad = [];
for (let line of lines) {
  if (line.trim().startsWith('//')) continue;
  const m = line.match(/set_module\(HASH\("([^"]+)"\)\)/);
  if (m) { currentModule = m[1]; continue; }
  const e = line.match(/(add_signature|add_hook)\(HASH\("([^"]+)"\),\s*SIG\("([^"]+)"\)/);
  if (!e) continue;
  total++;
  const kind = e[1], name = e[2];
  const sig = parseSig(e[3]);
  const mod = getText(currentModule);
  if (!mod) { bad.push({ name, module: currentModule, reason: 'module not found' }); continue; }
  const hits = findMatches(mod.data, sig);
  if (hits.length === 1) { ok++; continue; }
  bad.push({ name, module: currentModule, count: hits.length, rvas: hits.slice(0, 8).map(h => '0x' + (h + mod.rva).toString(16).toUpperCase()) });
}
console.log(`Total: ${total}  Unique: ${ok}  Problem: ${bad.length}`);
for (const b of bad) {
  console.log(`  [${b.module}] ${b.name}: ${b.reason || (b.count + ' matches ' + b.rvas.join(', '))}`);
}
