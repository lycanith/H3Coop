"""venture.py [old]: does what the mod connects with work inside Venture? Without the game, without a headset, 30 s.

Builds source/test/venture_probe.c with libjuice as the mod has it and lets Venture's own runtime run it
(--run-guest-test). Before every release that touches the connection. `old`: libjuice without the mod's changes for
Venture (juice_venture.h), which has to fail. Changes nothing in Venture and doesn't touch the installed game. Prints no address.
"""
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

def wsl(p):
    p = Path(p).resolve()
    return f"/mnt/{p.drive[0].lower()}{p.as_posix()[2:]}"

def main():
    run = Path(os.environ["LOCALAPPDATA"]) / "Programs/Venture/venture-runtime.exe"
    if not run.exists():
        print("Venture isn't installed where it usually is; nothing tested")
        return 1
    with tempfile.TemporaryDirectory() as d:
        so, log = Path(d) / "probe.so", Path(d) / "probe.log"
        old = "PROBE_OLD=1 " if sys.argv[1:] == ["old"] else ""
        b = subprocess.run(["wsl", "bash", "-c", f"{old}bash '{wsl(ROOT / 'source/scripts/venture.sh')}' '{wsl(so)}'"], capture_output=True, text=True)
        if b.returncode or not so.exists():
            print("not built:\n" + (b.stdout + b.stderr)[-1500:])
            return 1
        try:
            subprocess.run([str(run), "--run-guest-test", str(so), "--test-dir", d, "--log", str(log)], capture_output=True, timeout=90)
        except subprocess.TimeoutExpired:
            print("Venture's runtime didn't end after 90 s")
        text = log.read_text("utf-8", "replace") if log.exists() else ""
        lines = re.findall(r"\[PROBE\] (.*)", text)
        print("\n".join(lines) or "nothing came back from Venture's runtime")
        return 0 if any(x.startswith("all right") for x in lines) else 1

if __name__ == "__main__":
    sys.exit(main())
