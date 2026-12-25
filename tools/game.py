#!/usr/bin/env python3
"""Looks things up in the game's own compiled code. Read-only; needs your untouched game in clean/.
The first call takes a few seconds and keeps its results in tools/cache (never committed).

  bash tools/game.sh find WORD            classes whose name has WORD in it, and members that have it
  bash tools/game.sh class NAME[:WORD]    a class: typed fields with offsets, methods with size and number of
                                          direct callers (only members with WORD in them)
  bash tools/game.sh who Class.Method     which methods call it directly (not: virtual calls, delegates,
                                          Unity messages, runtime_invoke)
  bash tools/game.sh calls Class.Method   what it calls, in order: the quickest way to understand a method
  bash tools/game.sh dis Class.Method[#n] its machine code with call targets named (#n: the nth overload)

Names may leave out the namespace. Nested classes: Outer/Inner.
What a coroutine or async method does: Class/Method.MoveNext, e.g. TimeStormWeather/MainCoroutine.MoveNext.
Field offsets are for normal objects. In a struct's own listing they start at 0x10 (minus 0x10 inside another object).
"""
import signal, array, bisect, os, pickle, re, struct, subprocess, sys, zipfile
HERE = os.path.dirname(os.path.abspath(__file__))
APK = os.path.join(HERE, "..", "clean", "com.rustltd.h3vr2.apk")
B = os.path.join(HERE, "cache")
PK = os.path.join(B, "il2.pkl")

def unpack():
    os.makedirs(B, exist_ok=True)
    if not os.path.isfile(APK): sys.exit("No untouched game in clean/. Run setup-dev.bat (or setup.bat) first.")
    with zipfile.ZipFile(APK) as z:
        for n, f in (("lib/arm64-v8a/libil2cpp.so", "libil2cpp.so"), ("assets/bin/Data/Managed/Metadata/global-metadata.dat", "global-metadata.dat")):
            with z.open(n) as a, open(os.path.join(B, f), "wb") as b:
                while True:
                    d = a.read(1 << 24)
                    if not d: break
                    b.write(d)

