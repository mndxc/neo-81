#!/usr/bin/env python3
"""Mutation testing for the host tests: plant one small bug at a time, rebuild, run ctest.

A bug that no test catches ("survived") points at a missing check. Results and how to
read them: docs/TESTING.md "Mutation testing".

    scripts/mutate.py WORKDIR [PER_FILE=8] [SEED=1] [ONLY=name,name]

WORKDIR gets a copy of the committed tree (git archive HEAD, so commit first), a host-test
build and results.jsonl, one line per mutant. The working tree is never touched. A run
of 8 per file is about 500 mutants and takes about an hour. Rerunning with the same
WORKDIR skips mutants already in results.jsonl.
"""
import json, os, random, re, subprocess, sys

if len(sys.argv) < 2:
    sys.exit(__doc__)
ROOT = os.path.abspath(sys.argv[1])
SRC = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.join(ROOT, "repo")
BUILD = os.path.join(ROOT, "b")
OUT = os.path.join(ROOT, "results.jsonl")
PER_FILE = int(sys.argv[2]) if len(sys.argv) > 2 else 8
SEED = int(sys.argv[3]) if len(sys.argv) > 3 else 1
ONLY = sys.argv[4].split(",") if len(sys.argv) > 4 else None

if not os.path.isdir(REPO):
    os.makedirs(REPO)
    subprocess.run(f"git -C '{SRC}' archive HEAD | tar -x -C '{REPO}'", shell=True, check=True)
if not os.path.isdir(BUILD):
    subprocess.run(["cmake", "-G", "Ninja", "-S", os.path.join(REPO, "App/Tests"), "-B", BUILD],
                   check=True, capture_output=True)
    subprocess.run(["cmake", "--build", BUILD], check=True)

FILES = sorted(
    [f"App/Src/{f}" for f in os.listdir(os.path.join(REPO, "App/Src"))
     if f.endswith(".c") and f not in ("app_init.c", "platform_h743.c")]
    + ["App/HW/Board/rev_policy.c", "App/HW/Display/lcd_logic.c", "App/HW/Display/backlight_seq.c",
       "App/HW/Storage/qspi_logic.c", "App/HW/Storage/flash_store.c", "App/HW/Power/charger_logic.c",
       "App/HW/Power/bq25895_regs.c", "App/HW/Power/i2c_timing.c", "App/HW/Power/pi_logic.c",
       "App/HW/Power/thermal_logic.c", "App/HW/Power/power_logic.c", "App/HW/Usb/console.c",
       "App/HW/Keypad/keypad_logic.c", "App/HW/Keypad/keypad_map.c", "App/HW/Keypad/key_names.c"])
if ONLY:
    FILES = [f for f in FILES if any(o in f for o in ONLY)]

OPS = [
    ("<=", "<"), (">=", ">"), ("==", "!="), ("!=", "=="),
    ("&&", "||"), ("||", "&&"),
    ("<", "<="), (">", ">="),
    ("+", "-"), ("-", "+"), ("*", "/"),
    ("true", "false"), ("false", "true"),
]


def mask(line):
    """Blank out string/char literals and // comments so we don't mutate inside them."""
    out = list(line)
    i, n = 0, len(line)
    while i < n:
        c = line[i]
        if line.startswith("//", i):
            for j in range(i, n): out[j] = " "
            break
        if c in "\"'":
            q = c; j = i + 1
            while j < n and line[j] != q:
                j += 2 if line[j] == "\\" else 1
            for k in range(i, min(j + 1, n)): out[k] = " "
            i = j + 1; continue
        i += 1
    return "".join(out)


