#!/usr/bin/env python3
"""ran.py [folder with the suites' logs]: which checks in the tests never ran.

A check whose time comes after its simulated game has ended, or whose number another one uses, says
nothing at all, and the suite is green. That hid broken checks three times (59, 61). This reads every
check(...) in source/test and looks for its text in the logs one.sh leaves in ~/h3coop-out.
allin.sh runs it at its end. Exit code 1 if some never ran."""
import glob, os, re, sys

TEST = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "test")
LOGS = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.environ.get("OUT") or os.path.expanduser("~/h3coop-out"))
LIT = re.compile(r'"((?:[^"\\]|\\.)*)"')

def call_end(s, i):
    """s[i] is just after the opening bracket: where the call closes, and where its last argument starts."""
    depth, last, n = 1, i, len(s)
    while i < n:
        c = s[i]
        if c in "\"'":
            q = c
            i += 1
            while i < n and s[i] != q:
                i += 2 if s[i] == "\\" else 1
        elif s.startswith("//", i):
            i = s.find("\n", i)
        elif c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
            if not depth:
                return i, last
        elif c == "," and depth == 1:
            last = i + 1
        i += 1
    return n, last

def checks():
    for path in sorted(glob.glob(os.path.join(TEST, "*.cpp")) + glob.glob(os.path.join(TEST, "*.inc"))):
        s = open(path, encoding="utf-8", errors="replace").read()
        for m in re.finditer(r"\b[cC]heck\(", s):
            line_start = s.rfind("\n", 0, m.start()) + 1
            if re.match(r"\s*(static\s+)?void\s|\s*//", s[line_start:m.start() + 1]):
                continue
            end, last = call_end(s, m.end())
            # written to run only with a switch, or only to report a failure
            line = s[line_start:s.find("\n", end)]
            if re.match(r"\s*false\s*,", s[m.end():]) or "ran.py:" in line:
                continue
            arg = re.sub(r'"\s*\n?\s*"', "", s[last:end])  # ("a" "b" is one text)
            for t in LIT.findall(arg):  # (host ? "this" : "that": each has to be seen)
                t = t.replace('\\"', '"').replace("\\\\", "\\")
                if len(t) > 7 and "%" not in t and not re.search(r"_OFF\b|: off until", t):
                    yield os.path.basename(path), s.count("\n", 0, m.start()) + 1, t

def main():
    logs = glob.glob(os.path.join(LOGS, "*.log"))
    if not logs:
        print(f"ran.py: no logs in {LOGS}: run the suites first")
        return 2
    said = "\n".join(open(p, encoding="utf-8", errors="replace").read() for p in logs)
    # what was printed as a check, in every shape the suites use
    seen = set()
    for l in said.splitlines():
        m = re.match(r"\s*(?:FAIL )?(.*?)\s*(?:OK|FAIL|WRONG)?\s*$", l)
        seen.add(m.group(1).strip())
        seen.add(re.sub(r"^\d+: ", "", m.group(1).strip()))  # (the number printed before it: stand_test)
        seen.add(re.sub(r"^(host|friend): ", "", m.group(1).strip()))  # (said by both: test/sosigs.inc)
    every = list(checks())
    never = [c for c in every if c[2].strip() not in seen]
    print(f"checks in the tests: {len(every)}, never ran: {len(never)}")
    for f, n, t in never:
        print(f"  {f}:{n}  {t[:150]}")
    return 1 if never else 0

if __name__ == "__main__":
    sys.exit(main())