def build():
    m = open(os.path.join(B, "global-metadata.dat"), "rb").read()
    S = [struct.unpack_from("<III", m, 8 + 12 * i) for i in range(31)]
    so = S[2][0]
    def s(i):
        e = m.index(b"\0", so + i); return m[so + i:e].decode("utf8", "replace")
    meth = list(struct.iter_unpack("<IHIIIHIHHHH", m[S[5][0]:S[5][0] + S[5][1]]))
    par = list(struct.iter_unpack("<III", m[S[10][0]:S[10][0] + S[10][1]]))
    fld = list(struct.iter_unpack("<III", m[S[11][0]:S[11][0] + S[11][1]]))
    td = list(struct.iter_unpack("<IIIIIHI8I8HII", m[S[19][0]:S[19][0] + S[19][1]]))
    img = list(struct.iter_unpack("<IIHIHIIIII", m[S[20][0]:S[20][0] + S[20][1]]))
    dfl = {struct.unpack_from("<I", m, S[7][0] + 12 * i)[0]: struct.unpack_from("<I", m, S[7][0] + 12 * i + 8)[0] for i in range(S[7][2])}
    e = open(os.path.join(B, "libil2cpp.so"), "rb").read()
    sh, (esz, cnt, stri) = struct.unpack_from("<Q", e, 0x28)[0], struct.unpack_from("<HHH", e, 0x3a)
    raw = [struct.unpack_from("<IIQQQQ", e, sh + esz * i) for i in range(cnt)]
    names = raw[stri][4]
    sec = {e[names + h[0]:e.index(b"\0", names + h[0])].decode(): (h[3], h[4], h[5]) for h in raw}  # address, file offset, size
    segs = sorted((v, o) for t, _, o, v in (struct.unpack_from("<IIQQ", e, 64 + 56 * i) for i in range(struct.unpack_from("<H", e, 0x38)[0])) if t == 1)
    starts = [v for v, _ in segs]
    def off(va): v, o = segs[bisect.bisect_right(starts, va) - 1]; return va - v + o
    ro0, ro1 = sec[".rodata"][0], sec[".rodata"][0] + sec[".rodata"][2]
    d0, d1 = sec[".data.rel.ro"][0], sec[".data.rel.ro"][0] + sec[".data.rel.ro"][2]
    rel = {}
    a = array.array("q"); a.frombytes(e[sec[".rela.dyn"][1]:sec[".rela.dyn"][1] + sec[".rela.dyn"][2]])
    for i in range(0, len(a), 3):
        if a[i + 1] == 1027: rel[a[i]] = a[i + 2]
    print("relocs", len(rel))
    byval = {}
    for k, v in rel.items():
        if ro0 <= v < ro1: byval.setdefault(v, []).append(k)
    u32 = lambda va: struct.unpack_from("<I", e, off(va))[0]
    u64 = lambda va: struct.unpack_from("<Q", e, off(va))[0]
    # code modules
    maddr = [0] * len(meth)
    for im in img:
        name = s(im[0]); t0, tc = im[2], im[3]
        pos = e.find(b"\0" + name.encode() + b"\0", ro0 - 1, ro1)
        mod = None
        while pos >= 0 and mod is None:
            for k in byval.get(pos + 1, []):
                if k + 16 in rel and 0 < u32(k + 8) < 200000: mod = k; break
            pos = e.find(b"\0" + name.encode() + b"\0", pos + 1, ro1)
        if mod is None: continue
        cnt, ptr = u32(mod + 8), rel[mod + 16]
        for t in range(t0, t0 + tc):
            ms, mc = td[t][8], td[t][15]
            for k in range(ms, ms + mc) if mc else ():
                rid = meth[k][6] & 0xffffff
                if 0 < rid <= cnt: maddr[k] = rel.get(ptr + 8 * (rid - 1), 0)
    print("methods with code", sum(1 for x in maddr if x))
    # metadata registration: ... typesCount, types, methodSpecsCount, methodSpecs, fieldOffsetsCount, fieldOffsets, sizesCount, sizes
    n = len(td); reg = None
    for va in range(d0, d1, 8):
        if u32(va) == n and u32(va + 16) == n and va + 8 in rel and va + 24 in rel: reg = va
    tcount, types, foffs = u32(reg - 32), rel[reg - 24], rel[reg + 8]
    print("types", tcount)
    prim = {1: "void", 2: "bool", 3: "char", 4: "i8", 5: "u8", 6: "i16", 7: "u16", 8: "i32", 9: "u32", 10: "i64", 11: "u64", 12: "float", 13: "double", 14: "string", 0x18: "IntPtr", 0x19: "UIntPtr", 0x1c: "object"}
    def tdname(i):
        t = td[i]; r = s(t[0])
        return s(t[1]) + "." + r if s(t[1]) else r
    def tname(p, d=0):
        if d > 5: return "?"
        bits = struct.unpack_from("<I", e, off(p + 8))[0]; k = bits >> 16 & 0xff; ref = "&" if bits >> 29 & 1 else ""
        data = rel.get(p, None) or u64(p)
        if k in prim: r = prim[k]
        elif k in (0x11, 0x12): r = ("struct " if k == 0x11 else "") + (tdname(data) if data < n else "?")
        elif k == 0x1d: r = tname(data, d + 1) + "[]"
        elif k == 0x0f: r = tname(data, d + 1) + "*"
        elif k == 0x15:
            inst = rel.get(data + 8); r = tname(rel[data], d + 1)
            if inst: r += "<" + ",".join(tname(rel[rel[inst + 8] + 8 * q], d + 1) for q in range(u32(inst))) + ">"
        elif k in (0x13, 0x1e): r = "T"
        else: r = "t%x" % k
        return r + ref
    cache = {}
    def ty(i):
        if i not in cache:
            p = rel.get(types + 8 * i); cache[i] = (tname(p), u32(p + 8) & 0xffff) if p else ("?", 0)
        return cache[i]
    classes = {}; mname = [""] * len(meth)
    for i, t in enumerate(td):
        nm = tdname(i)
        if t[3] != 0xffffffff:
            dp = rel.get(types + 8 * t[3]); di = u64(dp) if dp else n
            if di < n: nm = tdname(di) + "/" + s(t[0])
        fp = rel.get(foffs + 8 * i); F = []
        for k in range(t[17]):
            f = fld[t[7] + k]; tn, at = ty(f[1]); o = struct.unpack_from("<i", e, off(fp + 4 * k))[0] if fp else -1
            F.append((s(f[0]), tn, bool(at & 0x10), o))
        M = []
        for k in range(t[15]):
            x = meth[t[8] + k]
            P = [(ty(par[x[4] + q][2])[0], s(par[x[4] + q][0])) for q in range(x[10])] if x[10] else []
            mname[t[8] + k] = nm + "." + s(x[0])
            M.append((s(x[0]), ty(x[2])[0], P, bool(x[7] & 0x10), maddr[t[8] + k], x[9]))
        base = ty(t[4])[0] if t[4] != 0xffffffff else ""
        classes.setdefault(nm, (base, F, M))
    order = sorted(set(x for x in maddr if x)); targets = set(order); owner = {}
    for k, x in enumerate(maddr):
        if x: owner.setdefault(x, []).append(mname[k])
    w = array.array("I"); w.frombytes(e[sec["il2cpp"][1]:sec["il2cpp"][1] + sec["il2cpp"][2]]); base = sec["il2cpp"][0]
    calls = {}
    for i, x in enumerate(w):
        if (x >> 26) in (0x25, 5):
            o = x & 0x3ffffff
            if o & 0x2000000: o -= 0x4000000
            tgt = base + 4 * (i + o)
            if tgt in targets: calls.setdefault(tgt, []).append(base + 4 * i)
    pickle.dump((classes, order, owner, calls), open(PK, "wb"), 4)
    print("classes", len(classes), "direct-call targets", len(calls))

