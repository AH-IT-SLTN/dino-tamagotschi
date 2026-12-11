// Little floating effects: hearts, stars, Zzz, notes, tears, steam, crumbs.
#ifndef FX_H
#define FX_H

enum { FX_HEART, FX_STAR, FX_ZZZ, FX_NOTE, FX_TEAR, FX_STEAM, FX_CRUMB, FX_SPARK };

void fx_spawn(int type, float x, float y, float vx, float vy, float life, float size);
void fx_burst(int type, float x, float y, int n, float speed, float size);
void fx_update(float dt);
void fx_draw(void);
void fx_clear(void);

#endif
