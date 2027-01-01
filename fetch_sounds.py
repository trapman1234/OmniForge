#!/usr/bin/env python3
"""Downloads the openly licensed recordings OmniForge plays and writes a key map for each.
Usage: python fetch_sounds.py OUTPUT_FOLDER      (needs git and internet access)"""
import hashlib, os, re, shutil, subprocess, sys, time, urllib.request, zipfile

REPOS = {  # name: (GitHub path, pinned commit, licence)
 "vsco":  ("sgossner/VSCO-2-CE", "52ceb8232052f43e60090dbdccc6eff7d0252ac2", "CC0"),
 "piano": ("sfzinstruments/SalamanderGrandPiano", "3382bf9496bba2486f5ab0de55a264d1dfc38404", "CC BY 3.0, Alexander Holm"),
 "ep":    ("sfzinstruments/jlearman.jRhodes3d", "4508215a0ec6613a2af19d6f4dc7b329e0e7bba0", "samples CC BY, J. Learman"),
 "gtr":   ("sfzinstruments/karoryfer.black-and-green-guitars", "b3b3249d37dc977a1a297bd2dc053e6d9b6b805c", "CC0, Karoryfer"),
 "ebass": ("sfzinstruments/karoryfer.growlybass", "4f483268fc66b5a6d5781d421c0d11b8d08d3fc6", "CC0, Karoryfer"),
 "ubass": ("sfzinstruments/karoryfer.meatbass", "ac9e859564bda286ab5ec672d00ff1aa2fef2895", "CC0, Karoryfer"),
 "vcsl":  ("sgossner/VCSL", "7f9e4b50cf48d03092cbcb8091c77bc67cd81409", "CC0"),
 "steel": ("sfzinstruments/jlearman.SteelDrum", "dc15a36ad69a43b0d240fcbd0cc78fbc61b2b47e", "public domain, J. Learman"),
 "drums": ("sfzinstruments/virtuosity_drums", "9f04cf9a734527edfbb0a4eee1f674e45bbf71bc", "CC0, Versilian Studios"),
}
NOTE = r"(?P<n>[A-Ga-g][#b]?)(?P<o>\d)"
# id: (repo, folder, filename pattern, semitone correction, max velocity layers)
STRUCK_PATH = "Idiophones/Struck Idiophones/"
PITCHED = {
 "grand":   ("piano", "Samples", "^"+NOTE+r"v(?P<v>4|9|14)\.flac$", 0, 3),
 "epiano":  ("ep", "jRhodes3d-st", r"^A_(?P<m>\d+)__\w+?_(?P<v>\d)-ST\.flac$", 0, 3),
 "gclean":  ("gtr", "Samples/green/ord", r"^twang_"+NOTE+r"_(?P<v>p|mf|f)_rr(?P<r>[12])\.wav$", -12, 3),
 "gblack":  ("gtr", "Samples/black/ord", r"^\w+?_"+NOTE+r"_(?P<v>p|mf|f)_rr(?P<r>[12])\.wav$", -12, 3),
 "ebass":   ("ebass", "sustain", "^"+NOTE+r"_(?P<v>p|f|ff)_rr(?P<r>[12])\.wav$", -12, 3),
 "upbass":  ("ubass", "Samples/pizz", "^"+NOTE+r"_vl(?P<v>\d)_rr(?P<r>[12])\.wav$", 0, 3),
 "violins": ("vsco", "Strings/Violin Section/susVib", r"_"+NOTE+r"_v(?P<v>\d)\.wav$", 12, 2),
 "violas":  ("vsco", "Strings/Viola Section/susvib", r"_"+NOTE+r"_v(?P<v>\d)_1\.wav$", 12, 2),
 "cellos":  ("vsco", "Strings/Cello Section/susvib", r"_"+NOTE+r"_v(?P<v>\d)_1\.wav$", 12, 2),
 "basses":  ("vsco", "Strings/Solo Contrabass/SusVib", r"_"+NOTE+r"_v(?P<v>\d)_rr1\.wav$", 12, 2),
 "violin":  ("vsco", "Strings/Solo Violin/Arco Vib", r"_"+NOTE+r"_(?P<v>p|f)\.wav$", 0, 2),
 "pizz":    ("vsco", "Strings/Violin Section/Pizz", r"_"+NOTE+r"_v(?P<v>\d)_rr(?P<r>[12])\.wav$", 12, 2),
 "spicc":   ("vsco", "Strings/Violin Section/Spic", r"_"+NOTE+r"_v(?P<v>\d)_rr(?P<r>[12])\.wav$", 12, 2),
 "harp":    ("vsco", "Strings/Harp", r"_"+NOTE+r"_(?P<v>mf|f)\.wav$", 0, 1),
 "trumpet": ("vsco", "Brass/Trumpet/susvib", r"_"+NOTE+r"_v(?P<v>\d)_rr1\.wav$", 12, 2),
 "horn":    ("vsco", "Brass/F Horn/sus", r"_"+NOTE+r"_v(?P<v>\d)_1\.wav$", 12, 3),
 "trombone":("vsco", "Brass/Tenor Trombone/sus", r"_"+NOTE+r"_v(?P<v>\d)_1\.wav$", 12, 3),
 "tuba":    ("vsco", "Brass/Tuba/sus", r"_"+NOTE+r"_v(?P<v>\d)_rr1_Mid\.wav$", 12, 3),
 "flute":   ("vsco", "Woodwinds/Flute/susvib", r"_"+NOTE+r"_v(?P<v>\d)_1\.wav$", 12, 1),
 "clarinet":("vsco", "Woodwinds/Clarinet/susLong", r"_"+NOTE+r"_v(?P<v>\d)_rr1_sum\.wav$", 12, 3),
 "oboe":    ("vsco", "Woodwinds/Oboe/Vib", r"_"+NOTE+r"_v(?P<v>\d)_Main\.wav$", 12, 2),
 "bassoon": ("vsco", "Woodwinds/Bassoon/sus", r"_"+NOTE+r"_v(?P<v>\d)_1\.wav$", 12, 2),
 "organ":   ("vsco", "Keys/Organ/Loud", r"^Rode_Man3Open_(?P<m>\d+)\.wav$", 35, 1),
 "glock":   ("vsco", "Percussion/Glock", r"_"+NOTE+r"\.wav$", 12, 1),
 "marimba": ("vcsl", STRUCK_PATH+"Marimba", r"_"+NOTE+r"_(?P<v>soft|med|loud)_01\.wav$", 12, 3),
 "steel":   ("steel", "flac", r"^SteelDrum_(?P<m>\d+)_+\w+?_(?P<v>\d)(?:-(?P<r>1))?\.flac$", 0, 3),
 "recorder":("vcsl", "Aerophones/Edge-blown Aerophones/Baroque Soprano Recorder/Sustain", r"_"+NOTE+r"_rr1_Main\.wav$", 12, 1),
 "ocarina": ("vcsl", "Aerophones/Edge-blown Aerophones/Ocarina, Typical/Sustains/SusVib", r"_"+NOTE+r"\.wav$", 12, 1),
 "chimes":  ("vcsl", STRUCK_PATH+"Tubular Bells 1", r"^chimes_"+NOTE+r"_(?P<v>pp|p|f|ff|fff)_rr\d\.wav$", 12, 2),
 "folkharp":("vcsl", "Chordophones/Composite Chordophones/Folk Harp", r"_"+NOTE+r"_v(?P<v>\d)_RR1\.wav$", 12, 2),
 "xylo":    ("vsco", "Percussion/Xylo", r"_"+NOTE+r"_ff_01_far\.wav$", 12, 1),
}
# drum keys (General MIDI numbers): (folder, filename without the velocity/round-robin ending)
DRUMS = {35:("kick","mid_kick_snoff"), 36:("kick","mid_kick_snon"), 37:("snare","mid_snare_crossstick"),
 38:("snare","mid_snare_center"), 40:("snare","mid_snare_rimshot"), 42:("hh","mid_hh_closed"), 44:("hh","mid_hh_pedal"),
 46:("hh","mid_hh_open"), 41:("ltom","mid_ltom_center"), 43:("ltom","mid_ltom_offcenter"), 48:("htom","mid_htom_center"),
 50:("htom","mid_htom_offcenter"), 49:("crash","mid_crash_crash"), 57:("crash","mid_crash_sizzle"),
 51:("ride","mid_ride_ride"), 53:("ride","mid_ride_bell")}
