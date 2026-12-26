pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
local c=cocreate(function() printh("z in") stop("bye") printh("z on") end)
printh("z r "..tostr(coresume(c)).." "..costatus(c)) printh("z still")
