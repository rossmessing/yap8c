#!/usr/bin/env python3
"""Two players online: netplay.py CART [SECONDS [LATENCY_MS]]. Two copies of this Mac's RetroArch play CART together, without a window,
sound, or anything of the user's settings and saves. Each gets random presses for its own player,
and they have different options. Compares each tick on both sides.
RetroArch itself slips once, for about as long as the connection takes, right after joining. Anything later is ours: it compares both
sides' states every 60 ticks here (600 normally), and sends the whole state again when they aren't the same, byte by byte.
ID=1, 2 ... for several at a time, SEED for other presses, LATE: seconds until the second player joins."""
import os, random, re, shutil, socket, struct, subprocess, sys, time
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); H = R + "/build/netplay"; os.makedirs(H, exist_ok=True)
RA = "/Applications/RetroArch.app/Contents/MacOS/RetroArch"
ID = os.environ.get("ID", ""); B = int(ID or 0) * 200 # ID=1, 2 ...: several pairs at a time
cart, seconds, delay = os.path.abspath(sys.argv[1]), float((sys.argv + ["20"])[2]), float(sys.argv[3]) / 1000 if len(sys.argv) > 3 else 0
core = H + "/netplay_libretro.dylib"
if not os.path.exists(core) or any(os.path.getmtime(f) > os.path.getmtime(core) for f in (R + "/tools/netplay.mm", R + "/src/libretro/libretro.cpp", R + "/build/libyap8c_box.a")):
    subprocess.run(["c++", "-std=c++17", "-O2", "-bundle", "-framework", "Foundation", "-I" + R + "/src", "-I" + R + "/src/libretro", "-I" + R + "/third_party/z8lua", R + "/tools/netplay.mm", R + "/build/libyap8c_box.a", "-o", core + ID], check=True)
    os.replace(core + ID, core)
PORT, late = 56435 + B, os.environ.get("LATE")
def start(who, base, more):
    d = f"{H}/{who}{ID}"; shutil.rmtree(d, ignore_errors=True)
    for x in ("saves", "states", "sys", "pl", "logs", "cache", "remaps", "home/Library/Application Support/RetroArch", "home/Documents"): os.makedirs(f"{d}/{x}")
    if os.path.isdir(f"{H}/{who}-saves"): shutil.copytree(f"{H}/{who}-saves", f"{d}/saves", dirs_exist_ok=True)
    c = dict(video_driver="null", audio_driver="null", input_driver="null", input_joypad_driver="null", menu_driver="null", audio_enable="false", video_vsync="false", vrr_runloop_enable="true", fastforward_ratio="1.0",
        savefile_directory=d + "/saves", savestate_directory=d + "/states", system_directory=d + "/sys", playlist_directory=d + "/pl", log_dir=d + "/logs", cache_directory=d + "/cache", input_remapping_directory=d + "/remaps",
        content_history_path=d + "/pl/h.lpl", content_favorites_path=d + "/pl/f.lpl", content_music_history_path=d + "/pl/m.lpl", content_video_history_path=d + "/pl/v.lpl", content_image_history_path=d + "/pl/i.lpl",
        core_options_path=d + "/options.cfg", config_save_on_exit="false", sort_savefiles_enable="false", history_list_enable="false", builtin_imageviewer_enable="false", pause_nonactive="false", savestate_auto_load="false", savestate_auto_save="false",
        netplay_public_announce="false", netplay_nat_traversal="false", netplay_use_mitm_server="false", netplay_max_connections="1", netplay_ip_port=str(PORT), netplay_check_frames="60", discord_allow="false", cheevos_enable="false",
        network_remote_enable="true", network_remote_base_port=str(base), network_remote_enable_user_p1="true", network_cmd_enable="true", network_cmd_port=str(base + 50), run_ahead_enabled="false", rewind_enable="false", log_verbosity="true", libretro_log_level="0", frontend_log_level="0",
        bundle_assets_extract_enable="false", bundle_assets_extract_version_current="0", bundle_assets_extract_last_version="999999", netplay_nickname=who, location_allow="false", camera_allow="false", check_firmware_before_loading="false")
    open(d + "/ra.cfg", "w").write("".join(f'{k} = "{v}"\n' for k, v in c.items()))
    if who == "guest": open(d + "/options.cfg", "w").write('yap8c_cpu = "4x (almost no slowdown)"\nyap8c_spread = "On"\nyap8c_buttons = "O on B, X on A"\n') # the host's have to win
    return subprocess.Popen([RA, "-v", "-c", d + "/ra.cfg", "-L", core, cart] + more, stdout=subprocess.DEVNULL, stderr=open(d + "/log.txt", "w"), stdin=subprocess.DEVNULL, cwd=d, env=dict(os.environ, HOME=d + "/home", CFFIXED_USER_HOME=d + "/home"))
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
def press(base, button, down): s.sendto(struct.pack("<iiiiHxx", 0, 1, 0, button, down), ("127.0.0.1", base))
host = start("host", (57400 + B), ["--host", f"--port={PORT}"]); time.sleep(float(late) if late else 1.5)
port = PORT
if delay: # everything between them takes longer
    import threading
    port += 1; l = socket.socket(); l.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1); l.bind(("127.0.0.1", port)); l.listen()
    def pump(a, b):
        import queue
        q = queue.Queue()
        def out():
            while True:
                t, x = q.get(); time.sleep(max(0, t - time.time()))
                try: b.sendall(x)
                except OSError: return
                if not x: return
        threading.Thread(target=out, daemon=True).start()
        while True:
            try: x = a.recv(65536)
            except OSError: x = b""
            q.put((time.time() + delay * random.uniform(.8, 1.3), x))
            if not x: return
    def accept():
        while True:
            a, _ = l.accept(); b = socket.create_connection(("127.0.0.1", PORT)); [x.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1) for x in (a, b)]
            threading.Thread(target=pump, args=(a, b), daemon=True).start(); threading.Thread(target=pump, args=(b, a), daemon=True).start()
    threading.Thread(target=accept, daemon=True).start()
