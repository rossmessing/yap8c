pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
printh("z p "..stat(6)) if stat(6)=="" then local c=cocreate(function() printh("z in") run("two") printh("z on") end)
printh("z r "..tostr(coresume(c)).." "..costatus(c)) printh("z still") end printh("finished") extcmd("shutdown")
