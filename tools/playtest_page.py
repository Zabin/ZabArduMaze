#!/usr/bin/env python3
"""Write the playtest dashboard page, docs/playtest/, from a Monte Carlo batch.

Usage (from the repository root, after tools/mc_run.sh):
    python3 tools/playtest_page.py build/mc

Needs matplotlib. Writes docs/playtest/README.md (the dashboard: key numbers
and charts), docs/playtest/report.md (the full tables, copied from
build/mc/report.md) and the charts beside them.
"""
import json
import os
import shutil
import subprocess
import sys
from datetime import date

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MC = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "build", "mc")
OUT = os.path.join(ROOT, "docs", "playtest")
MODES = {"0": "FREE", "1": "1X", "2": "2X"}
COLORS = {"runner 1": "#8fb3d9", "player 1": "#2f6db5", "runner 2": "#f0b27a", "player 2": "#c0392b"}
CAUSE_LABEL = {"own_bomb": "own bomb", "enemy_bomb": "enemy bomb"}


def n(v):
    """Whole numbers without a trailing .0."""
    return int(v) if isinstance(v, float) and v.is_integer() else v


def main():
    rep = json.load(open(os.path.join(MC, "report.json")))
    os.makedirs(OUT, exist_ok=True)
    shutil.copy(os.path.join(MC, "report.md"), os.path.join(OUT, "report.md"))
    commit = subprocess.run(["git", "-C", ROOT, "rev-parse", "--short", "HEAD"],
                            capture_output=True, text=True).stdout.strip()
    plt.rcParams.update({"font.size": 10, "axes.spines.top": False, "axes.spines.right": False})
    A = rep["A"]

    # 1. Survival curve per bot and mode (enemies on).
    fig, ax = plt.subplots(figsize=(7.5, 3.6))
    for key in ("runner_1", "player_1", "runner_2", "player_2"):
        s = A.get(key)
        if not s:
            continue
        bot, diff = key.rsplit("_", 1)
        ys = [100 * v for v in s["survival"][:30]]
        ax.step(range(1, len(ys) + 1), ys, where="post", lw=2, color=COLORS[f"{bot} {diff}"],
                label=f"{bot} bot, {MODES[diff]} (median depth {n(s['median'])})")
    ax.xaxis.set_major_locator(plt.MaxNLocator(integer=True))
    ax.set_xlabel("Depth (floor)")
    ax.set_ylabel("Runs still going (%)")
    ax.set_ylim(0, 102)
    ax.set_xlim(1, None)
    ax.set_title("How deep runs get")
    ax.legend(frameon=False, fontsize=9)
    fig.tight_layout()
    fig.savefig(os.path.join(OUT, "survival.png"), dpi=110)
    plt.close(fig)

    # 2. Death causes by depth band, player bot at 1X.
    bands = rep["B"].get("player_1", {})
    order = [b for b in ("1-2", "3-5", "6-9", "10+") if b in bands]
    causes = sorted({c for b in order for c in bands[b]})
    fig, ax = plt.subplots(figsize=(7.5, 3.4))
    left = [0.0] * len(order)
    palette = plt.get_cmap("tab10")
    for i, c in enumerate(causes):
        vals = []
        for b in order:
            tot = sum(bands[b].values()) or 1
            vals.append(100 * bands[b].get(c, 0) / tot)
        ax.barh(order, vals, left=left, label=CAUSE_LABEL.get(c, c), color=palette(i % 10))
        left = [a + v for a, v in zip(left, vals)]
    ax.invert_yaxis()
    ax.set_xlabel("Share of deaths (%)")
    ax.set_ylabel("Depth")
    ax.set_title("What kills the player bot at 1X, by depth")
    ax.legend(frameon=False, fontsize=8, ncol=4, loc="upper center", bbox_to_anchor=(0.5, -0.25))
    fig.tight_layout()
    fig.savefig(os.path.join(OUT, "deaths.png"), dpi=110)
    plt.close(fig)

    # 3. Upgrades as a starting upgrade: depth gained.
    up = sorted(rep["D"].items(), key=lambda kv: -kv[1]["delta_mean"])
    up = [(u, d) for u, d in up if u != "none"]
    fig, ax = plt.subplots(figsize=(7.5, 3.4))
    ax.barh([u for u, _ in up], [d["delta_mean"] for _, d in up], color="#2f6db5", zorder=2,
            xerr=[d.get("ci95", 0) for _, d in up], error_kw={"ecolor": "#888", "capsize": 2})
    ax.axvline(0, color="#444", lw=0.8)
    ax.invert_yaxis()
    ax.set_xlabel("Mean depth gained against no upgrade (player bot, 1X)")
    ax.set_title("What each upgrade is worth at the start of a run")
    fig.tight_layout()
    fig.savefig(os.path.join(OUT, "upgrades.png"), dpi=110)
    plt.close(fig)

    runs = A.get("player_1", {}).get("runs", 0)
    L = ["# ZabArduMaze: playtest dashboard", ""]
    L.append(f"Monte Carlo bots on commit `{commit}`, {date.today().isoformat()}, {runs:,} runs per bot and mode. "
             "Made by `tools/mc_run.sh` then `tools/playtest_page.py build/mc`. Every table is in "
             "[report.md](report.md); what the numbers mean, and the changes made because of them, are in "
             "[../PLAYTEST.md](../PLAYTEST.md). The bots never kick and, unless fog is on, see the whole map, so "
             "use the numbers to compare versions of the game, not to predict how a person will do.")
    L.append("")
    L.append("## At a glance")
    L.append("")
    L.append("| Bot | Mode | Depth: median (p90) | Best | Died | Stuck |")
    L.append("|---|---|---|---|---|---|")
    for key in ("runner_0", "player_0", "runner_1", "player_1", "runner_2", "player_2"):
        s = A.get(key)
        if s:
            bot, diff = key.rsplit("_", 1)
            L.append(f"| {bot} | {MODES[diff]} | **{n(s['median'])}** ({n(s['p90'])}) | {n(s['max'])} | "
                     f"{s['dead']:.1%} | {s['stuck']:.2%} |")
    for diff, s in sorted(rep.get("fog", {}).items()):
        L.append(f"| player, fog of war | {MODES[diff]} | **{n(s['median'])}** ({n(s['p90'])}) | {n(s['max'])} | "
                 f"{s['dead']:.1%} | {s['stuck']:.2%} |")
    L.append("")
    if rep.get("targets"):
        L.append("| Design target | Result | |")
        L.append("|---|---|---|")
        for t in rep["targets"]:
            L.append(f"| {t['name']} | {t['value']} | {'met' if t['ok'] else 'missed'} |")
        L.append("")
    L.append("The bots stop at depth 60, so a FREE run that reaches 60 was still going.")
    L.append("")
    L.append("## How deep runs get")
    L.append("")
    L.append("![Share of runs still going at each depth](survival.png)")
    L.append("")
    L.append("## What kills you")
    L.append("")
    L.append("![Causes of death by depth, player bot at 1X](deaths.png)")
    L.append("")
    C = rep.get("C", {})
    if C:
        L.append("## The hunter")
        L.append("")
        L.append("| Bot | Mode | Floors where it came | Share of deaths | Turns on a floor: median (p90) |")
        L.append("|---|---|---|---|---|")
        for key in ("player_1", "player_2"):
            h = C.get(key)
            if h:
                L.append(f"| player | {MODES[key[-1]]} | {h['spawn_rate']:.0%} | {h['death_share']:.0%} | "
                         f"{h['turns_median']} ({h['turns_p90']}) |")
        L.append("")
    L.append("## Upgrades")
    L.append("")
    L.append("![Depth gained by each starting upgrade](upgrades.png)")
    L.append("")
    L.append("Kick and Torch measure flat because the bot never kicks and sees the whole map.")
    L.append("")
    F = rep.get("F", [])
    if F:
        floors = sum(r["floors"] for r in F)
        bad = sum(r["stairs_unreachable"] for r in F)
        L.append("## Floor generation")
        L.append("")
        L.append(f"{floors:,} generated floors checked; {bad} with the stairs out of reach.")
        L.append("")
    open(os.path.join(OUT, "README.md"), "w").write("\n".join(L))
    print("wrote", os.path.relpath(OUT, ROOT))


if __name__ == "__main__":
    main()
