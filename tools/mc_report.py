#!/usr/bin/env python3
"""Summarise the Monte Carlo playtest CSVs (tools/mc_run.sh) into
report.md (tables, target checks) and report.json (data for a dashboard).

Usage: mc_report.py build/mc
"""
import csv
import glob
import json
import math
import os
import statistics
import sys
from collections import Counter, defaultdict

OUT = sys.argv[1] if len(sys.argv) > 1 else "build/mc"
MODES = {0: "Free", 1: "1x", 2: "2x"}
BOTS = ["wanderer", "runner", "player"]
CAUSES = ["pacer", "wanderer", "stalker", "armored", "splitter", "kicker", "bomber",
          "hunter", "own_bomb", "enemy_bomb"]
UPGRADES = ["none", "bombs", "wide", "spread", "pierce", "cluster", "remote", "kick",
            "heal", "shield", "torch"]
MAX_SURVIVAL_DEPTH = 20


def load(prefix):
    runs = list(csv.DictReader(open(prefix + ".runs.csv")))
    floors = list(csv.DictReader(open(prefix + ".floors.csv")))
    for r in runs:
        r["depth"] = int(r["depth"])
        r["turns"] = int(r["turns"])
    for f in floors:
        for k in ("depth", "turns", "hp_start", "hp_end", "hunter_spawned", "items_offered",
                  "items_picked", "kills", "bombs_placed"):
            f[k] = int(f[k])
        f["hunter_at"] = int(f.get("hunter_at") or 0)
    return runs, floors


def pct(xs, p):
    xs = sorted(xs)
    if not xs:
        return 0
    return xs[min(len(xs) - 1, int(p / 100 * len(xs)))]


def stuck_kind(f):
    if f["hunter_spawned"]:
        return "hunter"
    return "other"


def summary(runs, floors):
    depths = [r["depth"] for r in runs]
    n = len(runs)
    out = Counter(r["outcome"] for r in runs)
    surv = [sum(1 for d in depths if d >= k) / n for k in range(1, MAX_SURVIVAL_DEPTH + 1)]
    stuck = Counter(stuck_kind(f) for f in floors if f["outcome"] == "stuck")
    return {
        "runs": n,
        "median": statistics.median(depths),
        "p25": pct(depths, 25), "p75": pct(depths, 75), "p90": pct(depths, 90),
        "max": max(depths),
        "mean": round(statistics.mean(depths), 2),
        "dead": out["dead"] / n, "stuck": out["stuck"] / n, "maxdepth": out["maxdepth"] / n,
        "stuck_kinds": dict(stuck),
        "survival": [round(s, 4) for s in surv],
        "turns_per_run": round(statistics.mean(r["turns"] for r in runs), 1),
    }


def band(d):
    return "1-2" if d <= 2 else "3-5" if d <= 5 else "6-9" if d <= 9 else "10+"


def death_causes(runs):
    by = defaultdict(Counter)
    for r in runs:
        if r["outcome"] == "dead":
            by[band(r["depth"])][r["died_by"]] += 1
            by["all"][r["died_by"]] += 1
    return {b: dict(c) for b, c in by.items()}


def hunter_stats(runs, floors, diff):
    played = [f for f in floors if f["outcome"] in ("descend", "dead")]
    spawned = sum(f["hunter_spawned"] for f in floors)
    deaths = sum(1 for r in runs if r["outcome"] == "dead")
    by_hunter = sum(1 for r in runs if r["outcome"] == "dead" and r["died_by"] == "hunter")
    # The timer depends on the floor (base + time per cell to the stairs):
    # report its median, and count floors that ran past their own timer.
    timers = [f["hunter_at"] for f in floors if f["hunter_at"]]
    timer = statistics.median(timers) if timers else None
    turns = [f["turns"] for f in played]
    return {
        "floors": len(floors),
        "spawn_rate": spawned / max(1, len(floors)),
        "death_share": by_hunter / max(1, deaths),
        "turns_median": statistics.median(turns) if turns else 0,
        "turns_p90": pct(turns, 90),
        "timer": timer,
        "over_timer": sum(1 for f in played if f["hunter_at"] and f["turns"] >= f["hunter_at"]) / max(1, len(played)),
    }


def modifier_stats(floors):
    by = defaultdict(lambda: Counter())
    for f in floors:
        c = by[f["modifier"]]
        c["floors"] += 1
        c[f["outcome"]] += 1
        c["turns"] += f["turns"]
        c["hp_lost"] += max(0, f["hp_start"] - f["hp_end"])
    out = {}
    for m, c in by.items():
        n = c["floors"]
        out[m] = {"floors": n, "death_rate": c["dead"] / n, "stuck_rate": c["stuck"] / n,
                  "turns": round(c["turns"] / n, 1), "hp_lost": round(c["hp_lost"] / n, 2)}
    return out


def mean_ci(xs):
    m = statistics.mean(xs)
    se = statistics.stdev(xs) / math.sqrt(len(xs)) if len(xs) > 1 else 0
    return m, 1.96 * se


