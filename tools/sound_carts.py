#!/usr/bin/env python3
# Writes the carts used to compare sound with PICO-8 to a folder:
# sound_carts.py OUT. Each exports its 64 sounds as NAME_0.wav .. NAME_63.wav.
import os, random, sys
HEX = "0123456789abcdef"
def note(key, ins=0, vol=5, fx=0, custom=0): return (key, ins | custom << 3, vol, fx)
def sfx(notes, speed=8, start=0, end=0, noiz=0, buzz=0, detune=0, reverb=0, dampen=0, mode=0):
    b = mode | noiz << 1 | buzz << 2
    b += detune * 8 + reverb * 24 + dampen * 72
    notes = (list(notes) + [(0, 0, 0, 0)] * 32)[:32]
    return f"{b:02x}{speed:02x}{start:02x}{end:02x}" + "".join(f"{k:02x}{HEX[i]}{v:x}{f:x}" for k, i, v, f in notes)
def raw(data, start=0, end=0, speed=0x80 >> 7): # a drawn waveform: 64 signed samples in place of the notes
    b = [d & 255 for d in data]; out = ""
    for i in range(0, 64, 2): # the same bits, spelled as notes
        w = b[i] | b[i + 1] << 8
        out += f"{w & 63:02x}{(w >> 6 & 7) | (w >> 15) << 3:x}{w >> 9 & 7:x}{w >> 12 & 7:x}"
    return f"00{speed:02x}{start:02x}{end:02x}" + out