def candidates(path):
    lines = open(os.path.join(REPO, path)).read().split("\n")
    cands = []
    in_block = False
    for ln, raw in enumerate(lines):
        s = raw.strip()
        if in_block:
            if "*/" in s: in_block = False
            continue
        if s.startswith("/*") or s.startswith("*"):
            if "*/" not in s: in_block = s.startswith("/*")
            continue
        if s.startswith("#") or not s:
            continue
        m = re.sub(r"/\*.*?\*/", lambda x: " " * len(x.group()), mask(raw))
        if s.startswith("static const") or s.startswith("const ") or s.startswith("{") and s.endswith("},"):
            # tables: mutate numeric constants only
            pass
        for a, b in OPS:
            for mm in re.finditer(re.escape(a), m):
                p = mm.start()
                pre, post = m[p - 1:p] if p else "", m[p + len(a):p + len(a) + 1]
                if a in ("<", ">"):
                    if post in "<>=" or pre in "<>-=" : continue
                if a in ("<=", ">="):
                    if pre in "<>": continue
                if a in ("+", "-"):
                    if post in "+-=>" or pre in "+-": continue
                    if a == "-" and (post == ">" ): continue
                    # unary minus / plus: previous non-space is operator or (
                    prev = m[:p].rstrip()[-1:] if m[:p].strip() else ""
                    if prev in "(,=?:<>!&|*/+-[{" or prev == "" or m[:p].rstrip().endswith("return"): continue
                if a == "*":
                    if post in "=/" or pre in "/": continue
                    prev = m[:p].rstrip()[-1:] if m[:p].strip() else ""
                    if not (prev.isalnum() or prev in ")]_"): continue
                    if re.search(r"\b(int|char|void|double|float|bool|uint\w*|int\w*|\w+_t|const|struct \w+)\s*$", m[:p]): continue
                if a in ("true", "false"):
                    if not re.match(r"\b", m[p:]) or (p and m[p-1].isalnum()) or m[p+len(a):p+len(a)+1].isalnum(): continue
                cands.append((ln, p, a, b))
        for mm in re.finditer(r"(?<![\w.])(\d+)(?![\w.])", m):
            v = int(mm.group(1))
            cands.append((ln, mm.start(), mm.group(1), str(v + 1) if v != 1 else "2"))
        if re.match(r"^\s*[A-Za-z_][\w.\->\[\]]*\s*\(.*\)\s*;\s*$", m) and not s.startswith("return"):
            cands.append((ln, -1, "DELETE", ""))
        if re.match(r"^\s*(break|continue)\s*;", m):
            cands.append((ln, -1, "DELETE", ""))
    return lines, cands


def run(cmd, timeout):
    try:
        r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=timeout)
        return r.returncode, r.stdout + r.stderr
    except subprocess.TimeoutExpired:
        return -999, "TIMEOUT"


def main():
    rng = random.Random(SEED)
    done = set()
    if os.path.exists(OUT):
        for l in open(OUT):
            d = json.loads(l); done.add((d["file"], d["line"], d["col"], d["from"]))
    for path in FILES:
        lines, cands = candidates(path)
        rng.shuffle(cands)
        picked = cands[:PER_FILE]
        full = os.path.join(REPO, path)
        orig = "\n".join(lines)
        for ln, col, a, b in picked:
            if (path, ln + 1, col, a) in done: continue
            if a == "DELETE":
                new = lines[:ln] + ["/* MUTANT deleted */"] + lines[ln + 1:]
                desc = f"delete: {lines[ln].strip()}"
            else:
                L = lines[ln]
                new = lines[:ln] + [L[:col] + b + L[col + len(a):]] + lines[ln + 1:]
                desc = f"{a} -> {b}: {L.strip()}"
            open(full, "w").write("\n".join(new))
            try:
                rc, out = run(["cmake", "--build", BUILD], 300)
                if rc != 0:
                    status, killers = "compile_error", []
                else:
                    rc, out = run(["ctest", "--test-dir", BUILD, "-j12", "--timeout", "30"], 900)
                    killers = re.findall(r"\d+ - (\w+) \(", out)
                    status = "killed" if rc != 0 else "survived"
            finally:
                open(full, "w").write(orig)
            rec = dict(file=path, line=ln + 1, col=col, **{"from": a}, to=b, desc=desc[:200],
                       status=status, killers=killers)
            with open(OUT, "a") as f: f.write(json.dumps(rec) + "\n")
            print(status, path, ln + 1, desc[:100], flush=True)
    # restore the build, then summarise
    run(["cmake", "--build", BUILD], 300)
    recs = [json.loads(l) for l in open(OUT)]
    n = {s: sum(r["status"] == s for r in recs) for s in ("killed", "survived", "compile_error")}
    print(f"\n{n['killed']} caught, {n['survived']} survived, {n['compile_error']} did not compile: "
          f"{100 * n['killed'] / max(1, n['killed'] + n['survived']):.1f}% caught")


if __name__ == "__main__":
    main()