def main():
    rep = {"A": {}, "B": {}, "C": {}, "D": {}, "E": {}, "F": [], "G": [], "fog": {}, "targets": []}
    data = {}
    for bot in BOTS:
        for diff in MODES:
            p = os.path.join(OUT, f"A_{bot}_{diff}")
            if not os.path.exists(p + ".runs.csv"):
                continue
            runs, floors = load(p)
            data[(bot, diff)] = (runs, floors)
            rep["A"][f"{bot}_{diff}"] = summary(runs, floors)
            if diff:
                rep["B"][f"{bot}_{diff}"] = death_causes(runs)
                rep["C"][f"{bot}_{diff}"] = hunter_stats(runs, floors, diff)
            rep["E"][f"{bot}_{diff}"] = modifier_stats(floors)

    for diff in (1, 2):
        p = os.path.join(OUT, f"fog_player_{diff}")
        if os.path.exists(p + ".runs.csv"):
            runs, floors = load(p)
            rep["fog"][str(diff)] = summary(runs, floors)

    base = None
    for u in UPGRADES:
        p = os.path.join(OUT, f"D_{u}")
        if not os.path.exists(p + ".runs.csv"):
            continue
        runs, _ = load(p)
        depths = [r["depth"] for r in runs]
        m, ci = mean_ci(depths)
        rep["D"][u] = {"runs": len(runs), "median": statistics.median(depths), "mean": round(m, 2),
                       "ci95": round(ci, 2)}
        if u == "none":
            base = m
    for u, d in rep["D"].items():
        d["delta_mean"] = round(d["mean"] - base, 2) if base is not None else None

    gp = os.path.join(OUT, "gen.csv")
    if os.path.exists(gp):
        rep["F"] = [{k: (float(v) if "." in v else int(v)) for k, v in row.items()}
                    for row in csv.DictReader(open(gp))]

    # G: worst seeds for the player bot: died on floor 1-2, fastest first.
    for diff in (1, 2):
        runs, _ = data.get(("player", diff), ([], []))
        worst = sorted((r for r in runs if r["outcome"] == "dead" and r["depth"] <= 2),
                       key=lambda r: (r["depth"], r["turns"]))[:10]
        rep["G"] += [{"seed": int(r["seed"]), "seed_hex": "%04X" % int(r["seed"]), "mode": MODES[diff],
                      "depth": r["depth"], "turns": r["turns"], "died_by": r["died_by"]} for r in worst]

    # Targets (placeholders agreed in the plan).
    def target(name, value, ok, shown):
        rep["targets"].append({"name": name, "value": shown, "ok": bool(ok)})

    a1, a2 = rep["A"].get("player_1"), rep["A"].get("player_2")
    if a1:
        target("1x player bot: median depth 6-10", a1["median"], 6 <= a1["median"] <= 10, a1["median"])
        runs1 = data[("player", 1)][0]
        dead1 = [r for r in runs1 if r["outcome"] == "dead"]
        f1 = sum(1 for r in dead1 if r["depth"] == 1) / max(1, len(dead1))
        target("1x: under 5% of deaths on floor 1", f1, f1 < 0.05, f"{f1:.0%}")
    if a1 and a2:
        ratio = a2["median"] / a1["median"]
        target("2x median about half of 1x (0.35-0.65)", ratio, 0.35 <= ratio <= 0.65, f"{ratio:.2f}")
    for diff in (1, 2):
        b = rep["B"].get(f"player_{diff}", {}).get("all", {})
        tot = sum(b.values())
        if tot:
            own = b.get("own_bomb", 0) / tot
            target(f"{MODES[diff]}: own-bomb deaths under 20%", own, own < 0.2, f"{own:.0%}")
            hunt = b.get("hunter", 0) / tot
            target(f"{MODES[diff]}: hunter under 10% of deaths", hunt, hunt < 0.1, f"{hunt:.0%}")
    if rep["D"]:
        deltas = {u: d["delta_mean"] for u, d in rep["D"].items() if u != "none"}
        big = [u for u, v in deltas.items() if v > 3]
        flat = [u for u, d in rep["D"].items() if u != "none" and abs(d["delta_mean"]) <= d["ci95"]]
        target("No upgrade worth more than +3 mean depth alone", deltas, not big,
               "over: " + (", ".join(big) or "none"))
        target("No upgrade that does nothing (delta within noise)", deltas, not flat,
               "flat: " + (", ".join(flat) or "none"))
    if rep["F"]:
        bad = sum(r["stairs_unreachable"] for r in rep["F"])
        n = sum(r["floors"] for r in rep["F"])
        target("Generation: no stuck or unreachable floors", bad, bad == 0, f"{bad} of {n}")

    json.dump(rep, open(os.path.join(OUT, "report.json"), "w"), indent=1)
    write_md(rep)


