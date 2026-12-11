const fs = require('fs');
const f = 'D:\\SteamLibrary\\steamapps\\common\\Team Fortress 2\\tf\\bin\\x64\\client.dll';
const b = fs.readFileSync(f);
const pe = b.readUInt32LE(0x3c), n = b.readUInt16LE(pe + 6), os = b.readUInt16LE(pe + 20), so = pe + 24 + os;
let tr, traw, ts;
for (let i = 0; i < n; i++) {
  const o = so + i * 40, name = b.toString('ascii', o, o + 8).replace(/\0+$/, '');
  if (name === '.text') { tr = b.readUInt32LE(o + 12); traw = b.readUInt32LE(o + 20); ts = b.readUInt32LE(o + 8); }
}
const sig = '488D0D00000000E800000000488BD84885C07400488B0D00000000488D15'.match(/../g).map(x => parseInt(x, 16));
const hits = [];
for (let i = 0; i <= ts - sig.length; i++) {
  let ok = true;
  for (let j = 0; j < sig.length; j++) if (sig[j] !== 0 && b[traw + i + j] !== sig[j]) { ok = false; break; }
  if (ok) hits.push(i);
}
for (const i of hits) {
  const disp = b.readInt32LE(traw + i + 3);
  const target = tr + i + 7 + disp;
  console.log(`match RVA 0x${(tr+i).toString(16)}  disp 0x${(disp>>>0).toString(16)}  -> target RVA 0x${target.toString(16)}`);
}
