pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- a new name, one used before, and one opened and left alone
cartdata("cdn_keep") dset(0,5) cartdata("cdn_empty") printh("fresh "..dget(0)) cartdata("cdn-zero") dset(0,1) flip() dset(0,0) flip()
printh("again "..tostr(cartdata("cdn_keep")).." "..dget(0)) printh("zeros "..tostr(cartdata("cdn-zero")).." empty "..tostr(cartdata("cdn_empty")))
printh("long "..tostr(cartdata("x23456789012345678901234567890123456789012345678901234567890123xyz")))
printh("finished") flip() extcmd("shutdown")
cartdata("no.dots") printh("never printed")
