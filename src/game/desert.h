/* World 2's desert: scenery, sand floor, plates and foes (desert.js). */
#ifndef CJ_DESERT_H
#define CJ_DESERT_H

#include "world.h"

/* behind the level: dunes, pyramids, obelisks and palms moving with the camera (cx) at their own pace */
void desert_scenery(double t, double cx);
/* the sand floor and the sandstone plates in view, the secret scarab (world coordinates) */
void desert_ground(const CjWorld *w, const char *id, double cx, double t);
/* cacti, skeletons and drums of death in view; a: the step's interpolation */
void desert_foes(const CjWorld *w, double a, double t);
/* what flies (2-2's eagles): over the explorer */
void desert_sky(const CjWorld *w, double a, double t);

#endif
