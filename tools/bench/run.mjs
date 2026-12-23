// Runs an RP2040 .bin in rp2040js and prints what it sends over UART0 until "DONE".
//   usage: node run.mjs firmware.bin bootrom.ts
import { Simulator } from 'rp2040js';
import fs from 'fs';

const bootrom = fs.readFileSync(process.argv[3], 'utf8').split('new Uint32Array([')[1].match(/0x[0-9a-fA-F]+/g).map(Number);
const sim = new Simulator();
const mcu = sim.rp2040;
mcu.loadBootrom(new Uint32Array(bootrom));
mcu.flash.set(fs.readFileSync(process.argv[2]), 0);
mcu.core.PC = 0x10000000;
let line = '';
mcu.uart[0].onByte = (b) => {
  if (b !== 10) { line += String.fromCharCode(b); return; }
  if (line.startsWith('DONE')) process.exit(0);
  console.log(line);
  line = '';
};
setTimeout(() => { console.error('timeout: the benchmark did not finish'); process.exit(1); }, 600000);
sim.execute();