RANK = {"pp":1, "p":2, "soft":2, "mf":3, "med":3, "f":4, "loud":4, "ff":5, "fff":6}
CHOIR_URL = "https://github.com/thepok/epic-choir/releases/download/v1.0/epic-choir-v1.0-%s.zip"
CHOIR_SHA = {"S":"06943e75d638ccaf630eedff51cf177fe5bbd87b4ce7fe799c4db46b8df48209",
             "A":"a0ab193e78f45a9e8925280bc19b6dfee215b87f968481d14fd3dcbb2d58b7cf",
             "T":"72a8cbe9e7ee8e99a49ad0e771c70b4bcd0b7ac6f23cfd75bf8376c03257a26f",
             "B":"3f78e9b59018dc2ef45bb30d1b57cb68f22768d15e1f1c1a4f93d0b5e4b3002f"}
CHOIRS = {  # which singers cover which keys: (part, first key, last key)
 "women": [("A",0,65), ("S",66,127)], "men": [("B",0,53), ("T",54,127)],
 "full":  [("B",0,50), ("T",51,59), ("A",60,70), ("S",71,127)]}

STRUCK = STRUCK_PATH
SKIN = "Membranophones/Struck Membranophones/"
V = "vcsl"
def one(folder, pattern, repo=V): return (repo, folder, pattern)
BD = one(SKIN+"Bass Drum 2", r"^bassdrum_hit_ff\.wav$")
BD1 = one(SKIN+"Bass Drum 1", r"_v7_rr1_")
GONG = one(STRUCK+"Gong 1", r"^gong_fff\.wav$")
GONGSOFT = one(STRUCK+"Gong 1", r"^gong_2_f\.wav$")
CLASH = one(STRUCK+"Clash Cymbals 1", r"crash1_ff2")
SWELL = one(STRUCK+"Suspended Cymbal 1", r"cresc_4s")
SHORTSWELL = one(STRUCK+"Suspended Cymbal 1", r"cresc_2s")
ANVIL = one(STRUCK+"Anvil", r"Hit1_v3")
TIMP = one(SKIN+"Timpani 1/Hit", r"^Timpani1_Hit_v4_rr1")
TIMP2 = one(SKIN+"Timpani 1/Hit", r"^Timpani3_Hit_v4_rr1")
ROPE = one(SKIN+"Snare Drum, Rope Tension/Low", r"_sn_Main_vl3_rr1")
FRAME = one(SKIN+"Frame Drum", r"^HDrumL_Hit_v3_rr1")
ROLL = one(SKIN+"Bass Drum 2", r"^bassdrum_cresc_med")
# every key layers these recordings into one hit
IMPACTS = {60:[BD], 61:[BD1,FRAME], 62:[BD,GONG], 63:[GONG], 64:[BD,CLASH], 65:[CLASH], 66:[BD,TIMP], 67:[TIMP,TIMP2,BD1],
  68:[ANVIL,BD], 69:[ANVIL], 70:[BD,BD1,CLASH,GONG,TIMP], 71:[SWELL], 72:[ROLL], 73:[ROLL,SWELL], 74:[ROPE,BD],
  75:[FRAME,BD,ANVIL], 76:[GONGSOFT,TIMP2], 77:[SHORTSWELL], 78:[TIMP2], 79:[ROPE]}
