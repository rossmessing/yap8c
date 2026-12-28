#!/usr/bin/env python3
# Writes carts that use sfx(), music() and the rest the way games do: live_carts.py OUT.
# Each frame they print what stat() says about the sound, to compare with PICO-8.
import os, sys
from sound_carts import note, sfx, raw, HEX
# sounds: 0-3 music parts, 4 a slow part, 5 loops, 6 short, 7 one note, 8 long, 9 loop never ending, 10 silence after 4, 11 length 12
S = [sfx([note(24 + i % 12, 0, 5) for i in range(32)], 3), sfx([note(12 + i % 5, 3, 3) for i in range(32)], 3), sfx([note(36, 5, 4), note(40, 5, 4)] * 16, 6),
     sfx([note(30, 1, 5)] * 32, 4), sfx([note(20 + i, 4, 4) for i in range(32)], 10), sfx([note(24 + i, 0, 5) for i in range(32)], 4, 2, 6), sfx([note(45, 3, 5), note(48, 3, 5), note(52, 3, 5)], 3),
     sfx([note(50, 0, 7)], 6), sfx([note(33 + i % 7, 2, 4) for i in range(32)], 12), sfx([note(15, 5, 6)] * 32, 5, 0, 1), sfx([note(40, 1, 5)] * 4, 5), sfx([note(28 + i, 0, 5) for i in range(32)], 3, 12, 0)]
