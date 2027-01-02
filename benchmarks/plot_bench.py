#!/usr/bin/env python3
"""Relative benchmark charts from Google Benchmark JSON files.

    python plot_bench.py                  # reads ./output/*.json, writes ./plots/
    python plot_bench.py --ref ankerl_v5 --ref-name "unordered_dense 5.5.0"

Conventions (new baselines need no script changes if they follow them):
  * a map is named after its executable: bench_<name>
  * benchmarks are BM_<Experiment><MapAliasU64 | MapAliasStr>/<N>
  * the memory experiment reports a counter called peak_bytes
  * SetItemsProcessed(iterations * ops) gives ns/op (build + destroy works without it)
"""
import argparse
import json
import re
import sys
from pathlib import Path
from statistics import geometric_mean, median

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Patch

NAME_RE = re.compile(r"^BM_(\w+?)<(\w+?)(U64|Str)>/(\d+)")
NS = {"ns": 1.0, "us": 1e3, "ms": 1e6, "s": 1e9}
PANELS = ["build + destroy", "find, 50% hits", "churn", "iterate", "peak memory"]
COLORS = {"flat": "#5b7fc9", "dense": "#62a380", "node": "#a9589d"}
REF_COLOR = "#47916b"
CLIP = 10.0  # ratios past this are drawn as torn bars


def panel_of(experiment):
    e = experiment.lower().replace("_", "")
    for needle, panel in [("build", PANELS[0]), ("find", PANELS[1]), ("churn", PANELS[2]),
                          ("iter", PANELS[3]), ("mem", PANELS[4])]:
        if needle in e:
            return panel
    return experiment


def family(label):
    low = label.lower()
    if "node" in low or low.startswith("std"):
        return "node"
    if any(s in low for s in ("ankerl", "unordered_dense", "emhash8", "f14vector")):
        return "dense"
    return "flat"


def load(folder):
    """Return two {(key type, label, panel, N): median} dicts: raw value and per-op."""
    docs = []
    for path in sorted(folder.glob("*.json")):
        try:
            doc = json.loads(path.read_text())
            docs.append((doc["context"]["date"], path, doc))
        except (json.JSONDecodeError, KeyError) as err:
            print(f"warning: skipping {path}: {err}", file=sys.stderr)

    cells, source, aliases = {}, {}, {}
    for _, path, doc in sorted(docs, key=lambda d: d[0]):  # newest run wins
        exe = Path(doc["context"]["executable"]).name.removeprefix("bench_")
        samples = {}
        for b in doc["benchmarks"]:
            if b.get("run_type") != "iteration" or b.get("error_occurred"):
                continue
            m = NAME_RE.match(b["name"])
            if not m:
                print(f"warning: unrecognised name {b['name']!r}", file=sys.stderr)
                continue
            experiment, alias, key, n = m.groups()
            panel = panel_of(experiment)
            if panel == "peak memory":
                if "peak_bytes" not in b:
                    print(f"warning: {b['name']} has no peak_bytes counter", file=sys.stderr)
                    continue
                value = b["peak_bytes"]
            else:
                value = b["real_time"] * NS[b["time_unit"]]
            if panel == "peak memory":
                per_op = value / int(n)  # bytes per entry
            elif b.get("items_per_second"):
                per_op = 1e9 / b["items_per_second"]
            else:
                per_op = value / int(n) if panel == PANELS[0] else None
            aliases.setdefault(exe, set()).add(alias)
            samples.setdefault((key, exe, alias, panel, int(n)), []).append((value, per_op))

        for cell, values in samples.items():
            if cell in cells:
                print(f"warning: {path.name} replaces older {source[cell]} for {cell}", file=sys.stderr)
            raw, ops = zip(*values)
            cells[cell] = (median(raw), None if None in ops else median(ops))
            source[cell] = path.name

    named = {
        (key, exe if len(aliases[exe]) == 1 else f"{exe} {alias}", panel, n): v
        for (key, exe, alias, panel, n), v in cells.items()
    }
    return ({c: v[0] for c, v in named.items()},
            {c: v[1] for c, v in named.items() if v[1] is not None})


def print_table(per_op, key):
    """ns per op (bytes per entry for memory), geomean over sizes."""
    groups = {}
    for (k, label, panel, _), v in per_op.items():
        if k == key:
            groups.setdefault((panel, label), []).append(v)
    if not groups:
        return
    print(f"\n{key}: geomean over sizes")
    for (panel, label), values in sorted(groups.items()):
        unit = "bytes/entry" if panel == "peak memory" else "ns/op"
        print(f"  {panel:<18}{label:<24}{geometric_mean(values):10.2f} {unit}")


