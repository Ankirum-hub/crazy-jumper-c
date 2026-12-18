/* ---------- sprite jobs for tools/export_sprites.py ----------
   Runs inside the web game's scope (appended to its code), so every drawing function of art.js and game.js is
   reachable. Each job draws one sprite in logical pixels around its own origin; the exporter renders it at 2x
   and trims it. Group and sprite names are stable: the C code loads them by name. */
const SPR_SCALE = 2;
const SPR = {};
function sprite(group, name, bounds, draw, keep) { (SPR[group] = SPR[group] || []).push({ name, bounds, draw, keep }); }

function sprRender(job) {
  const [x0, y0, x1, y1] = job.bounds, S = SPR_SCALE;
  const c = document.createElement('canvas');
  c.width = Math.ceil((x1 - x0) * S); c.height = Math.ceil((y1 - y0) * S);
  const g = c.getContext('2d');
  g.setTransform(S, 0, 0, S, -x0 * S, -y0 * S);
  job.draw(g);
  if (job.keep) return { png: c.toDataURL('image/png'), ox: x0, oy: y0 };
  const d = g.getImageData(0, 0, c.width, c.height).data;
  let a = c.width, b = c.height, e = -1, f = -1;
  for (let y = 0; y < c.height; y++) for (let x = 0; x < c.width; x++) {
    if (d[(y * c.width + x) * 4 + 3] === 0) continue;
    if (x < a) a = x; if (x > e) e = x; if (y < b) b = y; if (y > f) f = y;
  }
  if (e < 0) return null;
  if (a === 0 || b === 0 || e === c.width - 1 || f === c.height - 1) console.warn('sprite touches its bounds: ' + job.name);
  const o = document.createElement('canvas'); o.width = e - a + 1; o.height = f - b + 1;
  o.getContext('2d').drawImage(c, -a, -b);
  return { png: o.toDataURL('image/png'), ox: x0 + a / S, oy: y0 + b / S };
}

/* ---- level backgrounds: the static scenery behind the tiles (paintBackground) ---- */
const SPR_LEVELS = ['title', 'L1', 'L2', 'L3', 'L4', 'L5', 'L6', 'L7', 'L8', 'L9', 'L10', 'C1', 'C2', 'end'];
for (const id of SPR_LEVELS) sprite('backgrounds', id, [0, 0, WW, WH], g => paintBackground(g, LEVELS[id].theme, id, false), true);

/* ---- tiles: one sprite per theme, neighbour mask and variant ----
   mask bits: 1 a block above, 2 on the right, 4 below, 8 on the left. Each sprite holds the block, its rounded
   corners, its cap (grass, moss), and its drop shadow. The C code darkens blocks deep under others itself. */
const SPR_TILE_THEMES = ['sky', 'meadow', 'sunset', 'night', 'castle', 'grave', 'graveGreen', 'hall'];
const SPR_VARIANTS = [[11, 13], [17, 9], [23, 15], [29, 11]];
const sprRenderOne = eval('(' + renderTiles.toString()
  .replace('function renderTiles(g, w, theme)', 'function (g, w, theme, ONLY)')
  .split('for (let ty = 0; ty < ROWS; ty++) for (let tx = 0; tx < COLS; tx++)').join('for (const [tx, ty] of ONLY)')
  .replace("T.style === 'grass' || T.style === 'slate' ? depth : 0", '0') + ')');
function sprTile(g, theme, mask, v) {
  const [tx, ty] = SPR_VARIANTS[v], grid = new Uint8Array(COLS * ROWS).fill(EMPTY), set = (x, y) => { grid[y * COLS + x] = CH('#'); };
  set(tx, ty);
  if (mask & 1) set(tx, ty - 1); if (mask & 2) set(tx + 1, ty); if (mask & 4) set(tx, ty + 1); if (mask & 8) set(tx - 1, ty);
  g.translate(-tx * 16, -ty * 16);
  sprRenderOne(g, { grid }, theme, [[tx, ty]]);
}
for (const theme of SPR_TILE_THEMES) for (let m = 0; m < 16; m++) for (let v = 0; v < 4; v++) {
  sprite('tiles/' + theme, `m${m}_v${v}`, [-2, -8, 22, 24], g => sprTile(g, theme, m, v));
}

