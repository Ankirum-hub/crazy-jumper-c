#!/usr/bin/env node
/* Record the web game's player physics as reference runs for the C tests.
 *
 * Usage: node tools/golden_player.js <web src dir> > tests/golden/player.txt
 *
 * Each run plays a level with scripted pseudo-random inputs through the real
 * core.js (stepWorld), the moving hazards removed (ghosts, bats, fireball,
 * boss, lever, valve: they are not ported yet), and logs every 1/120 s step:
 *   run <level> <seed>
 *   s <input bits> <x> <y> <vx> <vy> <onGround>   bits: 1 left 2 right 4 jump held 8 jump pressed
 *   end <die|exit|timeout> <cause or kind>
 */
const fs = require('fs'), vm = require('vm'), path = require('path');
const dir = process.argv[2];
if (!dir) { console.error('usage: golden_player.js <web src dir>'); process.exit(1); }
const src = ['levels.js', 'core.js'].map(f => fs.readFileSync(path.join(dir, f), 'utf8')).join('\n');
const ctx = {}; vm.createContext(ctx);
vm.runInContext(src + '\nthis.X = { makeWorld, stepWorld, PHYS };', ctx);
const { makeWorld, stepWorld, PHYS } = ctx.X;

const LEVELS = ['title', 'L1', 'L2', 'L3', 'L4', 'L5', 'L6', 'L7', 'L8', 'L9', 'L10', 'C1', 'C2'];
const RUNS = 3, STEPS = 500;

function lcg(seed) { let s = seed >>> 0; return () => ((s = (Math.imul(s, 1664525) + 1013904223) >>> 0) / 4294967296); }
const f = v => (Math.abs(v) < 5e-5 ? 0 : v).toFixed(4);

const out = [];
for (const id of LEVELS) for (let seed = 1; seed <= RUNS; seed++) {
  const w = makeWorld(id, () => 0.5), rnd = lcg(seed * 7919 + id.length * 31 + id.charCodeAt(id.length - 1));
  w.ghosts = []; w.bats = []; w.bullets = []; w.boss = null; w.levers = []; w.valve = null; w.princess = null;
  const p = w.player;
  out.push(`run ${id} ${seed}`);
  let seg = 0, dirv = 0, hold = 0, press = false, end = 'end timeout -';
  for (let i = 0; i < STEPS; i++) {
    if (seg <= 0) {
      const r = rnd();
      dirv = seed === 3 ? (r < 0.35 ? 1 : r < 0.85 ? -1 : 0) : (r < 0.55 ? 1 : r < 0.85 ? -1 : 0);
      seg = 8 + Math.floor(rnd() * 70);
      if (rnd() < 0.6) { press = true; hold = Math.floor(rnd() * 60); }
    }
    seg--;
    const inp = { left: dirv < 0, right: dirv > 0, jumpHeld: hold > 0 || press, jumpPressed: press, down: false };
    const bits = (inp.left ? 1 : 0) | (inp.right ? 2 : 0) | (inp.jumpHeld ? 4 : 0) | (inp.jumpPressed ? 8 : 0);
    press = false; if (hold > 0) hold--;
    const ev = stepWorld(w, inp, PHYS.dt);
    out.push(`s ${bits} ${f(p.x)} ${f(p.y)} ${f(p.vx)} ${f(p.vy)} ${p.onGround ? 1 : 0}`);
    const e = ev.find(e => e.type === 'die' || e.type === 'exit');
    if (e) { end = `end ${e.type} ${e.type === 'die' ? e.cause : e.kind}`; break; }
  }
  out.push(end);
}
process.stdout.write(out.join('\n') + '\n');