def ratios(data, key, ref):
    """{label: {panel: geomean over N of (value / reference value)}}"""
    per_size = {}
    for (k, label, panel, n), v in data.items():
        if k == key and (k, ref, panel, n) in data:
            per_size.setdefault(label, {}).setdefault(panel, []).append(v / data[k, ref, panel, n])

    table = {}
    for label, panels in per_size.items():
        for panel, values in panels.items():
            expected = sum(1 for (k, l, p, _) in data if (k, l, p) == (key, ref, panel))
            if len(values) != expected:
                print(f"warning: {key} {label} {panel}: {len(values)} of {expected} sizes", file=sys.stderr)
            table.setdefault(label, {})[panel] = geometric_mean(values)
    return table


def plot(table, key, ref, ref_name, out):
    found = {p for row in table.values() for p in row}
    panels = [p for p in PANELS if p in found] + sorted(found - set(PANELS))
    # The summary column is only meaningful for maps that ran every panel.
    overall = {l: geometric_mean(r.values()) if len(r) == len(panels) else None
               for l, r in table.items()}
    labels = sorted(table, key=lambda l: (overall[l] is None, overall[l] or 0, l != ref, l))

    fig, axes = plt.subplots(
        1, len(panels), sharey=True, squeeze=False,
        figsize=(3.5 + 2.8 * len(panels), 2.0 + 0.38 * len(labels)))
    axes = axes[0]
    y = range(len(labels))

    for ax, panel in zip(axes, panels):
        values = [table[l].get(panel) for l in labels]
        top = max(v for v in values if v is not None)
        limit = CLIP if top > CLIP else max(top, 1.0) * 1.25
        for i, (label, v) in enumerate(zip(labels, values)):
            if v is None:
                ax.text(0.02 * limit, i, "n/a", va="center", fontsize=8, color="gray")
                continue
            width = min(v, limit)
            ax.barh(i, width, height=0.7,
                    color=REF_COLOR if label == ref else COLORS[family(label)])
            if v > limit:  # torn end
                ax.plot([width, width * 0.96, width, width * 0.96, width],
                        [i - 0.35, i - 0.175, i, i + 0.175, i + 0.35], color="white", lw=1.5)
            ax.text(width + 0.02 * limit, i, f"{v:.2f}", va="center", fontsize=9)
        ax.axvline(1.0, color="#333", ls="--", lw=1)
        ax.set_xlim(0, limit * 1.18)
        ax.set_title(panel, loc="left", fontsize=11, fontweight="bold")
        ax.xaxis.tick_top()
        ax.tick_params(axis="y", length=0)
        ax.grid(axis="x", alpha=0.3)
        ax.set_axisbelow(True)
        for side in ("top", "right", "bottom"):
            ax.spines[side].set_visible(False)

    names = []
    for label in labels:
        shown = ref_name if label == ref else label
        score = "–" if overall[label] is None else f"{overall[label]:.2f}"
        names.append(f"{shown}   {score}")
    axes[0].set_yticks(list(y), names)
    axes[0].set_ylim(len(labels) - 0.4, -0.6)
    for tick, label in zip(axes[0].get_yticklabels(), labels):
        if label == ref:
            tick.set_fontweight("bold")

    keys = "uint64_t" if key == "U64" else "std::string"
    height = fig.get_figheight()
    fig.suptitle(
        f"relative to {ref_name}, {keys} keys\n"
        f"geomean over sizes; lower is better; number beside each name is the geomean of "
        f"{len(panels)} panel(s)", fontsize=10, x=0.01, ha="left")
    fig.legend(handles=[Patch(color=c, label=f) for f, c in COLORS.items()],
               loc="lower left", ncols=3, frameon=False, fontsize=9)
    fig.tight_layout(rect=(0, 0.35 / height, 1, 1 - 0.3 / height))
    fig.savefig(out, dpi=200)
    plt.close(fig)
    print(f"wrote {out}")


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--input", type=Path, default=Path("output"))
    ap.add_argument("--out", type=Path, default=Path("plots"))
    ap.add_argument("--ref", default="ankerl_v5", help="prefix of the reference map's name")
    ap.add_argument("--ref-name", default="unordered_dense 5.5.0")
    args = ap.parse_args()

    data, per_op = load(args.input)
    if not data:
        sys.exit(f"no usable results in {args.input}/")
    args.out.mkdir(parents=True, exist_ok=True)

    for key in ("U64", "Str"):
        labels = sorted({l for (k, l, _, _) in data if k == key})
        if not labels:
            continue
        refs = [args.ref] if args.ref in labels else [l for l in labels if l.startswith(args.ref)]
        if len(refs) != 1:
            sys.exit(f"--ref {args.ref!r} must match exactly one of: {', '.join(labels)}")
        print_table(per_op, key)
        plot(ratios(data, key, refs[0]), key, refs[0], args.ref_name, args.out / f"bench_{key.lower()}.png")


if __name__ == "__main__":
    main()
