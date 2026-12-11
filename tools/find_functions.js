const fs = require('fs');
const f = 'D:\\SteamLibrary\\steamapps\\common\\Team Fortress 2\\tf\\bin\\x64\\client.dll';
const b = fs.readFileSync(f);
const pe = b.readUInt32LE(0x3c);
const nsec = b.readUInt16LE(pe + 6);
const opt = b.readUInt16LE(pe + 20);
const secOff = pe + 24 + opt;
let textRva, textRaw, textSize, pdataRva, pdataRaw, pdataSize;
for (let i = 0; i < nsec; i++) {
  const o = secOff + i * 40;
  const name = b.toString('ascii', o, o + 8).replace(/\0+$/, '');
  if (name === '.text') { textRva = b.readUInt32LE(o + 12); textRaw = b.readUInt32LE(o + 20); textSize = b.readUInt32LE(o + 8); }
  if (name === '.pdata') { pdataRva = b.readUInt32LE(o + 12); pdataRaw = b.readUInt32LE(o + 20); pdataSize = b.readUInt32LE(o + 16); }
}
function funcFor(rva) {
  for (let o = pdataRaw; o < pdataRaw + pdataSize - 12; o += 12) {
    const begin = b.readUInt32LE(o), end = b.readUInt32LE(o + 4);
    if (begin <= rva && rva < end) return { begin, end };
  }
  return null;
}
for (const rva of [0x28F680, 0x9830A0, 0x8685A0, 0x8ED6F0]) {
  const fn = funcFor(rva);
  const off = textRaw + (rva - textRva);
  const bytes = [];
  for (let i = 0; i < 24; i++) bytes.push(b[off + i].toString(16).padStart(2, '0').toUpperCase());
  console.log(`RVA 0x${rva.toString(16).toUpperCase()}  func=${fn ? `0x${fn.begin.toString(16).toUpperCase()}-0x${fn.end.toString(16).toUpperCase()} (size 0x${(fn.end-fn.begin).toString(16).toUpperCase()})` : 'NONE'}`);
  console.log('  bytes: ' + bytes.join(' '));
}