/* ---- the explorer, in parts (drawExplorer): the C code poses them like the web game ----
   Frame: his feet at (0, 0), facing right, before squash and the bob of the body. */
function sprPen(g) { g.lineJoin = 'round'; g.lineCap = 'round'; g.lineWidth = 1.2; g.strokeStyle = OL; }
sprite('explorer', 'leg', [-6, -4, 8, 12], g => { sprPen(g); leg(g, 0, 0, 0); });
sprite('explorer', 'arm', [-5, -5, 5, 12], g => { sprPen(g); arm(g, 0, 0, 0); });
sprite('explorer', 'backpack', [-13, -22, -1, -6], g => {
  sprPen(g); g.fillStyle = '#995a2d'; rr(g, -10, -18.6, 6.4, 9.2, 2.2); g.fill(); g.stroke();
  g.fillStyle = '#c47b43'; g.fillRect(-9.2, -14.8, 4.8, 1.3);
});
sprite('explorer', 'torso', [-9, -21, 9, -5], g => {
  sprPen(g);
  const sh = g.createLinearGradient(-6, 0, 6, 0); sh.addColorStop(0, '#e6c27c'); sh.addColorStop(1, '#c49a55');
  g.fillStyle = sh; rr(g, -5.8, -18, 11.6, 11.4, 3.8); g.fill(); g.stroke();
  g.fillStyle = '#7a4a26'; g.fillRect(-5.6, -9.4, 11.2, 1.9);
  g.fillStyle = '#e8cf8a'; g.fillRect(1.4, -9.4, 2.4, 1.9);
  g.fillStyle = 'rgba(120,80,30,0.35)'; rr(g, 1.2, -15.6, 3.2, 2.6, 0.8); g.fill();
});
sprite('explorer', 'holster', [-9, -15, 6, -1], g => { sprPen(g); explorerHolster(g, 0, false); });
sprite('explorer', 'holster_empty', [-9, -15, 6, -1], g => { sprPen(g); explorerHolster(g, 0, true); });
for (const [col, c] of [['red', '#e8483a'], ['blue', '#2f7fe0'], ['purple', '#8a3ad8']]) {
  sprite('explorer', 'scarf_knot_' + col, [-7, -21, 7, -11], g => {
    sprPen(g); g.fillStyle = c; g.beginPath(); g.moveTo(-4.6, -18); g.lineTo(4.4, -18); g.lineTo(-0.4, -13.8); g.closePath(); g.fill(); g.stroke();
  });
  sprite('explorer', 'scarf_tail_' + col, [-8, -3, 2, 6], g => { /* origin: the knot, (-4, -17.4) of his frame; it turns about it */
    sprPen(g); g.translate(4, 17.4);
    g.fillStyle = c; g.beginPath(); g.moveTo(-4, -17.4); g.lineTo(-9.5, -16); g.lineTo(-8.2, -14); g.closePath(); g.fill(); g.stroke();
  });
}
/* the head around (1, 0): hy = 0 here; the C code puts it at hy = -23.2 + bob */
for (const face of ['normal', 'blink', 'shock', 'dead', 'love']) {
  sprite('explorer', 'head_' + face, [-11, -11, 13, 9], g => {
    explorerHead(g, 0, { face: face === 'blink' || face === 'normal' ? undefined : face, blink: face === 'blink', noHat: true, noMask: true, blush: 0, kiss: 0, t: 0, hat: 0 });
  });
}
sprite('explorer', 'blush', [-6, -3, 7, 6], g => {
  g.fillStyle = 'rgba(255,60,100,0.55)'; ell(g, 2.8, 2.4, 3, 1.9); g.fill(); ell(g, -2.4, 1.4, 2, 2.2); g.fill();
  g.strokeStyle = 'rgba(200,30,70,0.7)'; g.lineWidth = 0.7; g.beginPath();
  for (let i = 0; i < 3; i++) { g.moveTo(1.2 + i * 1.4, 3.4); g.lineTo(2.2 + i * 1.4, 1.6); }
  g.stroke();
});
for (const kind of ['safari', 'gold', 'top', 'beret']) {
  sprite('explorer', 'hat_' + kind, [-16, -16, 16, 8], g => drawHat(g, 0, kind === 'safari' ? 'none' : kind));
}