def pat(a, b=None, c=None, d=None, flag=0): return f"{flag:02x} " + "".join("%02x" % (64 + i if v is None else v) for i, v in enumerate((a, b, c, d)))
M = [pat(0, 1), pat(0, 2, flag=1), pat(1, 3, 4), pat(0, 5, flag=2), pat(5, 9), pat(6, 0, 11, flag=4), pat(11, 8), pat(10, flag=4), pat(4, 0), pat(4), pat(0, 1, 2, 3), pat(9)]
CARTS = {
 # what music does by itself: flow, ends, loops
 "flow": {0: "music(0)", 420: "music(5)", 560: "music(6)", 700: "music(7)", 800: "music(4)", 960: "music(-1)", 1000: "music(8)", 1300: "music(11)", 1420: "music(-1)", 1430: "music(0,0,3)"},
 "fade": {0: "music(10,1000)", 150: "music(-1,1000)", 260: "music(10)", 300: "music(-1,500)", 315: "music(1)", 380: "music(-1,300)", 420: "music(0,2000)", 450: "music(-1,1000)", 540: "music(4)", 560: "sfx(6,0)", 580: "music(-1,2000)", 640: "sfx(8,3)", 720: "music(3,100)", 760: "music(3)"},
 # which channel sfx() picks
 "pick": {0: "r=sfx(8)", 10: "r=sfx(4)", 20: "r=sfx(5)", 30: "r=sfx(9)", 40: "r=sfx(6)", 60: "r=sfx(7)", 80: "r=sfx(8)", 90: "r=sfx(9,-1)", 100: "r=sfx(4,2)", 110: "r=sfx(-1,1)", 120: "r=sfx(3)", 130: "r=sfx(-1)", 140: "r=sfx(3)", 145: "r=sfx(3)", 150: "r=sfx(3)", 155: "r=sfx(3,-2)", 160: "music(0)", 170: "r=sfx(6)", 180: "r=sfx(4)", 190: "r=sfx(8)", 200: "r=sfx(5)", 210: "r=sfx(9)", 220: "r=sfx(-1)",
          240: "music(10)", 250: "r=sfx(6)", 280: "r=sfx(4)", 285: "r=sfx(8)", 290: "r=sfx(9)", 295: "r=sfx(6)", 330: "music(10,0,3)", 340: "r=sfx(6)", 345: "r=sfx(4)", 350: "r=sfx(8)", 355: "r=sfx(7)", 360: "r=sfx(9)", 380: "music(10,0,15)", 385: "r=sfx(6)", 390: "r=sfx(7,2)", 400: "music(-1)", 420: "r=sfx(6)", 425: "r=sfx(6)"},
 "loop": {0: "r=sfx(5,0)", 100: "r=sfx(-2,0)", 200: "r=sfx(9,1)", 240: "r=sfx(-2)", 420: "r=sfx(8,0,4,6)", 520: "r=sfx(5,2,3,10)", 640: "r=sfx(0,3,30)", 660: "r=sfx(10,1)", 700: "r=sfx(11,2)", 760: "r=sfx(9,-1)", 780: "r=sfx(9,-2)", 800: "r=sfx(5,1)", 830: "r=sfx(-2,1)", 960: "r=sfx(64)", 965: "r=sfx(0,4)", 970: "r=sfx(0,0,40)", 990: "r=sfx(0,0,0,0)", 1010: "r=sfx(0,1,0,-1)", 1030: "r=sfx(0,2,0,40)", 1130: "r=sfx(6,0) sfx(8,0)"},
 "hw": {0: "r=sfx(9,0)", 40: "poke(0x5f40,1)", 80: "poke(0x5f40,16)", 120: "poke(0x5f40,0) poke(0x5f41,1)", 180: "poke(0x5f41,16)", 240: "poke(0x5f41,0) poke(0x5f42,1)", 300: "poke(0x5f42,16)", 360: "poke(0x5f42,0) poke(0x5f43,1)", 420: "poke(0x5f43,16)", 480: "poke(0x5f43,17)", 520: "poke(0x5f43,0) poke(0x5f42,17)", 560: "poke(0x5f42,0) poke(0x5f41,17)", 620: "poke(0x5f41,0) sfx(-1)", 640: "music(10)", 700: "poke(0x5f2f,1)", 730: "sfx(6)", 780: "poke(0x5f2f,0)", 840: "poke(0x5f2f,2)", 880: "poke(0x5f2f,0) music(-1)",
        900: "sfx(5,0)", 910: "poke(0x5f40,1)", 990: "poke(0x5f40,16)", 1100: "poke(0x5f40,0)"},
 "pcm": {i: "for i=0,91 do poke(0x8000+i,128+100*sin((%d*92+i)/50)) end r=serial(0x808,0x8000,92)" % i for i in range(60)} |
        {100: "for i=0,3000 do poke(0x8000+i,(i\\20%2)*200) end r=serial(0x808,0x8000,3000)", 110: "r=serial(0x808,0x8000,1000)", 200: "poke(0x5f36,0x20) r=serial(0x808,0x8000,500)", 260: "poke(0x5f36,0) music(10)", 270: "r=serial(0x808,0x8000,800)", 280: "r=serial(0x808,0x8000,800)", 400: "r=serial(0x808,0x8000,1)", 420: "music(-1)", 440: "poke(0x8000,255) r=serial(0x808,0x8000,1)"},
}
CARTS["twin"] = {0: "r=sfx(6) sfx(6)", 20: "r=sfx(6) sfx(6,2)", 40: "sfx(3) sfx(-1) r=sfx(6)", 60: "music(0)", 90: "poke(0x3200+65,6) poke(0x3200+68+65,1)", 130: "poke(0x3200+65,2)", 170: "music(-1) sfx(5)", 200: "poke(0x3200+68*5+65,9)", 230: "poke(0x3200+68*5+65,2)", 260: "poke(0x3200+68*5+67,30)", 290: "poke(0x3200+68*5+66,0) poke(0x3200+68*5+67,0)", 320: "music(0) music(4)", 340: "sfx(-1) music(-1) music(1)", 360: "memset(0x3200,0,68*64)"}
CARTS["cross"] = {0: "music(0)", 20: "sfx(8,0,0,12)", 98: "sfx(8,1)", 150: "sfx(-1,1)", 200: "music(10,0,15)", 220: "sfx(8,3)", 300: "sfx(-1)", 330: "music(10)", 340: "sfx(8,2,0,2) sfx(8,3)", 360: "sfx(-1)", 380: "music(4)", 390: "sfx(8,1,0,30)"}
CARTS["busy"] = {0: "r=sfx(9)", 20: "r=sfx(-2)", 230: "r=sfx(4)", 235: "r=sfx(8)", 240: "r=sfx(3)", 245: "r=sfx(5)", 250: "r=sfx(6)", 270: "r=sfx(11)", 290: "r=sfx(-1)", 300: "music(0)", 310: "r=sfx(8,0)", 330: "r=sfx(-1,0)", 340: "r=sfx(8,1)", 350: "r=sfx(-1)", 360: "poke(0x3100,3)", 420: "poke(0x3200+68*3+65,1)", 440: "music(0,0,1)", 450: "music(2)", 455: "music(2)",
 460: "r=sfx(6)", 461: "r=sfx(6)", 462: "r=sfx(7)", 463: "r=sfx(6,3)", 480: "music(-1)", 482: "r=sfx(4) music(1)", 520: "music(64)", 530: "music(1.5)", 540: "music(3,0,15)", 550: "r=sfx(8)", 560: "music(-1)", 570: "r=sfx(8)", 575: "r=sfx(4)", 580: "r=sfx(3)", 585: "r=sfx(0)", 590: "r=sfx(6)", 600: "r=sfx(1)", 620: "r=sfx(4.7,1.2)", 640: "r=sfx(-1,-1)", 650: "r=sfx(8,-1,31)", 700: "r=sfx(8,-1,-5)", 760: "r=sfx()", 770: "music()", 800: "r=sfx(-3)"}
