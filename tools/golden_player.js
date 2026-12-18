#!/usr/bin/env node
/* Record the web game's player physics as reference runs for the C tests.
 *
 * Usage: node tools/golden_player.js <web src dir> > tests/golden/player.txt
 *        node tools/golden_player.js <web src dir> --hazards > tests/golden/hazards.txt
 *        node tools/golden_player.js <web src dir> --desert > tests/golden/desert.txt
 *
 * Each run plays a level with scripted pseudo-random inputs through the real
 * core.js (stepWorld) and logs every 1/120 s step:
 *   run <level> <seed> [<x> <y>]                  x y: the player is placed there first (an idle run)
 *   s <input bits> <x> <y> <vx> <vy> <onGround>   bits: 1 left 2 right 4 jump held 8 jump pressed
 *   h <values>                                    --hazards: ghosts (x y), bats (x y state), fireballs (x vx),
 *                                                 boss (x tt), alarm t
 *   end <die|exit|nuke|valve|princess|timeout> <cause or kind>
 * player.txt plays without the moving hazards (ghosts, bats, fireball, boss, lever, valve), hazards.txt with them.
 */
const fs = require('fs'), vm = require('vm'), path = require('path');
const dir = process.argv[2];
if (!dir) { console.error('usage: golden_player.js <web src dir>'); process.exit(1); }
const src = ['levels.js', 'core.js'].map(f => fs.readFileSync(path.join(dir, f), 'utf8')).join('\n');
const ctx = {}; vm.createContext(ctx);
vm.runInContext(src + '\nthis.X = { makeWorld, stepWorld, PHYS, grounded };', ctx);
const { makeWorld, stepWorld, PHYS, grounded } = ctx.X;

const DESERT = process.argv.includes('--desert'); /* world 2: the camera and the desert's foes */
const HAZ = DESERT || process.argv.includes('--hazards');
const LEVELS = DESERT ? ['D1', 'D2'] : HAZ ? ['L2', 'L3', 'L5', 'L6', 'L7', 'L8', 'L9', 'L10', 'C1', 'C2'] : ['title', 'L1', 'L2', 'L3', 'L4', 'L5', 'L6', 'L7', 'L8', 'L9', 'L10', 'C1', 'C2'];
const RUNS = DESERT ? 8 : 3, STEPS = HAZ ? 900 : 500;
/* idle runs: next to level 2's red lever (the countdown and the blast), level 10's valve, under the cemetery's bat */
const PLACED = DESERT ? [] : HAZ ? [['L2', 584, 436, 1300], ['L10', 584, 436, 50], ['C1', 300, 436, 900]] : [];
const BAT_STATES = { roost: 0, hover: 1, warn: 2, dive: 3, climb: 4 };
const hazLine = w => 'h ' + [
  ...w.ghosts.flatMap(g => [g.x, g.y]), ...w.bats.flatMap(b => [b.x, b.y, BAT_STATES[b.state]]),
  ...w.bullets.flatMap(b => [b.x, b.vx]), ...(w.boss ? [w.boss.x, w.boss.tt] : []), w.alarm ? w.alarm.t : 0,
  ...(w.cam ? [w.cam.x] : []), ...w.skels.map(s => s.x), ...w.rollers.flatMap(r => [r.x, r.ang]), ...w.crocs.map(c => c.x), ...w.eagles.flatMap(e => [e.x, e.y])].map(f).join(' ');

function lcg(seed) { let s = seed >>> 0; return () => ((s = (Math.imul(s, 1664525) + 1013904223) >>> 0) / 4294967296); }
const f = v => (Math.abs(v) < 5e-5 ? 0 : v).toFixed(4);

const out = [];
const runs = [];
for (const id of LEVELS) for (let seed = 1; seed <= RUNS; seed++) runs.push([id, seed]);
for (const [id, x, y, steps] of PLACED) runs.push([id, 0, x, y, steps]);
for (const [id, seed, px, py, steps] of runs) {
  const w = makeWorld(id, () => 0.5), rnd = lcg(seed * 7919 + id.length * 31 + id.charCodeAt(id.length - 1));
  if (!HAZ) { w.ghosts = []; w.bats = []; w.bullets = []; w.boss = null; w.levers = []; w.valve = null; w.princess = null; }
  const p = w.player;
  if (seed === 0) { p.x = p.px = px; p.y = p.py = py; p.onGround = grounded(w, p); out.push(`run ${id} 0 ${px} ${py}`); }
  else out.push(`run ${id} ${seed}`);
  let seg = 0, dirv = 0, hold = 0, press = false, end = 'end timeout -';
  for (let i = 0; i < (steps || STEPS); i++) {
    if (seed === 0) seg = 1e9; /* idle */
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
    if (HAZ) out.push(hazLine(w));
    const e = ev.find(e => ['die', 'exit', 'nuke', 'valve', 'princess'].includes(e.type));
    if (e) { end = `end ${e.type} ${e.type === 'die' ? e.cause : e.type === 'exit' ? e.kind : '-'}`; break; }
  }
  out.push(end);
}
process.stdout.write(out.join('\n') + '\n');
