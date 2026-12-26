/* yap8c: which byte an address means. 0x5f54 and 0x5f55 can point the sprite sheet's 8 KB (0x0000) and the screen's
   (0x6000) at another 8 KB page: 0x00, 0x60, or 0x80 and up. That holds for everything that reads or writes memory. */
#ifndef yap8c_memory_h
#define yap8c_memory_h

inline unsigned yap8c_page(unsigned page, unsigned normal)
{
  return (page == 0 || page == 0x60 || (page >= 0x80 && !(page & 0x1f)) ? page : normal) << 8;
}

inline unsigned yap8c_where(unsigned char const *ram, unsigned at)
{
  at &= 0xffff;
  if (at < 0x2000) return yap8c_page(ram[0x5f54], 0) | at;
  if (at >= 0x6000 && at < 0x8000) return yap8c_page(ram[0x5f55], 0x60) | (at & 0x1fff);
  return at;
}

#endif
