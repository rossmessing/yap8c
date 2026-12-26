pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
printh("z a "..tostr(cartdata("yap8c_probe_b"))) dset(0,5)
printh("z b "..tostr(cartdata("yap8c_probe_c"))) printh("z d "..dget(0)) dset(0,6)
printh("z a "..tostr(cartdata("yap8c_probe_b"))) printh("z d "..dget(0))
printh("finished") extcmd("shutdown")
