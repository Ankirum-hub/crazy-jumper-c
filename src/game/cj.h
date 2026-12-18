/* Shared constants of the game logic. */
#ifndef CJ_CONST_H
#define CJ_CONST_H

#define CJ_W 640               /* logical screen size */
#define CJ_H 480
#define CJ_DT (1.0 / 120.0)    /* fixed physics step, as PHYS.dt in core.js */
#define CJ_MAX_FRAME 0.05      /* longest frame time fed to the game, as in game.js */

#define CJ_RGBA(r, g, b, a) (((uint32_t)(r) << 24) | ((uint32_t)(g) << 16) | ((uint32_t)(b) << 8) | (uint32_t)(a))

#endif
