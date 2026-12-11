const fs = require('fs');
const f = 'D:\\SteamLibrary\\steamapps\\common\\Team Fortress 2\\tf\\bin\\x64\\client.dll';
const b = fs.readFileSync(f);
const pe = b.readUInt32LE(0x3c), n = b.readUInt16LE(pe + 6), os = b.readUInt16LE(pe + 20), so = pe + 24 + os;
let tr, traw, ts;
for (let i = 0; i < n; i++) {
  const o = so + i * 40, name = b.toString('ascii', o, o + 8).replace(/\0+$/, '');
  if (name === '.text') { tr = b.readUInt32LE(o + 12); traw = b.readUInt32LE(o + 20); ts = b.readUInt32LE(o + 8); }
}
const targets = [0x8685A0, 0x8ED6F0];
for (let i = 0; i < ts - 5; i++) {
  if (b[traw + i] !== 0xE8) continue;
  const dest = tr + i + 5 + b.readInt32LE(traw + i + 1);
  if (targets.includes(dest)) {
    console.log(`call at RVA 0x${(tr + i).toString(16)} -> 0x${dest.toString(16)}`);
    const after = [];
    for (let k = 0; k < 24; k++) after.push(b[traw + i + 5 + k].toString(16).padStart(2, '0').toUpperCase());
    console.log('  after: ' + after.join(' '));
  }
}