SETS = {}
# 0: one long steady note per instrument and pitch
SETS["wave"] = [sfx([note(k, i)] * 4, 16) for i in range(8) for k in (0, 12, 24, 33, 40, 48, 57, 63)]
SETS["buzz"] = [sfx([note(k, i)] * 4, 16, buzz=1) for i in range(8) for k in (0, 12, 24, 33, 40, 48, 57, 63)]
SETS["det1"] = [sfx([note(k, i)] * 4, 16, detune=1) for i in range(8) for k in (0, 12, 24, 33, 40, 48, 57, 63)]
SETS["det2"] = [sfx([note(k, i)] * 4, 16, detune=2) for i in range(8) for k in (0, 12, 24, 33, 40, 48, 57, 63)]
f = []
for c in range(27): f.append(sfx([note(24 + c % 3 * 12, 3), note(36, 1, 0), note(20, 0), note(50, 4)], 6, reverb=c % 3, dampen=c // 3 % 3, detune=c // 9))
for c in range(24): f.append(sfx([note(10 + c, 6)] * 4, 12, noiz=c & 1, buzz=c >> 1 & 1, dampen=c // 4 % 3, reverb=c // 12))
SETS["filt"] = f
e = []
for fx in range(8):
    for sp in (1, 3, 8, 9, 16, 32): e.append(sfx([note(24, 0, 5), note(36, 0, 3, fx), note(30, 0, 7, fx), note(30, 0, 7, fx), note(40, 3, 2), note(28, 3, 6, fx), note(28, 0, 0), note(33, 3, 5, fx)], sp))
for v in range(8): e.append(sfx([note(33, 3, v)] * 4, 8))
e += [sfx([note(33, 3, 5), note(33, 3, 5), note(34, 3, 5), note(34, 0, 5), note(34, 0, 0), note(34, 0, 5)], 8), sfx([note(24, 0, 5), note(36, 0, 5)] * 4, 4, 2, 4), sfx([note(24, 0, 5)] * 32, 4, 5, 0),
      sfx([note(24, 0, 0), note(36, 0, 5)], 8), sfx([note(24, 0, 5, 1)], 8), sfx([note(24, 0, 5, 1)] * 2, 8), sfx([note(24, 5, 7)] * 32, 1), sfx([note(24, 5, 7)] * 32, 0)]
SETS["fx"] = e
# instruments made of other sounds, and drawn waveforms
c = [sfx([note(24, 0, 7), note(24, 0, 2)] * 2, 2, 0, 2), sfx([note(24, 3, 7 - i // 4) for i in range(28)], 1), sfx([note(24, 1, 5), note(36, 4, 5)], 4, buzz=1, dampen=1),
     sfx([note(24, 6, 7, 5)], 8), sfx([note(12, 5, 7, 2)] * 32, 6), raw([int(100 if i < 20 else -100) for i in range(64)], 0x80), raw([(i * 7) % 200 - 100 for i in range(64)], 0x80), raw([i * 4 - 128 for i in range(64)], 0x80, 0, 0)]
for ins in range(8):
    c += [sfx([note(24, ins, 5, 0, 1)] * 4, 8), sfx([note(k, ins, 5, 0, 1) for k in (24, 24, 36, 12, 12, 40)], 8), sfx([note(24, ins, 7, 0, 1), note(24, ins, 0, 0, 1), note(24, ins, 7, 0, 1), note(24, ins, 5, 3, 1), note(30, ins, 5, 5, 1), note(30, ins, 5, 4, 1)], 6),
          sfx([note(24, ins, 5, 0, 1), note(36, ins, 5, 1, 1), note(30, ins, 5, 2, 1), note(30, ins, 5, 6, 1), note(33, ins, 5, 7, 1), note(40, ins, 5)], 8), sfx([note(24, ins, 5, 0, 1)] * 4, 8, detune=1), sfx([note(24, ins, 5, 0, 1)] * 4, 8, reverb=1, dampen=1, buzz=1)]
SETS["cust"] = c
r = random.Random(5); m = c[:8]
for n in range(56): m.append(sfx([note(r.randint(0, 63), r.randint(0, 7), r.choice((0, 3, 5, 5, 7)), r.choice((0, 0, 0, 1, 2, 3, 4, 5, 6, 7)), 0 if n < 36 else r.randint(0, 1)) for _ in range(32)], r.randint(1, 5), buzz=r.randint(0, 1), noiz=r.randint(0, 1), detune=r.randint(0, 2), reverb=r.randint(0, 2), dampen=r.randint(0, 2)))
SETS["rand"] = m
SETS["keys"] = [sfx([note(k, 0, 7)] * 4, 16) for k in range(64)]
# effects alone, on the triangle and square waves, slow and fast
SETS["eff"] = [sfx([note(24, 3 * (sp // 64), 7), note(k, 3 * (sp // 64), v, fx), note(k, 3 * (sp // 64), v, fx), note(20, 3 * (sp // 64), 7, fx)] , sp) for fx in range(1, 8) for sp in (5, 8, 9, 30, 64) for k, v in ((40, 7),)] + \
              [sfx([note(24, 0, 3), note(31, 0, 3), note(36, 0, 3), note(43, 0, 3, 6), note(24, 0, 7, 6), note(31, 0, 7, 7), note(36, 0, 7, 7), note(43, 0, 0, 7)], sp) for sp in (1, 4, 8, 9, 16, 40)]
# noise at every pitch, buzzy (the simple kind), and the four kinds side by side
SETS["nois"] = [sfx([note(k, 6, 7)] * 8, 16, buzz=1) for k in range(64)]
SETS["nois2"] = [sfx([note(k, 6, 7)] * 32, 16, noiz=n) for n in (0, 1) for k in (0, 6, 12, 18, 24, 30, 36, 40, 44, 48, 51, 54, 57, 60, 62, 63)] + [sfx([note(k, 6, 7)] * 32, 16, noiz=1, buzz=1) for k in (0, 12, 24, 36, 48, 63)] + \
                [sfx([note(33, 6, v)] * 8, 16, buzz=1) for v in range(1, 8)]
# from a triangle to each instrument, plain and buzzy, and back; and what silence does to the wave
f = [sfx([note(24, 0, 7), note(24, i, 7), note(24, 0, 7)], 4, buzz=b) for b in (0, 1) for i in range(8)]
f += [sfx([note(24, 0, 7), note(k, i, 0), note(24, 0, 7), note(k, i, 0), note(k, i, 0), note(24, 0, 7)], sp) for sp in (1, 2, 5) for i in (0, 3) for k in (0, 24, 41)]
f += [sfx([note(24, 0, 7), note(40, 0, 7, fx), note(24, 0, 7)], 4, detune=d) for fx in range(8) for d in (0, 1)]
f += [sfx([note(24, 0, 7), note(24, i, 7)], 4, detune=d) for d in (1, 2) for i in (1, 3, 5, 7)]
SETS["phase"] = f
SETS["slide"] = [sfx([note(a, 0, 7), note(b, 0, 7, 1), note(b, 0, 7, 2)], sp) for sp in (3, 7, 16, 29, 100) for a, b in ((24, 25), (24, 36), (36, 24), (0, 63), (63, 0), (30, 47), (10, 11), (59, 61))]
def tune(r, waves, effects, custom=0, vols=(0, 3, 5, 5, 7)):
    return sfx([note(r.randint(0, 63), r.choice(waves), r.choice(vols), r.choice(effects), custom and r.randint(0, 1)) for _ in range(32)], r.randint(1, 5), buzz=r.randint(0, 1), detune=r.randint(0, 2), reverb=r.randint(0, 2), dampen=r.randint(0, 2))
r = random.Random(6); W = (0, 1, 2, 3, 4, 5, 7)
SETS["tune"] = [tune(r, W, (0, 0, 2, 3, 4, 5)) for _ in range(20)] + [tune(r, W, (0, 6, 7)) for _ in range(12)] + [tune(r, W, (0, 1)) for _ in range(16)] + [tune(r, W, (0, 1), vols=(1, 5, 7)) for _ in range(16)]
# instruments made of sounds 0-7, which have no noise in them
c = [sfx([note(24, 0, 7), note(24, 0, 2)] * 2, 2, 0, 2), sfx([note(24, 3, 7 - i // 4) for i in range(28)], 1), sfx([note(24, 1, 5), note(36, 4, 5)], 4, buzz=1, dampen=1),
     sfx([note(24, 2, 7, 5), note(30, 2, 7, 1), note(20, 0, 4)], 4), sfx([note(12, 5, 7, 2)] * 32, 6), sfx([note(24, 0, 7), note(31, 0, 7), note(36, 0, 5), note(40, 0, 5)], 1, 0, 4, detune=1), sfx([note(24, 5, 7, 6), note(28, 5, 6, 6), note(31, 5, 5, 6), note(36, 5, 4, 6)] * 8, 6, 0, 8, reverb=1), sfx([note(24, 7, 7)] * 6, 3)]
for ins in range(8):
    c += [sfx([note(24, ins, 7, 0, 1)] * 4, 8), sfx([note(k, ins, 7, 0, 1) for k in (24, 24, 36, 12, 12, 40, 63, 0)], 8), sfx([note(24, ins, 7, 0, 1), note(24, ins, 0, 0, 1), note(24, ins, 7, 0, 1), note(24, ins, 7, 3, 1), note(30, ins, 7, 5, 1), note(30, ins, 7, 4, 1), note(30, ins, 7, 3, 1)], 6),
          sfx([note(24, ins, 7, 0, 1), note(36, ins, 7, 2, 1), note(30, ins, 7, 6, 1), note(33, ins, 7, 7, 1), note(40, ins, 7), note(40, ins, 7, 0, 1), note(40, ins ^ 1, 7, 0, 1)], 8), sfx([note(24, ins, 7, 0, 1)] * 4 + [note(24, ins, 0, 0, 1), note(24, ins, 7, 0, 1)], 3, detune=1), sfx([note(24, ins, 5, 0, 1), note(36, ins, 7, 1, 1)] * 4, 8), sfx([note(24, ins, 5, 0, 1)] * 32, 3, buzz=1, dampen=2)]
SETS["inst"] = c
SETS["bd"] = [sfx([note(k, i, 7)] * 4, 8, buzz=1, detune=d) for d in (1, 2) for i in W for k in (12, 24, 40, 57)]
step = sfx([note(24, 3, 7 - i // 4) for i in range(28)], 1)
SETS["trig"] = [step] + [sfx([note(24, 0, 7, a, 1), note(24, 0, 7, b, 1), note(26, 0, 7, b, 1)], 6) for a in range(8) for b in range(8) if a or b]
c = [step, sfx([note(24, 3, 7 - i // 4) for i in range(28)], 1, 10, 0), sfx([note(24, 3, 7 - i // 4) for i in range(28)], 1, 4, 12), sfx([note(24, 2, 7), note(30, 2, 7, 1), note(20, 0, 4, 2)], 4), sfx([note(36, 0, 7, 2)] * 32, 4)] + [sfx([], 1)] * 3
for n in ([note(24, 0, 7, 0, 1), note(24, 0, 0), note(24, 0, 7, 0, 1)], [note(24, 0, 7, 0, 1), note(0, 0, 0), note(24, 0, 7, 0, 1)], [note(24, 0, 7, 0, 1), note(24, 0, 0, 0, 1), note(24, 0, 7, 0, 1)],
          [note(24, 1, 7, 0, 1)] * 6, [note(24, 2, 7, 0, 1)] * 6, [note(24, 3, 7, 0, 1)] * 4, [note(30, 3, 7, 0, 1)] * 4, [note(24, 4, 7, 0, 1)] * 6, [note(31, 4, 7, 2, 1)] * 6, [note(18, 4, 7, 2, 1)] * 6,
          [note(50, 1, 7, 1), note(60, 1, 7, 1)], [note(24, 1, 0), note(36, 1, 7, 1)], [note(12, 0, 7, 1)], [note(12, 0, 2, 1)], [note(12, 0, 5, 1)]): c.append(sfx(n, 7))
SETS["odd"] = c
c = [sfx([note(24, 0, 7), note(36, 0, 7, 1), note(30, 0, 7, 1)], sp) for sp in (1, 2, 3, 5)] + [sfx([note(24, 0, 7), note(36, 0, 3, fx), note(30, 0, 7, fx), note(33, 0, 7, fx)], 6) for fx in (1, 3, 6, 7)]
for i in range(8):
    for n in (note(24, i, 7, 0, 1), note(34, i, 7, 0, 1), note(48, i, 7, 2, 1), note(0, i, 7, 0, 1), note(63, i, 7, 0, 1)): c.append(sfx([n] * 4, 8))
SETS["part"] = c
# Every sound atom (a wave with an effect) followed by every other, at keys and volumes drawn by lot, each pair after a silence.
# Then all 107 combinations of filters, with ten such pairs each. The first sound of a cart shows how long PICO-8 waits before it.
r = random.Random(9); A = [(w, f) for w in W for f in range(8)]; K = (0, 12, 19, 24, 31, 36, 43, 50, 57, 63); V = (1, 3, 5, 7)
def pairs(l, **filters):
    return sfx([n for a, b in l for n in (note(r.choice(K), a[0], r.choice(V), a[1]), note(r.choice(K), b[0], r.choice(V), b[1]), note(0, 0, 0))], r.choice((3, 5, 8, 11)), **filters)
def split(name, l, size=63):
    for i in range(0, len(l), size): SETS[name + str(i // size + 1)] = [sfx([note(24, 3, 7)], 8)] + l[i:i + size]
P = [(a, b) for a in A for b in A]; r.shuffle(P)
split("pairs", [pairs(P[i:i + 10]) for i in range(0, len(P), 10)])
split("filters", [pairs([(a, r.choice(A)) for a in r.sample(A, 10)], noiz=n, buzz=b, detune=d, reverb=e, dampen=m) for n in (0, 1) for b in (0, 1) for d in range(3) for e in range(3) for m in range(3) if n + b + d + e + m])
# Every effect inside an instrument with every effect outside it, for instruments that end, run long and loop
for n, (speed, loop) in enumerate(((2, (0, 0)), (7, (0, 0)), (3, (0, 4)), (1, (1, 3)))):
    c = [sfx([note(k, 0, v, i) for k, v in ((24, 7), (28, 7), (31, 5), (36, 7))], speed, *loop) for i in range(8)]
    SETS["inside" + str(n + 1)] = c + [sfx([m for f in range(h, h + 4) for m in (note(24, i, 7, 0, 1), note(31, i, 5, f, 1), note(28, i, 5, f, 1), note(28, i, 7, f, 1), note(28, i, 7, f, 1), note(0, 0, 0))], sp) for i in range(8) for sp in (5, 16) for h in (0, 4)]
# From an instrument with one filter to one with another, inside sounds with filters of their own, for each wave
F = [{}, dict(buzz=1), dict(detune=1), dict(detune=2), dict(reverb=1), dict(reverb=2), dict(dampen=1), dict(dampen=2)]
for w in W:
    l = [(i, j) for i in range(8) for j in range(8)]
    SETS["among" + str(w)] = [sfx([note(24, w, 7)] * 32, 8, **f) for f in F] + [sfx([m for i, j in l[g:g + 6] for m in (note(24, i, 7, 0, 1), note(31, i, 5, 0, 1), note(31, j, 5, 0, 1), note(19, j, 7, 0, 1), note(0, 0, 0))], 4, **f) for f in (F[0], F[6], F[4], F[2], F[1]) for g in range(0, 64, 6)]
# and instruments made by lot: two atoms, filters and a loop
for n in range(6):
    c = []
    for j in range(8):
        a, b = r.choice(A), r.choice(A)
        c.append(sfx([note(r.choice((12, 24, 36)), a[0], 7, a[1] if j else 0), note(r.choice((12, 24, 36)), b[0], 5, b[1]), note(24, b[0], 3), note(24, 0, 6)], r.choice((1, 2, 4, 7)), *r.choice(((0, 0), (0, 2), (1, 2), (0, 4))), buzz=r.choice((0, 0, 1)), detune=r.choice((0, 0, 1, 2)), reverb=r.choice((0, 0, 1, 2)), dampen=r.choice((0, 0, 1, 2))))
    for _ in range(56):
        l = []
        for _ in range(10):
            a = r.randrange(8); b = a if r.random() < .5 else r.randrange(8)
            l += [note(r.choice((12, 24, 31, 40)), a, 5, r.randrange(8), 1), note(r.choice((12, 24, 31, 40)), b, 5, r.randrange(8), 1), note(0, 0, 0)]
        c.append(sfx(l, r.choice((3, 8, 11, 16))))
    SETS["mixed" + str(n + 1)] = c
SETS["loops"] = [sfx([note(k, 0, 7, f) for k in (24, 31, 36, 43, 28, 33)], sp, *l) for f in range(1, 8) for sp, l in ((1, (1, 2)), (1, (0, 4)), (1, (0, 3)), (2, (0, 3)), (3, (1, 4)), (5, (2, 4)), (9, (1, 3)), (12, (0, 6)))]
if __name__ == "__main__":
    for name, s in SETS.items():
        s = (s + [sfx([], 1)] * 64)[:64]
        open(os.path.join(sys.argv[1], name + ".p8"), "w").write("pico-8 cartridge // http://www.pico-8.com\nversion 42\n__lua__\nexport(\"" + name + "_%d.wav\")\nprinth(\"done\")\n__sfx__\n" + "\n".join(s) + "\n")
