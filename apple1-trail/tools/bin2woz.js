#!/usr/bin/env node
// bin2woz.js - turn a raw binary into text you can paste into WozMon.
// Usage: node bin2woz.js <input.bin> <load-address-hex> > out.txt
// Each line is "ADDR: XX XX ..." (8 bytes), ending with "ADDRR" to run.
const fs = require("fs");

const [, , file, addrArg] = process.argv;
if (!file || !addrArg) {
  console.error("usage: bin2woz.js <file.bin> <load address in hex>");
  process.exit(1);
}
const data = fs.readFileSync(file);
const start = parseInt(addrArg, 16);
const hex = (n, w) => n.toString(16).toUpperCase().padStart(w, "0");

const lines = [];
for (let i = 0; i < data.length; i += 8) {
  const bytes = Array.from(data.subarray(i, i + 8), (b) => hex(b, 2));
  lines.push(`${hex(start + i, 4)}: ${bytes.join(" ")}`);
}
lines.push(`${hex(start, 4)}R`);
process.stdout.write(lines.join("\r\n") + "\r\n");