# a sound that the music plays too: sfx() takes that channel away from it until the next music()
CARTS["taken"] = {10: "music(0)", 30: "r=sfx(0)", 40: "r=sfx(8)", 50: "r=sfx(4)", 55: "r=sfx(5)", 60: "r=sfx(3)", 250: "sfx(-1) music(0,0,3)", 280: "r=sfx(0)", 290: "r=sfx(8)", 300: "r=sfx(4)", 305: "r=sfx(5)", 310: "r=sfx(3)",
 500: "sfx(-1) music(0)", 520: "sfx(0,3)", 525: "sfx(1,3)", 600: "music(4)", 620: "r=sfx(5)", 710: "r=sfx(9)", 760: "sfx(-1) music(0)", 780: "sfx(0,-2)", 860: "sfx(2,3)", 950: "music(0)", 970: "sfx(8,0)", 975: "r=sfx(0)", 1100: "music(-1)", 1110: "r=sfx(8)"}
# all channels busy with sounds that are equally fast
CARTS["ties"] = {5: "r=sfx(0)", 6: "r=sfx(1)", 7: "r=sfx(11)", 8: "r=sfx(6)", 9: "r=sfx(8)", 10: "r=sfx(10)", 60: "sfx(-1)", 65: "r=sfx(8)", 66: "r=sfx(9)", 67: "r=sfx(10)", 68: "r=sfx(0)", 69: "r=sfx(1)", 70: "r=sfx(11)", 71: "r=sfx(4)", 72: "r=sfx(5)",
 120: "sfx(-1) music(10,0,5)", 125: "r=sfx(11)", 126: "r=sfx(6)", 127: "r=sfx(10)", 128: "r=sfx(9)", 129: "r=sfx(8)"}
def write(folder):
    for name, does in CARTS.items():
        code = "do_={}\n" + "\n".join(f"do_[{f}]=function() {a} end" for f, a in does.items())
        code += "\nf=0\nfunction _update60()\nr=\"\"\nlocal s=\"\"\nfor i=46,57 do s..=tostr(stat(i))..\" \" end\nfor i=16,26 do s..=tostr(stat(i))..\" \" end s..=stat(108)..\" \"..stat(109)\nif do_[f] then do_[f]() end\nprinth(\"f\"..f..\" \"..s..\" r\"..tostr(r)) f+=1\nif f==" + str(max(does) + 120) + " then printh(\"done\") _update60=function() end end\nend"
        open(os.path.join(folder, name + ".p8"), "w").write("pico-8 cartridge // http://www.pico-8.com\nversion 42\n__lua__\n" + code + "\n__sfx__\n" + "\n".join(S) + "\n__music__\n" + "\n".join(M) + "\n")
if __name__ == "__main__": write(sys.argv[1])