BONGO = SKIN+"Bongos"; CONGA = SKIN+"Conga"; SHAKE = STRUCK+"Shaker, Small"
TROPKIT = {60:one(CONGA,r"^Tumba_HitFM_v4_rr1"), 61:one(CONGA,r"^Conga_HitN_v3_rr1"), 62:one(CONGA,r"^Quinto_HitN_v3_rr1"),
  63:one(CONGA,r"^Conga_HitFM_v2_rr1"), 64:one(BONGO,r"^BongoL_Hit1_v3_rr1"), 65:one(BONGO,r"^BongoH_Hit1_v3_rr1"),
  66:one(BONGO,r"^BongoH_HitMuted1_v3_rr1"), 67:one(SHAKE,r"ShakerDouble_Down_rr1"), 68:one(SHAKE,r"ShakerDouble_Up_rr1"),
  69:one(SHAKE,r"Shaker_Slap_rr1"), 70:one(STRUCK+"Claves",r"\.wav$"), 71:one(STRUCK+"Cowbells",r"\.wav$"),
  72:one(STRUCK+"Agogo Bells",r"\.wav$"), 73:one(STRUCK+"Woodblock",r"\.wav$"),
  76:one(STRUCK+"Tambourine 1",r"\.wav$")}
# orchestral stab sections: (repo, folder, pattern, octave correction, lowest key, highest key)
STABS = [("vsco","Brass/Tenor Trombone/stac", r"_"+NOTE+r"_v(?P<v>\d)_rr1\.wav$", 12, 36, 72),
         ("vsco","Brass/F Horn/stac", r"_"+NOTE+r"_v(?P<v>\d)_rr1\.wav$", 12, 43, 76),
         ("vsco","Strings/Cello Section/spic", r"_"+NOTE+r"_v(?P<v>\d)_RR1\.wav$", 12, 36, 67),
         ("vsco","Strings/Violin Section/Spic", r"_"+NOTE+r"_v(?P<v>\d)_rr1\.wav$", 12, 55, 84),
         ("vsco","Brass/Trumpet/stac", r"_"+NOTE+r"_v(?P<v>\d)_rr1\.wav$", 12, 55, 84),
         ("vsco","Brass/Tuba/stac", r"_"+NOTE+r"_v(?P<v>\d)_rr1_Sum\.wav$", 12, 36, 47)]

