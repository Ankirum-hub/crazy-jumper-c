#!/usr/bin/env node
/* Export the web game's levels (src/levels.js) to text files read by the C game.
 *
 * Usage: node tools/export_levels.js <web src dir> <out dir> [ids...]
 *
 * File format (assets/levels/<id>.txt), one item per line:
 *   name <text>              level name
 *   theme <word>             art theme
 *   next <id>                where the exit leads, when not the usual order
 *   tiles <cols> <rows>      followed by <rows> lines of <cols> characters
 *   ent <kind> <args...>     an entity, args in the order of the web game's ents
 *                            arrays: numbers as is, strings in double quotes
 * Lines starting with # are comments.
 */
const fs = require('fs'), vm = require('vm'), path = require('path');

const WORLD1 = ['title', 'L1', 'L2', 'L3', 'L4', 'L5', 'L6', 'L7', 'L8', 'L9', 'L10', 'C1', 'C2', 'end', 'bonus', 'wardrobe'];

function loadLevels(srcDir) {
  const ctx = {};
  vm.createContext(ctx);
  vm.runInContext(fs.readFileSync(path.join(srcDir, 'levels.js'), 'utf8') + '\nthis.LEVELS = LEVELS;', ctx);
  return ctx.LEVELS;
}

function arg(v) {
  if (typeof v === 'number') return String(v);
  if (typeof v === 'string') {
    if (/["\n]/.test(v)) throw new Error('unsupported string ' + JSON.stringify(v));
    return '"' + v + '"';
  }
  if (v === undefined || v === null) return '-';
  throw new Error('unsupported value ' + JSON.stringify(v));
}

function exportLevel(id, def) {
  const known = new Set(['name', 'theme', 'next', 'tiles', 'ents']);
  const extra = Object.keys(def).filter(k => !known.has(k));
  if (extra.length) throw new Error(id + ': fields not exported yet: ' + extra.join(', '));
  const out = ['# exported from the web game by tools/export_levels.js', 'name ' + def.name, 'theme ' + def.theme];
  if (def.next) out.push('next ' + def.next);
  out.push('tiles ' + def.tiles[0].length + ' ' + def.tiles.length, ...def.tiles);
  for (const e of def.ents) out.push('ent ' + e[0] + (e.length > 1 ? ' ' + e.slice(1).map(arg).join(' ') : ''));
  return out.join('\n') + '\n';
}

function main() {
  const [srcDir, outDir, ...ids] = process.argv.slice(2);
  if (!srcDir || !outDir) { console.error('usage: export_levels.js <web src dir> <out dir> [ids...]'); process.exit(1); }
  const LEVELS = loadLevels(srcDir);
  for (const id of ids.length ? ids : WORLD1) {
    fs.writeFileSync(path.join(outDir, id + '.txt'), exportLevel(id, LEVELS[id]));
  }
  console.log('exported', (ids.length ? ids : WORLD1).length, 'levels');
}

main();