guest = start("guest", (57500 + B), ["--connect=127.0.0.1", f"--port={port}"])
r = random.Random(int(os.environ.get("SEED", 1))); end = time.time() + seconds; held = {(57400 + B): set(), (57500 + B): set()}
while time.time() < end and host.poll() is None and guest.poll() is None:
    time.sleep(r.choice([.03, .05, .1]))
    b = r.choice([(57400 + B), (57500 + B)]); k = r.choice([4, 5, 6, 7, 8, 8, 0, 0]) # up down left right, A, B
    down = k not in held[b]; press(b, k, down); (held[b].add if down else held[b].discard)(k)
print(os.path.basename(cart), int(delay * 1000), "ms; host", host.poll(), "guest", guest.poll())
for p in (guest, host):
    if p.poll() is None: p.terminate()
    try: p.wait(5)
    except subprocess.TimeoutExpired: p.kill()
def seen(who):
    out = {}; joined = who == "host"; again = 0
    for l in open(f"{H}/{who}{ID}/log.txt", errors="replace"):
        joined |= "You have joined as player 2" in l
        m = re.search(r"\] u (\d+) (\S+ \d+)$", l)
        if m and joined: again += int(m[1]) in out; out.setdefault(int(m[1]), []).append(m[2])
    return out, again
(a, na), (b, nb) = seen("host"), seen("guest"); both = sorted(set(a) & set(b))[:-30] # the end may still have been a guess
bad = [n for n in both if a[n][-1] != b[n][-1]]
runs = [] # stretches that differ. RetroArch compares both sides every 60 updates here and repairs them
for n in bad:
    if runs and n == runs[-1][1] + 1: runs[-1][1] = n
    else: runs.append([n, n])
print(f"host {max(a, default=0)} updates ({na} again), guest {max(b, default=0)} ({nb} again); {len(both)} in both, {len(bad)} differ:", runs)
slip = max(runs, key=lambda r: r[1] - r[0], default=[0, 0]) # and before that, what the guest did alone
later = [r for r in runs if r[0] > slip[1]]
sys.exit(len(both) < 60 * seconds / 2 or bool(later))
