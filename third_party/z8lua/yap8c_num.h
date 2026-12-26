/* yap8c: prints a 16.16 number the way sprintf("%1.4f") plus trimming would,
** without floating point. Returns the length. */
#ifndef yap8c_num_h
#define yap8c_num_h
#include <stdint.h>
static inline int yap8c_num2str (char *s, int32_t bits) {
  char *const start = s;
  char tmp[8];
  uint32_t u = bits < 0 ? 0u - (uint32_t)bits : (uint32_t)bits;
  uint32_t whole = u >> 16, part = (u & 0xffff) * 10000u;
  uint32_t frac = part >> 16, rest = part & 0xffff;
  int n = 0;
  if (rest > 0x8000 || (rest == 0x8000 && (frac & 1))) frac++;  /* half to even */
  if (frac == 10000) { frac = 0; whole++; }
  if ((u & 0xffff) < 7) frac = 0;  /* PICO-8 leaves out less than 0.0001, though not 0.50006 */
  else if ((u & 0xffff) >= 65530 && frac) { frac = 0; whole++; }  /* ... on either side: 0.99991 is 1 */
  if (bits < 0) *s++ = '-';
  do tmp[n++] = (char)('0' + whole % 10); while (whole /= 10);
  while (n) *s++ = tmp[--n];
  if (frac) {
    uint32_t div = 1000;
    *s++ = '.';
    for (; frac; div /= 10) { *s++ = (char)('0' + frac / div); frac %= div; }
  }
  *s = '\0';
  return (int)(s - start);
}
#endif
