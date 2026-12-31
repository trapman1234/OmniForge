#!/usr/bin/env python3
"""Downloads the openly licensed recordings OmniForge plays and writes a key map for each.
Usage: python fetch_sounds.py OUTPUT_FOLDER      (needs git and internet access)"""
import os, re, shutil, subprocess, sys, time

REPOS = {  # name: (GitHub path, pinned commit, licence)
 "vsco":  ("sgossner/VSCO-2-CE", "52ceb8232052f43e60090dbdccc6eff7d0252ac2", "CC0"),
 "piano": ("sfzinstruments/SalamanderGrandPiano", "3382bf9496bba2486f5ab0de55a264d1dfc38404", "CC BY 3.0, Alexander Holm"),
 "ep":    ("sfzinstruments/jlearman.jRhodes3d", "4508215a0ec6613a2af19d6f4dc7b329e0e7bba0", "samples CC BY, J. Learman"),
 "gtr":   ("sfzinstruments/karoryfer.black-and-green-guitars", "b3b3249d37dc977a1a297bd2dc053e6d9b6b805c", "CC0, Karoryfer"),
 "ebass": ("sfzinstruments/karoryfer.growlybass", "4f483268fc66b5a6d5781d421c0d11b8d08d3fc6", "CC0, Karoryfer"),
 "ubass": ("sfzinstruments/karoryfer.meatbass", "ac9e859564bda286ab5ec672d00ff1aa2fef2895", "CC0, Karoryfer"),
 "drums": ("sfzinstruments/virtuosity_drums", "9f04cf9a734527edfbb0a4eee1f674e45bbf71bc", "CC0, Versilian Studios"),
}
NOTE = r"(?P<n>[A-Ga-g][#b]?)(?P<o>\d)"
# id: (repo, folder, filename pattern, semitone correction, max velocity layers)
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
 "marimba": ("vsco", "Percussion/Marimba", r"_"+NOTE+r"_loud_01\.wav$", 12, 1),
 "xylo":    ("vsco", "Percussion/Xylo", r"_"+NOTE+r"_ff_01_far\.wav$", 12, 1),
}
# drum keys (General MIDI numbers): (folder, filename without the velocity/round-robin ending)
DRUMS = {35:("kick","mid_kick_snoff"), 36:("kick","mid_kick_snon"), 37:("snare","mid_snare_crossstick"),
 38:("snare","mid_snare_center"), 40:("snare","mid_snare_rimshot"), 42:("hh","mid_hh_closed"), 44:("hh","mid_hh_pedal"),
 46:("hh","mid_hh_open"), 41:("ltom","mid_ltom_center"), 43:("ltom","mid_ltom_offcenter"), 48:("htom","mid_htom_center"),
 50:("htom","mid_htom_offcenter"), 49:("crash","mid_crash_crash"), 57:("crash","mid_crash_sizzle"),
 51:("ride","mid_ride_ride"), 53:("ride","mid_ride_bell")}
RANK = {"p":1, "mf":2, "f":3, "ff":4}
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

    for key, (_, sha, _) in REPOS.items():
        files = sorted({r[1] for rs in plan.values() for r in rs if r[0] == key})
        print(f"downloading {len(files)} files from {REPOS[key][0]}", flush=True)
        hashes = [blobs[key][f] for f in files]
        for i in range(0, len(hashes), 40):
            fetch_contents(os.path.join(cache, key), hashes[i:i+40])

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
    print("done")

if __name__ == "__main__":
    out = os.path.abspath(sys.argv[1])
    main(out)
    def force(func, path, _): os.chmod(path, 0o700); func(path)  # git files are read-only on Windows
    shutil.rmtree(os.path.join(out, "_download"), onerror=force)
