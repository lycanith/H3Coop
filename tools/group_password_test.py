"""group_password.py on a made-up folder with made-up words: python tools/group_password_test.py. The real one isn't touched."""
import contextlib, io, msvcrt, os, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import group_password as g

GOOD, bad = "made-up-word-for-tests-0123", 0
with tempfile.TemporaryDirectory() as t:
    os.environ["LOCALAPPDATA"] = t
    d = os.path.join(t, "Venture", "data", "users", "0", g.PKG, "external-data", "files")
    os.makedirs(d)
    path = os.path.join(d, "h3coop-group.txt")

    def check(name, keys, copied, want):  # want: what's in the file afterwards (it holds "old" before)
        global bad
        with open(path, "w") as f:
            f.write("old")
        feed, out = iter(keys + "\r"), io.StringIO()
        msvcrt.getwch, msvcrt.putwch, g.clipboard = lambda: next(feed), lambda c: None, lambda: copied
        with contextlib.redirect_stdout(out):
            g.main()
        got = open(path).read() if os.path.exists(path) else None
        ok = got == want and GOOD not in out.getvalue()
        bad += not ok
        print("ok   " if ok else "WRONG", name)

    check("Ctrl+V", "\x16", GOOD, GOOD + "\n")
    check("Ctrl+V, copied with a line end", "\x16", GOOD + "\r\n", GOOD + "\n")
    check("Ctrl+V pressed twice", "\x16\x16", GOOD, GOOD + "\n")
    check("typed, or a right click", GOOD, "something else", GOOD + "\n")
    check("Ctrl+V with nothing copied: the old one stays", "\x16", "", "old")
    check("Ctrl+V with something too short: the old one stays", "\x16", "short", "old")
    check("nothing and Enter: taken out", "", GOOD, None)
print("ALL OK" if not bad else f"{bad} WRONG")
sys.exit(bool(bad))
