/* yap8c: virtual cycles charged per VM instruction, at 8 MHz.
** Measured with tools/calibrate.py on PICO-8 0.2.7, using stat(1). */
#ifndef yap8c_cost_h
#define yap8c_cost_h
#include "lopcodes.h"
struct yap8c_costs {
  unsigned char c[64];
  constexpr yap8c_costs () : c() {
    for (int i = 0; i < 64; i++) c[i] = 2;
    c[OP_MOVE] = c[OP_LOADK] = 1;
    for (int i = OP_ADD; i <= OP_PEEK4; i++) c[i] = 1;
    c[OP_MUL] = c[OP_DIV] = c[OP_MOD] = c[OP_IDIV] = c[OP_POW] = c[OP_NOT] = 2;
  }
  constexpr unsigned char operator[] (int i) const { return c[i]; }
};
static constexpr yap8c_costs yap8c_opcost;
#endif