/* ---- drifting clouds (makeClouds in game.js): 6 per theme (4 at sunset), drawn at their logical size ---- */
for (const theme of ['sky', 'meadow', 'sunset', 'grave', 'graveGreen']) {
  const th = THEMES[theme];
  for (let i = 0; i < 6; i++) {
    const cl = makeCloud(SPR_SCALE, 100 + i * 17, th.cloud, th.cloudS);
    sprite('clouds', `${theme}_${i}`, [0, 0, cl.c.width / SPR_SCALE, cl.c.height / SPR_SCALE], g => g.drawImage(cl.c, 0, 0, cl.c.width / SPR_SCALE, cl.c.height / SPR_SCALE), true);
  }
}

/* ---- level props, drawn where they stand (their origin is in level coordinates): <level>_<n> for the n-th
   'prop' entity, <level>_stake<n> for level 7's stakes; L4's two-coloured corridor is drawn whole (L4_tiles) ---- */
for (const id of SPR_LEVELS) {
  const w = makeWorld(id, () => 0.5), T = THEMES[LEVELS[id].theme];
  w.props.forEach((p, i) => sprite('props', `${id}_${i}`, [0, 0, WW, WH], g => {
    if (p.kind === 'deadtree') drawDeadTree(g, p.x, p.y, p.h || WH - TILE);
    else if (p.kind === 'cross') drawGraveCross(g, T, p.x, p.y);
    else if (p.kind === 'headstone') drawHeadstone(g, T, p.x, p.y);
    else if (p.kind === 'columbarium') drawColumbarium(g, T, p.x, p.y);
    else if (p.kind === 'fence') drawFence(g, T, p.x, p.y, p.h);
  }));
  w.spikes.forEach((sp, i) => sprite('props', `${id}_stake${i}`, [0, 0, WW, WH], g => drawSpike(g, sp)));
  if (T.style === 'choice') sprite('props', `${id}_tiles`, [0, 0, WW, WH], g => renderTiles(g, w, LEVELS[id].theme));
}

/* ---- level objects ---- */
sprite('objects', 'glow', [-32, -32, 32, 32], g => glow(g, 0, 0, 32, 'rgba(255,255,255,A)', 1), true); /* tinted and scaled by the C code */
sprite('objects', 'exit_post', [8, 8, 24, 36], g => {
  g.lineJoin = 'round'; g.lineWidth = 1.4; g.strokeStyle = '#3c2210'; g.fillStyle = '#7d4c27'; rr(g, 16 - 2.6, 12, 5.2, 20.5, 1.5); g.fill(); g.stroke();
});
sprite('objects', 'exit_board', [-18, -11, 18, 11], g => { /* swings about its middle, (16, 10) from the exit's corner */
  g.lineJoin = 'round'; g.lineWidth = 1.4; g.strokeStyle = '#3c2210';
  const bd = g.createLinearGradient(0, -8, 0, 8); bd.addColorStop(0, '#d9a061'); bd.addColorStop(1, '#a86a38');
  g.fillStyle = bd; rr(g, -15, -8, 30, 16, 3); g.fill(); g.stroke();
  g.strokeStyle = 'rgba(80,40,15,0.35)'; g.lineWidth = 0.8; g.beginPath(); g.moveTo(-14, 0); g.lineTo(14, 0); g.stroke();
  g.fillStyle = '#5a3418'; ell(g, -12.5, -5.5, 0.9, 0.9); g.fill(); ell(g, 12.5, -5.5, 0.9, 0.9); g.fill();
  fitSize(g, 'EXIT', 10.5, 21); g.textAlign = 'center'; g.textBaseline = 'middle';
  g.lineWidth = 2.4; g.strokeStyle = '#4a2a12'; g.strokeText('EXIT', -1.5, 0.8); g.fillStyle = '#fff4d6'; g.fillText('EXIT', -1.5, 0.8);
  g.fillStyle = '#fff4d6'; g.beginPath(); g.moveTo(10.5, -2.5); g.lineTo(13.5, 0.6); g.lineTo(10.5, 3.6); g.closePath(); g.fill();
});

window.__sprites = {
  list: groups => Object.keys(SPR).filter(k => !groups.length || groups.some(g => k === g || k.startsWith(g + '/')))
    .flatMap(k => SPR[k].map(j => [k, j.name])),
  render: (group, name) => sprRender(SPR[group].find(j => j.name === name)),
};
