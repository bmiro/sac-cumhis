#!/usr/bin/env python3

# make-tables: turn the sweep CSVs of the paper into LaTeX tabular
# bodies, so no number is ever transcribed by hand. The CSVs are the
# ones cumhis-sweep wrote (label,size,distribution,bins,threads,
# effective,tag,ms); the output goes next to them as table-*.tex and
# paper.tex inputs them.
#
#     python3 make-tables.py

import csv
import pathlib

HERE = pathlib.Path(__file__).resolve().parent


def read(name):
    with open(HERE / "data" / name) as f:
        return list(csv.DictReader(f))


def fmt(ms):
    return f"{float(ms):.2f}"


def matrix(rows, row_key, col_key, row_values, col_values, caption):
    """ Pivot: rows x cols of ms, with the effective thread limit in
    parentheses when it differs from the requested one (auto rows). """
    out = []
    out.append(r"\begin{tabular}{l" + "r" * len(col_values) + "}")
    out.append(r"\toprule")
    out.append(caption + " & " + " & ".join(str(c) for c in col_values)
               + r" \\")
    for rv in row_values:
        cells = []
        for cv in col_values:
            for r in rows:
                if str(r[row_key]) == str(rv) and str(r[col_key]) == str(cv):
                    cell = fmt(r["ms"])
                    if r["threads"] == "auto" and str(r["effective"]) != str(cv):
                        cell += " (" + str(r["effective"]) + ")"
                    cells.append(cell)
                    break
            else:
                cells.append("--")
        out.append(str(rv) + " & " + " & ".join(cells) + r" \\")
    out.append(r"\bottomrule")
    out.append(r"\end{tabular}")
    return "\n".join(out) + "\n"


def crossover(rows, label):
    out = []
    out.append(r"\begin{tabular}{rrr}")
    out.append(r"\toprule")
    out.append(r"numbers & sequential (1 thread) & parallel (4 workers) \\")
    out.append(r"\midrule")
    seq = {int(r["size"]): r for r in rows if r["tag"] == "sequential"}
    par = {int(r["size"]): r for r in rows if r["tag"] == "parallel"}
    for size in sorted(seq):
        out.append(f"{size:,} & {fmt(seq[size]['ms'])} & "
                   f"{fmt(par[size]['ms'])} \\\\")
    out.append(r"\bottomrule")
    out.append(r"\end{tabular}")
    return "\n".join(out) + "\n"


def rule(rows_laptop, rows_epyc):
    out = []
    out.append(r"\begin{tabular}{rrrrrr}")
    out.append(r"\toprule")
    out.append(r" & \multicolumn{2}{c}{laptop} & "
               r"\multicolumn{2}{c}{EPYC server} \\")
    out.append(r"\cmidrule(lr){2-3}\cmidrule(lr){4-5}")
    out.append(r"numbers & path & ms & path & ms \\")
    out.append(r"\midrule")
    lap = {int(r["size"]): r for r in rows_laptop}
    epy = {int(r["size"]): r for r in rows_epyc}
    for size in sorted(lap):
        l, e = lap[size], epy[size]
        out.append(f"{size:,} & {l['tag']} & {fmt(l['ms'])} & "
                   f"{e['tag']} & {fmt(e['ms'])} \\\\")
    out.append(r"\bottomrule")
    out.append(r"\end{tabular}")
    return "\n".join(out) + "\n"


def fig(name, rows, xcol, ycol):
    """ Plot-ready data file: header + one x/y pair per row. """
    with open(HERE / "data" / name, "w") as f:
        f.write(f"{xcol} {ycol}\n")
        for r in rows:
            f.write(f"{r[xcol]} {fmt(r[ycol])}\n")


def pick(rows, **want):
    out = rows
    for k, v in want.items():
        if v == "!auto":
            out = [r for r in out if r[k] != "auto"]
        else:
            out = [r for r in out if str(r[k]) == str(v)]
    return out


dist = read("laptop-distribution.csv")
cross_l = read("laptop-crossover.csv")
cross_e = read("epyc-crossover.csv")
m10 = read("epyc-10M.csv")
m100 = read("epyc-100M.csv")

(HERE / "data" / "table-laptop-uniform.tex").write_text(
    matrix([r for r in dist if r["distribution"] == "uniform"],
           "bins", "threads", [4, 8, 16, 64, 192, 1024],
           ["1", "2", "4", "8", "auto"],
           r"\textbf{bins} / \textbf{threads}"))
(HERE / "data" / "table-laptop-skewed.tex").write_text(
    matrix([r for r in dist if r["distribution"] == "skewed-90"],
           "bins", "threads", [4, 8, 16, 64, 192, 1024],
           ["1", "2", "4", "8", "auto"],
           r"\textbf{bins} / \textbf{threads}"))
(HERE / "data" / "table-laptop-crossover.tex").write_text(crossover(cross_l, "l"))
(HERE / "data" / "table-epyc-crossover.tex").write_text(crossover(cross_e, "e"))
(HERE / "data" / "table-epyc-10M.tex").write_text(
    matrix(m10, "bins", "threads", [4, 8, 16, 64, 192, 1024],
           ["1", "2", "4", "8", "16", "32", "64", "96", "192", "384", "auto"],
           r"\textbf{bins} / \textbf{threads}"))
(HERE / "data" / "table-epyc-100M.tex").write_text(
    matrix(m100, "bins", "threads", [4, 192],
           ["1", "16", "64", "192"],
           r"\textbf{bins} / \textbf{threads}"))

rule_l = HERE / "data" / "laptop-rule.csv"
rule_e = HERE / "data" / "epyc-rule.csv"
if rule_l.exists() and rule_e.exists():
    (HERE / "data" / "table-rule.tex").write_text(
        rule(read("laptop-rule.csv"), read("epyc-rule.csv")))
    print("tables written (rule included)")
else:
    print("tables written (rule table pending)")

# Plot-ready data files, one per figure series.
for d in ("uniform", "skewed-90"):
    fig(f"fig-distribution-{d}.dat",
        pick(dist, size=10000000, bins=4, distribution=d, threads="!auto"),
        "effective", "ms")
(HERE / "data" / "table-distribution-slice.tex").write_text(
    matrix(pick(dist, size=10000000, bins=4, threads="!auto"),
           "distribution", "threads", ["uniform", "skewed-90"],
           ["1", "2", "4", "8"],
           r"\textbf{distribution} / \textbf{threads}"))
for t, tag in (("1", "seq"), ("4", "t4"), ("8", "t8")):
    fig(f"fig-gran-laptop-{tag}.dat",
        pick(dist, size=10000000, distribution="uniform", threads=t),
        "bins", "ms")
for t, tag in (("1", "seq"), ("32", "t32"), ("192", "t192")):
    fig(f"fig-gran-epyc-{tag}.dat",
        pick(m10, size=10000000, threads=t), "bins", "ms")
for src, tag in ((cross_l, "laptop"), (cross_e, "epyc")):
    for t, tag2 in (("sequential", "seq"), ("parallel", "par")):
        fig(f"fig-cross-{tag}-{tag2}.dat",
            [r for r in src if r["tag"] == t], "size", "ms")
for b in (4, 64, 192):
    fig(f"fig-scaling-b{b}.dat",
        pick(m10, size=10000000, bins=b, threads="!auto"), "threads", "ms")
print("figure data written")
