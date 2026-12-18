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
const SPR_LEVELS = ['title', 'L1', 'L2', 'L3', 'L4', 'L5', 'L6', 'L7', 'L8', 'L9', 'L10', 'C1', 'C2', 'end', 'D1', 'D2'];
for (const id of SPR_LEVELS) sprite('backgrounds', id, [0, 0, WW, WH], g => paintBackground(g, LEVELS[id].theme, id, false), true);
sprite('backgrounds', 'select', [0, 0, WW, WH], g => paintBackground(g, 'sky', 'select', false), true); /* the level selector: no level, the sky theme */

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
for (const theme of ['sky', 'meadow', 'sunset', 'grave', 'graveGreen', 'desert']) {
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

/* ---- world 1's foes and level 2 / level 10 objects (group foes) ----
   Animated drawings are exported as frames over one period of their motion; the C code picks the frame. */
const SPR_GHOST_FRAMES = 12, SPR_BAT_FRAMES = 12, SPR_BULLET_FRAMES = 12, SPR_WARN_FRAMES = 8, SPR_PRINCESS_FRAMES = 12;
/* ghost, centred on (x + 16, y + 17); one period of its tail is 2 pi / 6 s */
for (const dir of [1, -1]) for (let i = 0; i < SPR_GHOST_FRAMES; i++) {
  const t = i / SPR_GHOST_FRAMES * TAU / 6;
  sprite('foes', `ghost_${dir > 0 ? 'r' : 'l'}${i}`, [-28, -28, 28, 28], g => drawGhost(g, -16, -17, dir, t, 0, 0, 0, 0));
  sprite('foes', `hazmat_${dir > 0 ? 'r' : 'l'}${i}`, [-34, -34, 34, 34], g => drawHazmatGhost(g, dir, t, 0, 0));
}
/* bats (facing right; flipped by the C code): flying (wings: sin(t * 19)), diving, shrieking, asleep */
for (let i = 0; i < SPR_BAT_FRAMES; i++) sprite('foes', `bat_fly${i}`, [-24, -24, 24, 24], g => drawBat(g, 0, 0, i / SPR_BAT_FRAMES * TAU / 19, 1, 'fly', 0));
sprite('foes', 'bat_dive', [-24, -24, 24, 24], g => drawBat(g, 0, 0, 0, 1, 'dive', 0));
for (let i = 0; i < SPR_WARN_FRAMES; i++) sprite('foes', `bat_warn${i}`, [-24, -24, 26, 24], g => drawBat(g, 0, 0, i / SPR_WARN_FRAMES * 9 / 26 + 3 * TAU / 70, 1, 'warn', 0)); /* t chosen so the shudder is 0: the C code shakes it */
sprite('foes', 'bat_asleep', [-10, -2, 10, 26], g => { /* (0, 0): where its feet grip, minus 8 px; the C code sways it */
  const keep = Math.sin; Math.sin = () => 0; try { drawBatAsleep(g, 0, 8, -1e9); } finally { Math.sin = keep; } });
/* level 9's fireball flying left (the C code flips it): its additive flame and glow, the core drawn by the C code */
for (let i = 0; i < SPR_BULLET_FRAMES; i++) sprite('foes', `fireball${i}`, [-24, -24, 24, 24], g => { /* drawBullet's additive part */
  const t = i / SPR_BULLET_FRAMES * TAU / 31, d = 1;
  glow(g, 0, 0, 17, 'rgba(255,120,30,A)', 0.6);
  [['255,70,20', 0.55, 5.4, 15], ['255,150,45', 0.6, 4.3, 12], ['255,232,150', 0.75, 3, 8]].forEach(([c, a, r, L], j) => {
    const len = L + 3.5 * Math.sin(t * 31 + j * 2.1), wob = Math.sin(t * 23 + j * 1.7) * 1.3;
    g.fillStyle = `rgba(${c},${a})`; g.beginPath(); g.moveTo(0, -r);
    g.quadraticCurveTo(d * len * 0.55, -r * 0.9 + wob, d * len, wob * 0.6);
    g.quadraticCurveTo(d * len * 0.55, r * 0.9 + wob, 0, r); g.closePath(); g.fill();
  });
  glow(g, 0, 0, 8, 'rgba(255,220,120,A)', 0.9);
});
/* level 2: the red lever (arm turning about its pivot, base), the warning sign, the bunker rising */
sprite('foes', 'lever_arm', [-6, -24, 6, 2], g => {
  g.lineJoin = 'round'; g.lineWidth = 1.3; g.strokeStyle = '#1c2230';
  g.fillStyle = '#c92a2a'; rr(g, -1.6, -17, 3.2, 17, 1.4); g.fill(); g.stroke();
  g.fillStyle = '#ff4a4a'; ell(g, 0, -18, 3.8, 3.8); g.fill(); g.stroke();
  g.fillStyle = 'rgba(255,255,255,0.6)'; ell(g, -1.2, -19.2, 1.2, 1); g.fill();
});
sprite('foes', 'lever_base', [-13, -12, 13, 2], g => { /* (0, 0): the middle of its foot */
  g.lineJoin = 'round'; g.lineWidth = 1.3; g.strokeStyle = '#1c2230';
  const bx = g.createLinearGradient(0, -10, 0, 0); bx.addColorStop(0, '#7f8aa0'); bx.addColorStop(1, '#4d566a');
  g.fillStyle = bx; rr(g, -11, -10, 22, 10, 2.5); g.fill(); g.stroke();
  g.fillStyle = '#2a3040'; ell(g, -7.5, -5, 1, 1); g.fill(); ell(g, 7.5, -5, 1, 1); g.fill();
});
for (const id of SPR_LEVELS) (LEVELS[id].ents || []).filter(e => e[0] === 'sign').forEach((e, i) => {
  sprite('foes', `${id}_sign${i}`, [-60, -80, 60, 6], g => drawSign(g, -52, -72, e[3], 0, 0)); /* (0, 0): the foot of the sign, its pivot */
});
const SPR_BUNKER_FRAMES = 16;
for (let i = 0; i <= SPR_BUNKER_FRAMES; i++) sprite('foes', `bunker${i}`, [-22, -60, 22, 6], g => drawBunker(g, -13, -32, i / SPR_BUNKER_FRAMES, 3 * Math.PI / 28, 0)); /* (0, 0): its base, light off */
/* level 10: the pipe along the ceiling, the valve and its wheel, the cage (back bars, front), the princess inside, the help bubble */
sprite('foes', 'pipe', [-6, -2, 626, 466], g => drawPipe(g, 0, 0, 0, 0));
sprite('foes', 'valve_body', [-16, -10, 20, 30], g => { /* drawValve without its wheel; (0, 0): the wheel's axle */
  const cx = PIPE_X - 6, cy = 6;
  g.translate(-cx, -cy - 1);
  g.fillStyle = 'rgba(10,5,20,0.3)'; ell(g, cx, PIPE_FLOOR - 432, 12, 2.5); g.fill();
  g.fillStyle = '#c69a3a'; g.strokeStyle = '#3a2810'; g.lineWidth = 1.3; rr(g, PIPE_X - 9, cy - 5, 18, 22, 4); g.fill(); g.stroke();
  g.fillStyle = 'rgba(255,240,190,0.5)'; g.fillRect(PIPE_X - 7, cy - 3, 3, 18);
  g.fillStyle = '#8a6a2a'; g.fillRect(cx - 2, cy - 1, 10, 4);
});
sprite('foes', 'valve_wheel', [-14, -14, 14, 14], g => {
  g.strokeStyle = '#7a0f1c'; g.lineWidth = 4.2; g.beginPath(); g.arc(0, 0, 9, 0, TAU); g.stroke();
  g.strokeStyle = '#e8343f'; g.lineWidth = 2.6; g.beginPath(); g.arc(0, 0, 9, 0, TAU); g.stroke();
  g.strokeStyle = '#b81d2a'; g.lineWidth = 2; g.beginPath(); for (let i = 0; i < 4; i++) { const a = i * Math.PI / 2; g.moveTo(0, 0); g.lineTo(Math.cos(a) * 8.5, Math.sin(a) * 8.5); } g.stroke();
  g.fillStyle = '#ffd34a'; ell(g, 0, 0, 2.6, 2.6); g.fill();
  g.fillStyle = '#ffffff'; ell(g, -4.6, -6.6, 1.2, 0.8); g.fill();
});
/* the cage, (0, 0) its top-left corner, without its chain (the C code draws the chain down from the pipe): drawCage
   draws the back bars, then the princess (inner), then the front, whose door swings open (cage_open0..8) */
const SPR_CAGE_OPEN = 8;
sprite('foes', 'cage_back', [-4, -8, 44, 60], g => { try { drawCage(g, 0, 0, 0, 0, () => { throw 0; }); } catch (e) { if (e !== 0) throw e; } });
for (let i = 0; i <= SPR_CAGE_OPEN; i++) sprite('foes', `cage_open${i}`, [-4, -8, 64, 60], g => drawCage(g, 0, 0, 0, i / SPR_CAGE_OPEN, () => g.clearRect(-1e4, -1e4, 2e4, 2e4)));
for (let i = 0; i < SPR_PRINCESS_FRAMES; i++) sprite('foes', `princess_wave${i}`, [-16, -48, 16, 4], g => drawPrincess(g, -16, -32, i / SPR_PRINCESS_FRAMES * TAU / 10, false)); /* (0, 0): her feet */
sprite('foes', 'trefoil', [-40, -40, 40, 40], g => drawTrefoil(g, 0, 0, 36, '#ffffff', 'rgba(0,0,0,0)')); /* the countdown's radiation sign, tinted by the C code */
sprite('foes', 'help', [-30, -16, 30, 16], g => drawHelpBubble(g, -16, -6, 0)); /* (0, 0): the bubble's centre; the C code bobs it */
sprite('foes', 'help_comeback', [-50, -16, 50, 16], g => drawHelpBubble(g, -16, -6, 0, 'COME BACK!'));
/* the princess freed (happy: arms waving, sin(t * 9)), crying, and puckering up for the kiss; facing left, (0, 0) her feet */
for (let i = 0; i < SPR_PRINCESS_FRAMES; i++) {
  const t = i / SPR_PRINCESS_FRAMES * TAU / 9;
  sprite('foes', `princess_happy${i}`, [-18, -48, 18, 4], g => drawPrincess(g, -16, -32, t, true));
  sprite('foes', `princess_cry${i}`, [-18, -48, 18, 4], g => drawPrincess(g, -16, -32, t, false, 1, 1, { cry: true }));
  sprite('foes', `princess_pucker${i}`, [-18, -48, 18, 4], g => drawPrincess(g, -16, -32, t, true, 1, 1, { face: -1, pucker: true }));
}

/* level 10's boss (drawBoss) in parts, in the coordinates of his 200x210 box: the C code walks and poses them.
   The head turns about (96, 70) and has one sprite per opening of the mouth (roar 0..1); the eyes' red glow and the
   fork arm (a stretched capsule) are drawn by the C code; the fork turns about the fist, (70, 116). */
const BC = '#b8692e', BCD = '#8c4b1f', BICE = '#fff7ec', BLINE = '#3a1a09', SPR_ROARS = 10;
sprite('foes', 'boss_leg_back', [96, 144, 148, 200], g => {
  g.lineJoin = 'round'; g.lineCap = 'round'; g.lineWidth = 3; g.strokeStyle = BLINE;
  cookieShape(g, BCD, 104, 152, 36, 42, 15); g.strokeStyle = BICE; g.lineWidth = 2.6; icingZig(g, 108, 136, 180, 2.5, 6);
});
sprite('foes', 'boss_leg_front', [54, 144, 106, 200], g => {
  g.lineJoin = 'round'; g.lineCap = 'round'; g.lineWidth = 3; g.strokeStyle = BLINE;
  cookieShape(g, BC, 62, 152, 36, 42, 15); g.strokeStyle = BICE; g.lineWidth = 2.6; icingZig(g, 66, 94, 180, 2.5, 6);
});
sprite('foes', 'boss_body', [50, 76, 166, 178], g => { /* the back arm and the body with its candy buttons */
  g.lineJoin = 'round'; g.lineCap = 'round'; g.lineWidth = 3; g.strokeStyle = BLINE;
  g.save(); g.translate(140, 102); g.rotate(-0.25); cookieShape(g, BCD, -9, -4, 18, 40, 9); g.strokeStyle = BICE; g.lineWidth = 2.4; icingZig(g, -6, 6, 26, 2, 4); g.restore();
  g.strokeStyle = BLINE; g.lineWidth = 3;
  const tg = g.createLinearGradient(60, 84, 140, 170); tg.addColorStop(0, '#d98c4a'); tg.addColorStop(1, '#9b5422');
  cookieShape(g, tg, 58, 84, 84, 86, 26);
  [[100, 106, '#a64dff'], [100, 128, '#ff3d6e'], [100, 150, '#33ccff']].forEach(([x, y, c]) => {
    g.fillStyle = c; g.beginPath(); g.moveTo(x - 7, y + 4); g.quadraticCurveTo(x - 7, y - 7, x, y - 7); g.quadraticCurveTo(x + 7, y - 7, x + 7, y + 4); g.closePath(); g.fill(); g.lineWidth = 2; g.stroke();
    g.fillStyle = 'rgba(255,255,255,0.7)'; g.fillRect(x - 3, y - 4, 1.4, 1.4); g.fillRect(x + 1, y - 1, 1.4, 1.4);
  });
});
function sprBossHead(g, roar, mouthOnly) { /* mouthOnly: just the mouth, drawn again over his stuffed cheeks */
  g.translate(-96, -70); g.lineJoin = 'round'; g.lineCap = 'round';
  if (!mouthOnly) {
  const hg = g.createRadialGradient(80, 28, 10, 96, 50, 64); hg.addColorStop(0, '#e9a05d'); hg.addColorStop(0.6, '#c0732f'); hg.addColorStop(1, '#91501f');
  g.fillStyle = hg; g.strokeStyle = BLINE; g.lineWidth = 3.2; ell(g, 96, 50, 56, 44); g.fill(); g.stroke();
  g.strokeStyle = 'rgba(255,247,236,0.85)'; g.lineWidth = 2.2; g.setLineDash([5, 4]); ell(g, 96, 50, 49, 37.5); g.stroke(); g.setLineDash([]);
  g.fillStyle = 'rgba(90,40,10,0.35)'; [[120, 22], [132, 60], [72, 76], [118, 80], [60, 30]].forEach(([x, y]) => { ell(g, x, y, 1.8, 1.4); g.fill(); });
  g.fillStyle = 'rgba(255,80,80,0.35)'; ell(g, 52, 62, 8, 5); g.fill(); ell(g, 118, 62, 8, 5); g.fill();
  [[66, 47], [101, 47]].forEach(([x, y]) => {
    g.fillStyle = BICE; ell(g, x, y, 9, 8.5); g.fill(); g.strokeStyle = BLINE; g.lineWidth = 2; g.stroke();
    g.fillStyle = '#2a0a06'; ell(g, x - 2.5, y + 1, 4.5, 5); g.fill();
    g.fillStyle = '#ff4a3a'; ell(g, x - 2.5, y + 1, 1.8, 2); g.fill();
  });
  g.strokeStyle = BICE; g.lineWidth = 4.5;
  g.beginPath(); g.moveTo(52, 30); g.lineTo(77, 39); g.moveTo(90, 39); g.lineTo(114, 29); g.stroke();
  }
  if (roar > 0.04) {
    const o = roar;
    g.fillStyle = '#3a0d08'; g.beginPath(); g.moveTo(58, 72); g.quadraticCurveTo(83, 60 - 3 * o, 108, 72); g.quadraticCurveTo(83, 86 + 22 * o, 58, 72); g.fill();
    g.strokeStyle = BLINE; g.lineWidth = 2; g.stroke();
    g.fillStyle = '#c23a2e'; ell(g, 84, 76 + 13 * o, 11, 3 + 2.5 * o); g.fill();
    g.strokeStyle = BICE; g.lineWidth = 2; icingZig(g, 63, 103, 70.5 - o, 2.6, 7); icingZig(g, 69, 97, 77 + 12 * o, 2.2, 5);
  } else {
    g.fillStyle = '#3a0d08'; g.beginPath(); g.moveTo(60, 74); g.quadraticCurveTo(83, 62, 106, 74); g.quadraticCurveTo(83, 86, 60, 74); g.fill();
    g.strokeStyle = BICE; g.lineWidth = 2; icingZig(g, 64, 102, 74, 2.6, 7);
  }
}
for (let i = 0; i <= SPR_ROARS; i++) sprite('foes', `boss_head${i}`, [-62, -72, 62, 44], g => sprBossHead(g, i / SPR_ROARS));
sprite('foes', 'boss_fork', [-72, -24, 14, 26], g => { /* (0, 0): the fist, (70, 116) in his box */
  g.translate(-70, -116); g.lineJoin = 'round'; g.lineCap = 'round';
  g.fillStyle = forkMetal(g); g.strokeStyle = '#2d3442'; g.lineWidth = 2.2;
  rr(g, 24, 111, 44, 9, 4); g.fill(); g.stroke();
  g.beginPath(); g.moveTo(31, 96); g.quadraticCurveTo(22, 96, 22, 106); g.lineTo(22, 126); g.quadraticCurveTo(22, 137, 31, 137); g.quadraticCurveTo(34, 116.5, 31, 96); g.closePath(); g.fill(); g.stroke();
  [98, 113, 128].forEach(ty => { g.beginPath(); g.moveTo(24, ty); g.lineTo(5, ty + 1); g.lineTo(2, ty + 3.5); g.lineTo(5, ty + 6); g.lineTo(24, ty + 7); g.closePath(); g.fill(); g.stroke(); g.strokeStyle = 'rgba(255,255,255,0.8)'; g.lineWidth = 1; g.beginPath(); g.moveTo(21, ty + 2); g.lineTo(8, ty + 2.4); g.stroke(); g.strokeStyle = '#2d3442'; g.lineWidth = 2.2; });
  g.strokeStyle = BLINE; g.lineWidth = 3;
  g.fillStyle = BC; ell(g, 69, 116, 11.5, 11); g.fill(); g.stroke();
  g.strokeStyle = 'rgba(60,25,8,0.55)'; g.lineWidth = 1.5; g.beginPath(); g.moveTo(61, 112); g.lineTo(69, 112); g.moveTo(60, 117); g.lineTo(69, 117); g.moveTo(61, 122); g.lineTo(69, 122); g.stroke();
});

/* ---- menus and HUD (group "ui") ---- */
/* the title's letters (drawTitle), each one with its shadow, outline, gradient and shine, (0, 0) its centre; the C code
   lays them out, bobs and tilts them. Named by character code */
{
  let fs = 56;
  for (; fs > 20; fs -= 2) {
    const g = document.createElement('canvas').getContext('2d'); g.font = `${fs}px ${FONT_D}`;
    if ([...'CRAZY JUMPER !'].reduce((a, ch) => a + (ch === ' ' ? fs * 0.32 : g.measureText(ch).width + 1), 0) <= 560) break;
  }
  for (const ch of new Set('CRAZYJUMPER!')) sprite('ui', `title_${ch.charCodeAt(0)}`, [-40, -40, 44, 44], g => {
    g.font = `${fs}px ${FONT_D}`; g.textAlign = 'center'; g.textBaseline = 'middle'; g.lineJoin = 'round';
    g.fillStyle = 'rgba(40,10,20,0.4)'; g.fillText(ch, 3, 6);
    g.lineWidth = 9; g.strokeStyle = '#3b0d12'; g.strokeText(ch, 0, 0);
    const gr = g.createLinearGradient(0, -24, 0, 24); gr.addColorStop(0, '#ffe45a'); gr.addColorStop(0.5, '#ff7d1f'); gr.addColorStop(1, '#e0251c');
    g.fillStyle = gr; g.fillText(ch, 0, 0);
    g.lineWidth = 1.6; g.strokeStyle = 'rgba(255,255,255,0.65)'; g.strokeText(ch, -0.5, -1);
  });
}
/* the level selector's cards (drawLevelCard, 96 x 92, (0, 0) the top-left corner), with and without the focus frame;
   the tick of a cleared level is drawn over them (card_done, (0, 0) the card's corner) */
LEVEL_ORDER.forEach((id, i) => {
  sprite('ui', `card_${id}`, [-4, -4, 102, 102], g => drawLevelCard(g, 0, 0, 96, 92, i + 1, LEVELS[id].theme, false, {}));
  sprite('ui', `card_${id}_focus`, [-4, -4, 102, 102], g => drawLevelCard(g, 0, 0, 96, 92, i + 1, LEVELS[id].theme, false, { focus: true }));
});
sprite('ui', 'card_done', [70, 0, 96, 26], g => { const x = 0, y = 0, w = 96;
  g.fillStyle = '#ffd23f'; ell(g, x + w - 12, y + 12, 10, 10); g.fill(); g.lineWidth = 2; g.strokeStyle = '#1a2b52'; g.stroke();
  g.strokeStyle = '#1a2b52'; g.lineWidth = 2.6; g.lineCap = 'round'; g.beginPath(); g.moveTo(x + w - 17, y + 12); g.lineTo(x + w - 13, y + 16); g.lineTo(x + w - 7, y + 8); g.stroke(); });
/* the HUD's round buttons (26 x 26, (0, 0) the top-left corner) and the skull of the death count ((0, 0) its centre) */
sprite('ui', 'icon_pause', [-1, -1, 27, 27], g => drawPauseIcon(g, 0, 0, false));
sprite('ui', 'icon_gear', [-1, -1, 27, 27], g => drawGearIcon(g, 0, 0, false));
sprite('ui', 'icon_sound', [-1, -1, 27, 27], g => drawSoundIcon(g, 0, 0, false, false));
sprite('ui', 'icon_muted', [-1, -1, 27, 27], g => drawSoundIcon(g, 0, 0, true, false));
sprite('ui', 'skull', [-8, -8, 8, 8], g => drawSkull(g, 0, 0, 1));
/* the title's locked buttons (Speedrun, Customize: 160 x 48): the grey veil and the padlock note; (0, 0) the button's corner */
sprite('ui', 'locked', [-2, -2, 420, 50], g => drawLockedRun(g, { x: 0, y: 0, w: 160, h: 48 }, false));
sprite('ui', 'locked_focus', [-2, -2, 480, 50], g => drawLockedRun(g, { x: 0, y: 0, w: 160, h: 48 }, true));

/* ---- the special death scenes (group death) ----
   Bones, the skeleton (its jaw dropping), the burnt hat, the ash heap, a bead of sweat, the bat feeding (wings
   fluttering, belly swelling with plump) and flying off gorged. The rest (flames, tints, the melt, the soul) is drawn
   by the C code itself. */
sprite('death', 'bone', [-6, -3, 6, 3], g => drawBonePart(g, 'bone', 7));
for (const k of ['pelvis', 'ribs', 'skull']) sprite('death', k, [-12, -12, 12, 12], g => drawBonePart(g, k, 1));
const SPR_JAW = 5; /* skeleton in the shock pose, facing right, (0, 0) the middle of his feet; jaw j / (SPR_JAW - 1) */
for (let j = 0; j < SPR_JAW; j++) sprite('death', `skel${j}`, [-18, -40, 18, 6], g => drawSkeleton(g, 0, 0, { facing: 1, pose: 'shock', jaw: j / (SPR_JAW - 1) }));
sprite('death', 'hat_burnt', [-16, -16, 16, 8], g => drawHat(g, 0.72, 'none'));
sprite('death', 'ash_heap', [-18, -12, 18, 6], g => drawAshHeap(g, 0, 0, 1, 0, 0));
sprite('death', 'sweat', [-4, -5, 4, 3], g => drawSweat(g, 0, 0, 1));
const SPR_FEED_P = 6, SPR_FEED_F = 8; /* feeding: plump p / (SPR_FEED_P - 1), wings sin(t * 9) */
for (let p = 0; p < SPR_FEED_P; p++) for (let i = 0; i < SPR_FEED_F; i++)
  sprite('death', `bat_feed${p}_${i}`, [-26, -26, 26, 26], g => drawBat(g, 0, 0, i / SPR_FEED_F * TAU / 9, 1, 'feed', p / (SPR_FEED_P - 1)));
/* level 10: the mouth alone (over the cheeks), the tips of the tines over a skewered explorer (the fork's frame,
   (0, 0) the fist); the nuke: the x-ray skeleton */
for (let i = 0; i <= SPR_ROARS; i++) sprite('death', `boss_mouth${i}`, [-62, -72, 62, 44], g => sprBossHead(g, i / SPR_ROARS, true));
sprite('death', 'fork_tips', [-72, -22, -54, 24], g => { g.translate(-70, -116); drawForkTips(g); });
sprite('death', 'skel_xray', [-18, -40, 18, 6], g => drawSkeleton(g, 0, 0, { facing: 1, pose: 'shock', xray: true }));
for (let i = 0; i < SPR_BAT_FRAMES; i++) sprite('death', `bat_fat${i}`, [-26, -26, 26, 26], g => drawBat(g, 0, 0, i / SPR_BAT_FRAMES * TAU / 19, 1, 'fly', 1));

window.__sprites = {
  list: groups => Object.keys(SPR).filter(k => !groups.length || groups.some(g => k === g || k.startsWith(g + '/')))
    .flatMap(k => SPR[k].map(j => [k, j.name])),
  render: (group, name) => sprRender(SPR[group].find(j => j.name === name)),
};

/* ---- world 2, the desert (group desert) ----
   The far scenery (pyramids, obelisks, palms: (0, 0) the middle of their base), the cacti of each level (cactus_<h>_<arms>,
   (0, 0) the foot of the trunk), the walking skeletons (skel<f>_<j>: phase f / SPR_SKEL_F of a stride, jaw j / 4,
   facing right, (0, 0) the middle of the feet), the drum of death (without its shadow; (0, 0) the axle), the scarab
   ((0, 0) where it sits, not bobbing) and the sandstone plates of each level (<id>_plate<i>, (0, 0) their corner). */
const SPR_SKEL_F = 12, SPR_CROC_F = 16, SPR_EAGLE_F = 12;
{
  const seen = new Set();
  for (const [x, h] of DESERT_FAR.pyr) if (!seen.has('p' + h)) { seen.add('p' + h); sprite('desert', `pyramid_${h}`, [-h * 1.3, -h - 4, h * 1.3, 4], g => drawPyramid(g, 0, 0, h)); }
  for (const [x, h] of DESERT_FAR.obl) if (!seen.has('o' + h)) { seen.add('o' + h); sprite('desert', `obelisk_${h}`, [-30, -h - 30, 30, 4], g => drawObelisk(g, 0, 0, h)); }
  sprite('desert', 'palm', [-60, -90, 60, 6], g => drawPalm(g, 0, 0, 0.9));
  for (const id of ['D1', 'D2']) for (const e of LEVELS[id].ents) if (e[0] === 'cactus') {
    const h = e[3] || 30, arms = e[4] === undefined ? 1 : e[4], k = `c${h}_${arms}`;
    if (!seen.has(k)) { seen.add(k); sprite('desert', `cactus_${h}_${arms}`, [-24, -h - 12, 24, 6], g => drawCactus(g, { x: 0, y: 0, h, arms }, 0)); }
  }
  for (let f = 0; f < SPR_SKEL_F; f++) for (let j = 0; j < 3; j++)
    sprite('desert', `skel${f}_${j}`, [-20, -42, 20, 6], g => drawSkeleton(g, 0, 0, { facing: 1, phase: f / SPR_SKEL_F * TAU, jaw: j * 0.3, nemes: true, eyes: 0.75 }));
  sprite('desert', 'roller', [-22, -22, 22, 22], g => drawRoller(g, 0, 0, 0, 0));
  /* 2-2: the crocodile (croc<f>_<j>: time f / SPR_CROC_F of 2 pi, jaw j / 2, head to the right, (0, 0) its middle on the
     water line, not bobbing) and the eagle (eagle<f>: wing beat f / SPR_EAGLE_F, facing right, (0, 0) its middle) */
  for (let f = 0; f < SPR_CROC_F; f++) for (let j = 0; j < 3; j++)
    sprite('desert', `croc${f}_${j}`, [-80, -40, 80, 20], g => drawCroc(g, 0, -Math.sin(f / SPR_CROC_F * TAU * 2.2) * 0.8, 1, f / SPR_CROC_F * TAU, { ph: 0, jaw: j / 2 }));
  for (let f = 0; f < SPR_EAGLE_F; f++) sprite('desert', `eagle${f}`, [-50, -40, 50, 40], g => drawEagle(g, 0, 0, 1, f / SPR_EAGLE_F * TAU / 10, { ph: 0 }));
  sprite('desert', 'scarab', [-16, -34, 16, 4], g => drawScarab(g, 0, 0, 0));
  for (const id of ['D1', 'D2']) {
    const w = makeWorld(id);
    findPlates(w).forEach((P, i) => sprite('desert', `${id}_plate${i}`, [-8, -14, P.w + 8, P.h + 8], g => { g.translate(-P.x, -P.y); if (riverRock(w, P)) drawRiverPillar(g, P, 0); else drawPlate(g, P); }));
    w.decos.forEach((d, i) => { if (d.kind !== 'scarab') sprite('desert', `${id}_deco${i}`, [-90, -200, 90, 30], g => { g.translate(-d.x, -d.y); drawRiverDecos(g, { decos: [d] }, d.x, 0); }); });
  }
}
