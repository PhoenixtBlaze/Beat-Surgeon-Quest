"""Takes maps that are ranked on each site from the site itself and sees if the mod agrees"""
import json, subprocess, sys, urllib.request
names = ["easy", "normal", "hard", "expert", "expertplus"]
def get(url):
    return json.loads(urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "BeatSurgeonQuest/test (+https://github.com/iamgage/Beat-Surgeon-Quest-)"}), timeout=30).read())
clean = lambda s: str(s).lower().replace("_", "").replace("+", "plus")
def check(site, hash, mode, difficulty, want):
    got = subprocess.run([sys.argv[1], site, hash, mode, str(difficulty)], capture_output=True, text=True).stdout.strip().split("\n")[-1]
    print("ok " if got == want else "BAD", site, hash[:8], mode, names[difficulty], got, "- expected", want); return got != want
bad = 0
def trying(f):
    global bad
    try: bad += f()
    except Exception as e: print("BAD", f.__name__, repr(e)[:300]); bad += 1
def beatleader():
    n = 0
    for m in get("https://api.beatleader.com/maps?page=1&count=3&type=ranked")["data"][:3]:
        for d in m.get("difficulties", [])[:3]:
            x = d.get("difficulty", d); n += check("bl", m["hash"], x["modeName"], names.index(clean(x["difficultyName"])), "ranked" if x["status"] == 3 else "not ranked")
    return n
def scoresaber():
    return sum(check("ss", l["songHash"], l["difficulty"]["gameMode"][4:], l["difficulty"]["difficulty"] // 2, "ranked") for l in get("https://scoresaber.com/api/leaderboards?ranked=true&page=1")["leaderboards"][:3])
def accsaber():
    d = get("https://api.accsaberreloaded.com/v1/maps?page=0&size=3"); print(json.dumps(d)[:900])
    n = 0
    for m in (d.get("content") or d.get("data") or d)[:3]:
        for x in m["difficulties"][:3]: n += check("as", m.get("songHash") or m["hash"], x["characteristic"], names.index(clean(x["difficulty"])), "ranked" if clean(x["status"]) == "ranked" else "not ranked")
    return n
for f in (beatleader, scoresaber, accsaber): trying(f)
sys.exit(bad > 0)
