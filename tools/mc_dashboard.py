#!/usr/bin/env python3
"""Turn build/mc/report.json (tools/mc_report.py) into tidy JSON files,
{rows, meta}, for the Monte Carlo playtest dashboard.

Usage: mc_dashboard.py build/mc   -> build/mc/dash/*.json
"""
import csv
import json
import os
import sys

OUT = sys.argv[1] if len(sys.argv) > 1 else "build/mc"
DASH = os.path.join(OUT, "dash")
MODES = {"0": "Free", "1": "1x", "2": "2x"}
CAUSE_LABEL = {"own_bomb": "own bomb", "enemy_bomb": "enemy bomb"}
CODE = open(__file__).read()


def write(name, rows, inputs):
    meta = [{"label": "mc_dashboard.py", "value": CODE, "type": "code", "lang": "python"},
            {"label": "Input", "value": inputs}]
    json.dump({"rows": rows, "meta": meta}, open(os.path.join(DASH, name + ".json"), "w"))


def main():
    rep = json.load(open(os.path.join(OUT, "report.json")))
    os.makedirs(DASH, exist_ok=True)
    src = "build/mc/report.json from tools/mc_run.sh (test/montecarlo.cpp)"

    # Outcomes per bot and mode, plus the survival curve.
    summary, survival = [], []
    for key, s in rep["A"].items():
        bot, diff = key.rsplit("_", 1)
        sk = s["stuck_kinds"]
        summary.append({"bot": bot, "mode": MODES[diff], "runs": s["runs"], "median": s["median"],
                        "p25": s["p25"], "p75": s["p75"], "p90": s["p90"], "max": s["max"],
                        "dead": round(s["dead"], 4), "stuck": round(s["stuck"], 4),
                        "stuck_hunter": sk.get("hunter", 0),
                        "stuck_other": sk.get("other", 0), "fog": "no"})
        if bot != "wanderer":
            for i, v in enumerate(s["survival"]):
                survival.append({"series": f"{bot} {MODES[diff]}", "bot": bot, "mode": MODES[diff],
                                 "depth": i + 1, "share": v})
    for diff, s in rep.get("fog", {}).items():
        summary.append({"bot": "player", "mode": MODES[diff], "runs": s["runs"], "median": s["median"],
                        "p25": s["p25"], "p75": s["p75"], "p90": s["p90"], "max": s["max"],
                        "dead": round(s["dead"], 4), "stuck": round(s["stuck"], 4),
                        "stuck_hunter": s["stuck_kinds"].get("hunter", 0),
                        "stuck_other": s["stuck_kinds"].get("other", 0), "fog": "yes"})
    write("summary", summary, src + ", section A")
    write("survival", survival, src + ", section A")

    # Death causes (player bot), shares within each depth band.
    deaths = []
    for key, bands in rep["B"].items():
        bot, diff = key.rsplit("_", 1)
        if bot != "player":
            continue
        for band in ("1-2", "3-5", "6-9", "10+", "all"):
            c = bands.get(band, {})
            tot = sum(c.values())
            for cause, n in c.items():
                deaths.append({"mode": MODES[diff], "band": band, "cause": CAUSE_LABEL.get(cause, cause),
                               "deaths": n, "band_deaths": tot, "share": round(n / tot, 4)})
    write("deaths", deaths, src + ", section B")

    hunter = []
    for key, h in rep["C"].items():
        bot, diff = key.rsplit("_", 1)
        hunter.append({"bot": bot, "mode": MODES[diff], "floors": h["floors"],
                       "spawn_rate": round(h["spawn_rate"], 4), "death_share": round(h["death_share"], 4),
                       "turns_median": h["turns_median"], "turns_p90": h["turns_p90"], "timer": h["timer"]})
    write("hunter", hunter, src + ", section C")

    upgrades = [{"upgrade": u, "runs": d["runs"], "median": d["median"], "mean": d["mean"],
                 "delta": d["delta_mean"], "ci95": d["ci95"],
                 "note": {"kick": "bot never kicks", "torch": "bot sees the whole map",
                          "bombs": "bot rarely has two bombs out"}.get(u, "")}
                for u, d in rep["D"].items()]
    write("upgrades", upgrades, src + ", section D (player bot, 1x, 2000 runs each)")

    mods = []
    for key, e in rep["E"].items():
        bot, diff = key.rsplit("_", 1)
        if bot != "player" or diff == "0":
            continue
        for m, s in e.items():
            mods.append({"mode": MODES[diff], "modifier": m, "floors": s["floors"],
                         "death_rate": round(s["death_rate"], 4), "stuck_rate": round(s["stuck_rate"], 4),
                         "turns": s["turns"], "hp_lost": s["hp_lost"]})
    write("modifiers", mods, src + ", section E")

    gen = [{"depth": r["depth"], "floors": r["floors"], "stairs_unreachable": r["stairs_unreachable"],
            "mean_path": r["mean_path"], "max_path": r["max_path"], "soft_on_path": r["mean_soft_on_path"],
            "enemies_1x": r["mean_enemies_1x"], "enemies_2x": r["mean_enemies_2x"]} for r in rep["F"]]
    write("generation", gen, "build/mc/gen.csv from test/mc --gen 100000")

    write("worst", rep["G"], src + ", section G")

    # Fuse rule experiment, if it was run: test/mc_fuse_N --start-upg wide:W
    # --out build/fuse/fN_wW (see docs/PLAYTEST.md).
    fuse_dir = os.path.join(os.path.dirname(OUT.rstrip("/")) or ".", "fuse")
    rules = {"9": "old: fuse always 3", "1": "new: +1 per Wide after the first",
             "0": "alternative: +1 per Wide"}
    fuse = []
    for r, label in rules.items():
        for w in (1, 2, 3):
            base = os.path.join(fuse_dir, f"f{r}_w{w}")
            if not os.path.exists(base + ".floors.csv"):
                continue
            fl = list(csv.DictReader(open(base + ".floors.csv")))
            rn = sorted(int(x["depth"]) for x in csv.DictReader(open(base + ".runs.csv")))
            n = len(fl)
            fuse.append({"rule": label, "wide": w, "runs": len(rn), "median_depth": rn[len(rn) // 2],
                         "kills": round(sum(int(x["kills"]) for x in fl) / n, 3),
                         "own_hits": round(sum(int(x["hit_own_bomb"]) for x in fl) / n, 3),
                         "death_rate": round(sum(x["outcome"] == "dead" for x in fl) / n, 4),
                         "stuck_rate": round(sum(x["outcome"] == "stuck" for x in fl) / n, 4)})
    if fuse:
        write("fuse", fuse, "build/fuse/*.csv from test/mc_fuse_N (player bot, 1x, start with N Wide, 2000 runs)")
    write("targets", [{"target": t["name"], "result": str(t["value"]), "status": "pass" if t["ok"] else "miss"}
                      for t in rep["targets"]], src + ", targets")
    print("wrote", sorted(os.listdir(DASH)))


if __name__ == "__main__":
    main()
