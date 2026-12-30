"""Which pictures of two players belong together, for replay.py and replay_sound.py. They are lines "pic HASH TIME HASH SAMPLES"."""
def pics(f): return [l.split()[1:] for l in open(f, errors="replace") if l.startswith("pic ")]

def compare(a, b, pairs=None):
    """Places where the lists part: (index in a, index in b, how many of each). A picture that only one of them showed is passed over. pairs: gets the indexes of those that belong together."""
    # When a cart first uses the extra colours, PICO-8 puts faint dots over the next few pictures, once.
    dots = 0; same = lambda x, y: x[0] == y[0] or (dots < 6 and x[2] == y[2])
    skip = len(a) > 1 and a[0][2] == '5f74cdc5' and (not b or a[1][0] != b[0][0]); a = a[skip:] # black, before the cart draws
    # PICO-8's own logo comes first, perhaps after a black screen that looks like the cart's.
    k = max(range(min(60, len(b))), key=lambda k: sum(same(x, y) for x, y in zip(a[:8], b[k:])), default=0)
    i, j = 0, k; out = []
    while i < len(a) and j < len(b):
        if same(a[i], b[j]):
            if pairs is not None: pairs.append((i + skip, j))
            dots += a[i][0] != b[j][0]; i += 1; j += 1; continue
        if dots < 6 and j and b[j][2] == b[j - 1][2]: dots += 1; j += 1; continue # the same once more, with or without them
        for n in range(1, 120): # the nearest place where three in a row agree again
            hit = [(x, n - x) for x in range(n + 1) if i + x + 3 <= len(a) and j + n - x + 3 <= len(b) and all(same(a[i + x + c], b[j + n - x + c]) for c in range(3))]
            if hit: break
        else: out.append((i + skip, j, len(a) - i, len(b) - j)); break
        out.append((i + skip, j, *hit[0])); i += hit[0][0]; j += hit[0][1]
    return out