def write_md(rep):
    L = ["# Monte Carlo playtest report", ""]
    L += ["## Targets", "", "| Target | Result | |", "|---|---|---|"]
    for t in rep["targets"]:
        L.append(f"| {t['name']} | {t['value']} | {'pass' if t['ok'] else '**miss**'} |")
    L += ["", "## A. Depth reached", "",
          "| Bot | Mode | Runs | Median | p25-p75 | p90 | Max | Dead | Stuck | Stuck: hunter / other |",
          "|---|---|---|---|---|---|---|---|---|---|"]
    for k, s in rep["A"].items():
        bot, diff = k.rsplit("_", 1)
        sk = s["stuck_kinds"]
        L.append(f"| {bot} | {MODES[int(diff)]} | {s['runs']} | {s['median']} | {s['p25']}-{s['p75']} | "
                 f"{s['p90']} | {s['max']} | {s['dead']:.0%} | {s['stuck']:.0%} | "
                 f"{sk.get('hunter', 0)} / {sk.get('other', 0)} |")
    if rep["fog"]:
        L += ["", "With fog of war (player bot knows only what it has seen):", ""]
        for diff, s in rep["fog"].items():
            full = rep["A"].get(f"player_{diff}")
            L.append(f"- {MODES[int(diff)]}: median {s['median']} (full map {full['median'] if full else '?'}), "
                     f"p90 {s['p90']}, dead {s['dead']:.0%}, stuck {s['stuck']:.0%}")
    L += ["", "## B. Death causes (player bot)", ""]
    for diff in (1, 2):
        b = rep["B"].get(f"player_{diff}")
        if not b:
            continue
        L += [f"**{MODES[diff]}**", "", "| Depth | Deaths | " + " | ".join(CAUSES) + " |",
              "|---|---|" + "---|" * len(CAUSES)]
        for bd in ("1-2", "3-5", "6-9", "10+", "all"):
            c = b.get(bd, {})
            tot = sum(c.values())
            if not tot:
                continue
            L.append(f"| {bd} | {tot} | " + " | ".join(f"{c.get(x, 0) / tot:.0%}" for x in CAUSES) + " |")
        L.append("")
    L += ["## C. Hunter pressure", "",
          "| Bot | Mode | Floors | Hunter appeared | Share of deaths | Turns/floor median | p90 | Timer (median) | Floors at timer |",
          "|---|---|---|---|---|---|---|---|---|"]
    for k, h in rep["C"].items():
        bot, diff = k.rsplit("_", 1)
        L.append(f"| {bot} | {MODES[int(diff)]} | {h['floors']} | {h['spawn_rate']:.1%} | {h['death_share']:.0%} | "
                 f"{h['turns_median']} | {h['turns_p90']} | {h['timer']} | {h['over_timer']:.1%} |")
    if rep["D"]:
        L += ["", "## D. Upgrade value (player bot, 1x, start with the upgrade)", "",
              "| Upgrade | Runs | Median | Mean | Delta vs none | 95% CI |", "|---|---|---|---|---|---|"]
        for u, d in sorted(rep["D"].items(), key=lambda kv: -kv[1]["mean"]):
            L.append(f"| {u} | {d['runs']} | {d['median']} | {d['mean']} | {d['delta_mean']:+} | ±{d['ci95']} |")
    L += ["", "## E. Floor modifiers (player bot)", ""]
    for diff in (1, 2):
        e = rep["E"].get(f"player_{diff}")
        if not e:
            continue
        L += [f"**{MODES[diff]}**", "", "| Modifier | Floors | Death rate | Stuck rate | Turns | HP lost |",
              "|---|---|---|---|---|---|"]
        for m, s in sorted(e.items()):
            L.append(f"| {m} | {s['floors']} | {s['death_rate']:.1%} | {s['stuck_rate']:.1%} | {s['turns']} | {s['hp_lost']} |")
        L.append("")
    if rep["F"]:
        L += ["## F. Floor generation", "", "| Depth | Floors | Stairs unreachable | "
              "Items unreachable | Mean path | Max path | Soft blocks on path | Enemies 1x | Enemies 2x |",
              "|---|---|---|---|---|---|---|---|---|"]
        for r in rep["F"]:
            L.append(f"| {r['depth']} | {r['floors']} | {r['stairs_unreachable']} | "
                     f"{r['items_unreachable']} | {r['mean_path']} | {r['max_path']} | {r['mean_soft_on_path']} | "
                     f"{r['mean_enemies_1x']} | {r['mean_enemies_2x']} |")
    if rep["G"]:
        L += ["", "## G. Worst seeds (player bot died on floor 1-2)", "",
              "| Seed | Mode | Depth | Turns | Killed by |", "|---|---|---|---|---|"]
        for g in rep["G"]:
            L.append(f"| {g['seed_hex']} | {g['mode']} | {g['depth']} | {g['turns']} | {g['died_by']} |")
    open(os.path.join(OUT, "report.md"), "w").write("\n".join(L) + "\n")
    print("\n".join(L))


if __name__ == "__main__":
    main()
