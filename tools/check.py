import time
"""Checks that the headset can load the mod: python3 tools/check.py <qmod> <game version> <nm> <system lib folder> <other libs...>
Gets the oldest mods it could meet (the core mods of that game version, or the version the qmod itself downloads)
and looks for everything the mod needs in them. Something missing would keep the whole mod from loading."""
import io, json, subprocess, sys, tempfile, urllib.request, zipfile, glob
qmod, game, nm, system, *others = sys.argv[1:]
def get(url, tries=6):
    try: return urllib.request.urlopen(url, timeout=60).read()
    except OSError: # GitHub is busy now and then
        if tries < 2: raise
        time.sleep(10)
        return get(url, tries - 1)
core = {m["id"]: m for m in json.loads(get("https://raw.githubusercontent.com/QuestPackageManager/bs-coremods/main/core_mods.json"))[game]["mods"]}
num = lambda v: tuple(int(x) for x in v.split("+")[0].split("-")[0].split("."))
def fits(version, wanted):
    v, w = num(version), num(wanted.lstrip("^=~>"))
    if wanted[0] == "=": return v == w
    if wanted[0] != "^": return v >= w
    top = next((i for i, x in enumerate(w) if x), 2)
    return v >= w and v[:top + 1] == w[:top + 1]
bad, have, seen = 0, set(), {}
def symbols(path, kind):
    out = subprocess.run([nm, "-D", kind, path], capture_output=True, text=True).stdout
    return {l.split()[-1].split("@")[0] for l in out.splitlines() if l.split() and (kind != "--undefined-only" or l.split()[0] == "U")}
def visit(data, who):
    global bad
    z = zipfile.ZipFile(io.BytesIO(data)); info = json.loads(z.read("mod.json"))
    for d in info.get("dependencies", []):
        id, wanted, url = d["id"], d["version"], d.get("downloadIfMissing")
        if id in core:
            ok = fits(core[id]["version"], wanted); print("ok " if ok else "BAD", who, "wants", id, wanted, "- core mod is", core[id]["version"])
            # a newer one is fetched when the core mod is too old, but then the core list and we disagree
            bad += not ok and who == "beat-surgeon"; url = core[id]["downloadLink"]
        if id in seen: continue
        seen[id] = wanted
        if not url: print("no download for", id); bad += d.get("required", True); continue
        inner = get(url); visit(inner, id)
        for n in zipfile.ZipFile(io.BytesIO(inner)).namelist():
            if n.endswith(".so"):
                with tempfile.NamedTemporaryFile(suffix=".so") as f:
                    f.write(zipfile.ZipFile(io.BytesIO(inner)).read(n)); f.flush(); have.update(symbols(f.name, "--defined-only"))
    return info
info = visit(open(qmod, "rb").read(), "beat-surgeon")
assert info["packageVersion"] == game, info["packageVersion"]
for f in glob.glob(system + "/lib[cmdlogz]*.so") + others: have |= symbols(f, "--defined-only")
z = zipfile.ZipFile(qmod)
assert sorted(z.namelist()) == ["libbeat-surgeon.so", "mod.json"], z.namelist()
with tempfile.NamedTemporaryFile(suffix=".so") as f:
    f.write(z.read("libbeat-surgeon.so")); f.flush(); need = symbols(f.name, "--undefined-only"); mine = symbols(f.name, "--defined-only")
missing = sorted(need - have)
print(len(need), "needed,", len(missing), "missing"); [print("  ", m) for m in missing]
assert {"setup", "late_load"} <= mine
assert not any("A64Hook" in n for n in need)
print("ok the headset can load it" if not missing and not bad else "::error::The headset can't load this"); sys.exit(bool(missing or bad))