def load(): return pickle.load(open(PK, "rb"))

def objdump():
    import glob
    p = glob.glob(os.path.expanduser("~/ndk/android-ndk-r27/toolchains/llvm/prebuilt/*/bin/llvm-objdump"))
    return p[0] if p else sys.exit("llvm-objdump isn't here: run setup-dev.bat, and use this from WSL (bash tools/game.sh)")

def main():
    if hasattr(signal, "SIGPIPE"): signal.signal(signal.SIGPIPE, signal.SIG_DFL)  # (| head)
    if len(sys.argv) < 3: sys.exit(__doc__)
    if not os.path.isfile(PK) or os.path.isfile(APK) and os.path.getmtime(APK) > os.path.getmtime(PK):
        print("reading the game (once, a few seconds)...", file=sys.stderr)
        unpack(); build()
    C, order, owner, calls = load()
    def size(a):
        i = bisect.bisect_right(order, a); return order[i] - a if i < len(order) else 0
    def classes(n):
        found = [c for c in C if c == n or c.endswith("." + n) or c.endswith("/" + n)]
        if not found and "/" in n:  # Outer/Coroutine: the class made from that coroutine, Outer/<Coroutine>d__13
            a, _, b = n.rpartition("/")
            found = [c for c in C if re.search(r"(^|[./])" + re.escape(a) + "/<" + re.escape(b) + r">d__\d+$", c)]
        return found
    def methods(q):
        q, _, n = q.partition("#"); c, _, m = q.rpartition(".")
        if m in ("ctor", "cctor"): c, m = c.rstrip("."), "." + m
        found = [(cn, x) for cn in classes(c) for x in C[cn][2] if x[0] == m and x[4]]
        if not found: print("nothing named", q)
        return [found[int(n)]] if n and int(n) < len(found) else found
    def code(a):
        out = subprocess.run([objdump(), "-d", "--no-show-raw-insn", "--start-address=%d" % a, "--stop-address=%d" % (a + size(a)),
                              os.path.join(B, "libil2cpp.so")], capture_output=True, text=True).stdout
        for l in out.splitlines():
            g = re.match(r"\s*([0-9a-f]+):\s+(.*)", l)
            if not g: continue
            t = re.sub(r"\s+", " ", g[2]); k = re.match(r"(bl|b) 0x([0-9a-f]+)", t)
            named = bool(k and int(k[2], 16) in owner)
            if named: t = k[1] + " " + owner[int(k[2], 16)][0]
            yield g[1][-5:], re.sub(r" <(?!>|[A-Z]).*>$", "", t), named
    cmd = sys.argv[1]
    for q in sys.argv[2:]:
        if cmd == "find":
            w = q.lower()
            for c in sorted(C):
                if w in c.lower(): print("class", c, ":", C[c][0])
            for c in sorted(C):
                for f in C[c][1]:
                    if w in f[0].lower(): print("field", c + "." + f[0], ":", f[1], hex(f[3]))
                for x in C[c][2]:
                    if w in x[0].lower(): print("method", c + "." + x[0], "argc", len(x[2]), "size", size(x[4]) if x[4] else 0)
        elif cmd == "class":
            q, _, flt = q.partition(":")
            for c in classes(q):
                b, F, M = C[c]; print("==", c, ":", b)
                for f in F:
                    if flt.lower() in f[0].lower(): print("   ", "static " * f[2] + hex(f[3]), f[1], f[0])
                for x in M:
                    if flt.lower() not in x[0].lower(): continue
                    sh = len(owner.get(x[4], []))
                    print("  -", "static " * x[3] + x[1], x[0] + "(" + ", ".join(p[0] + " " + p[1] for p in x[2]) + ")",
                          f"size={size(x[4])} callers={len(calls.get(x[4], []))}" + (" virtual" if x[5] != 0xffff else "") + (f" SHARED CODE with {sh - 1} others" if sh > 1 else "") if x[4] else "no code")
        elif cmd == "who":
            for cn, x in methods(q):
                W = sorted(set(owner[order[bisect.bisect_right(order, a) - 1]][0] for a in calls.get(x[4], [])))
                print(cn + "." + x[0], "argc", len(x[2]), "size", size(x[4]), "<-", ", ".join(W) or "no direct callers")
        elif cmd in ("calls", "dis"):
            for cn, x in methods(q):
                print("=====", cn + "." + x[0] + "(" + ", ".join(p[0] + " " + p[1] for p in x[2]) + ")", "size", size(x[4]))
                last = None
                if cmd == "calls":  # (from the index: needs no disassembler)
                    for at, t in sorted((a, owner[k][0]) for k, v in calls.items() for a in v if x[4] <= a < x[4] + size(x[4])):
                        if t != last: print("  ", "%05x" % (at & 0xfffff), t); last = t
                    continue
                for at, t, named in code(x[4]):
                    if not re.match(r"(stp|ldp|adrp|nop|sub sp|add sp)", t): print(at, t)
        else: sys.exit(__doc__)

if __name__ == "__main__": main()