def fetch_choir(cache, out):
    """Downloads the choir (CC BY 4.0) and writes one key map per group and vowel."""
    dest = os.path.join(out, "_choir"); os.makedirs(dest, exist_ok=True)
    have = {}
    for part, sha in CHOIR_SHA.items():
        path = os.path.join(cache, part + ".zip")
        for attempt in range(1, 6):
            try:
                print(f"downloading choir part {part}", flush=True)
                urllib.request.urlretrieve(CHOIR_URL % part, path)
                with open(path, "rb") as f:
                    if hashlib.sha256(f.read()).hexdigest() != sha: raise OSError("checksum mismatch")
                break
            except Exception as e:
                if attempt == 5: sys.exit(f"could not download the choir: {e}")
                print(f"retrying: {e}", flush=True); time.sleep(attempt * 10)
        with zipfile.ZipFile(path) as z:
            for info in z.infolist():
                m = re.match(r"samples/%s/(%s_(ah|oh|oo)_(mf|f)_([A-G]s?)(\d)\.wav)$" % (part, part), info.filename)
                if not m: continue
                name, vowel, dyn, n, octave = m.groups()
                with open(os.path.join(dest, name), "wb") as f: f.write(z.read(info))
                midi = (int(octave) + 1) * 12 + SEMI[n.lower().replace("s", "#")]
                have.setdefault((part, vowel), []).append((midi, 0 if dyn == "mf" else 1, name))
        os.remove(path)
    for group, parts in CHOIRS.items():
        for vowel in ("ah", "oh", "oo"):
            d = os.path.join(out, f"choir_{group}_{vowel}"); os.makedirs(d, exist_ok=True)
            with open(os.path.join(d, "map.txt"), "w") as f:
                for part, lo, hi in parts:
                    rows = sorted(have[(part, vowel)])
                    assert rows, f"no choir recordings for {part} {vowel}"
                    for midi, layer, name in rows:
                        if lo <= midi <= hi: f.write(f"{midi} {midi} {layer} 2 ../_choir/{name}\n")
SEMI = {"c":0,"c#":1,"db":1,"d":2,"d#":3,"eb":3,"e":4,"f":5,"f#":6,"gb":6,"g":7,"g#":8,"ab":8,"a":9,"a#":10,"bb":10,"b":11}

def git(*a, cwd=None):
    r = subprocess.run(["git", "-c", "core.quotepath=false", *a], cwd=cwd, capture_output=True, encoding="utf-8")
    if r.returncode: sys.exit(f"git {a[0]} failed: {r.stderr}")
    return r.stdout

def fetch_contents(repo_dir, hashes):
    """Gets the contents of the chosen files from GitHub, retrying if the connection drops."""
    command = ["git", "-c", "fetch.negotiationAlgorithm=noop", "fetch", "-q", "--no-tags", "--no-write-fetch-head",
               "--recurse-submodules=no", "--filter=blob:none", "--stdin", "origin"]
    for attempt in range(1, 6):
        r = subprocess.run(command, cwd=repo_dir, input="".join(h + "\n" for h in hashes).encode(), capture_output=True)
        if r.returncode == 0: return
        print(f"download attempt {attempt} failed: {r.stderr.decode(errors='replace')}", flush=True)
        time.sleep(attempt * 10)
    sys.exit("could not download the recordings; see the messages above")

def save(repo_dir, blob, target):
    """Writes one recording exactly as stored (no checkout, so no path or line-ending surprises)."""
    r = subprocess.run(["git", "cat-file", "blob", blob], cwd=repo_dir, capture_output=True)
    if r.returncode: sys.exit(f"could not read {target}: {r.stderr.decode(errors='replace')}")
    with open(target, "wb") as f: f.write(r.stdout)

def spread(items, n):
    """Picks n items evenly, always keeping the loudest."""
    if len(items) <= n: return items
    return [items[round((i + 1) * len(items) / n) - 1] for i in range(n)]

def main(out):
    cache = os.path.join(out, "_download")
    os.makedirs(cache, exist_ok=True)
    trees, blobs, plan = {}, {}, {}
    for key, (path, sha, _) in REPOS.items():
        d = os.path.join(cache, key)
        if not os.path.isdir(d):
            git("clone", "-q", "--depth", "1", "--filter=blob:none", "--no-checkout", f"https://github.com/{path}.git", d)
        git("fetch", "-q", "--depth", "1", "--filter=blob:none", "origin", sha, cwd=d)
        entries = [line.split("\t", 1) for line in git("ls-tree", "-r", sha, cwd=d).splitlines()]
        blobs[key] = {name: meta.split()[2] for meta, name in entries}
        trees[key] = list(blobs[key])

    for inst, (repo, folder, pattern, shift, layers) in PITCHED.items():
        found = {}  # note -> velocity -> [files]
        for f in trees[repo]:
            d, _, name = f.rpartition("/")
            m = re.search(pattern, name) if d == folder else None
            if not m: continue
            g = m.groupdict()
            midi = int(g["m"]) if g.get("m") else (int(g["o"]) + 1) * 12 + SEMI[g["n"].lower()]
            v = g.get("v") or "1"
            found.setdefault(midi + shift, {}).setdefault(RANK.get(v) or int(v), []).append(f)
        assert found, f"no recordings matched for {inst}"
        rows = []
        for note, vels in sorted(found.items()):
            chosen = spread(sorted(vels), layers)
            for i, v in enumerate(chosen):
                for f in sorted(vels[v])[:2]: rows.append((repo, f, note, note, i, len(chosen)))
        plan[inst] = rows

    rows = []
    for note, (sub, prefix) in DRUMS.items():
        vels = {}
        for f in trees["drums"]:
            d, _, name = f.rpartition("/")
            m = re.match(re.escape(prefix) + r"_vl(\d+)(?:_rr(\d+))?\.flac$", name)
            if d.startswith("Samples/mid/") and m: vels.setdefault(int(m[1]), []).append(f)
        assert vels, f"no drum recordings for {prefix}"
        chosen = spread(sorted(vels), 4)
        for i, v in enumerate(chosen):
            for f in sorted(vels[v])[:3]: rows.append(("drums", f, -1, note, i, len(chosen)))
    plan["kit"] = rows

    def match(source):
        repo, folder, pattern = source
        hits = sorted(f for f in trees[repo] if f.rpartition("/")[0] == folder and re.search(pattern, f.rpartition("/")[2]))
        assert hits, f"no recording matches {folder} {pattern}"
        return (repo, hits[0])
    plan["hit_impacts"] = [(*match(s), key, key, 0, 1) for key, sources in IMPACTS.items() for s in sources]
    plan["tropkit"] = [(*match(s), -1, key, 0, 1) for key, s in TROPKIT.items()]
    sections = []
    for repo, folder, pattern, shift, lo, hi in STABS:
        notes = {}
        for f in trees[repo]:
            d, _, name = f.rpartition("/")
            m = re.search(pattern, name) if d == folder else None
            if m: notes.setdefault((int(m["o"]) + 1) * 12 + SEMI[m["n"].lower()] + shift, {})[int(m["v"])] = f
        assert notes, f"no recordings in {folder}"
        sections.append((repo, {n: v[max(v)] for n, v in notes.items()}, lo, hi))
    stabs = []
    for key in range(36, 85, 3):
        for repo, notes, lo, hi in sections:
            if not lo <= key <= hi: continue
            root = min(notes, key=lambda n: abs(n - key))
            if abs(root - key) <= 7: stabs.append((repo, notes[root], root, key, 0, 1))
    plan["hit_stabs"] = stabs

    for key, (_, sha, _) in REPOS.items():
        files = sorted({r[1] for rs in plan.values() for r in rs if r[0] == key})
        print(f"downloading {len(files)} files from {REPOS[key][0]}", flush=True)
        hashes = [blobs[key][f] for f in files]
        for i in range(0, len(hashes), 40):
            fetch_contents(os.path.join(cache, key), hashes[i:i+40])

    fetch_choir(cache, out)

    for inst, rows in plan.items():
        dest = os.path.join(out, inst); os.makedirs(dest, exist_ok=True)
        with open(os.path.join(dest, "map.txt"), "w") as mapfile:
            for repo, f, root, key, layer, count in rows:
                name = f.rpartition("/")[2]
                save(os.path.join(cache, repo), blobs[repo][f], os.path.join(dest, name))
                mapfile.write(f"{root} {key} {layer} {count} {name}\n")
    with open(os.path.join(out, "CREDITS.txt"), "w") as c:
        c.write("Instrument recordings used by OmniForge (unmodified):\n")
        for path, _, licence in REPOS.values(): c.write(f"  https://github.com/{path}  ({licence})\n")
        c.write("Choir: samples derived from VocalSet (Wilkins, Seetharaman, Wahl, Pardo 2018), CC BY 4.0,\n"
                "  https://doi.org/10.5281/zenodo.1442513, epic-choir by thepok: https://github.com/thepok/epic-choir\n")
    print("done")

if __name__ == "__main__":
    out = os.path.abspath(sys.argv[1])
    main(out)
    def force(func, path, _): os.chmod(path, 0o700); func(path)  # git files are read-only on Windows
    shutil.rmtree(os.path.join(out, "_download"), onerror=force)
