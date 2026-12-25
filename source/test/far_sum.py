"""far_sum.py FOLDER_NEAR FOLDER_FAR (0, 1, 2 in each: out.txt): how long until the others see what one did, in ms, with everybody
near and with player 2 far away. What the two near ones see of each other has to be the same in both (22)."""
import statistics
import sys

def read(folder):
    did, saw, hit, sawhit = {}, {}, {}, {}
    for me in range(3):
        for line in open(f"{folder}/{me}/out.txt", errors="replace"):
            w = line.split()
            if not w:
                continue
            if w[0] == "did":
                did[int(w[1])] = (me, float(w[2]))
            elif w[0] == "saw":
                saw.setdefault(me, []).append((int(w[1]), float(w[2])))
            elif w[0] == "hit":
                hit[me, int(w[1])] = float(w[2])
            elif w[0] == "sawhit":
                sawhit[me, int(w[1]), int(w[2])] = float(w[3])
    ways = {}
    for who, at in did.values():
        for me in range(3):
            later = [t - at for o, t in saw.get(me, []) if o == who and t >= at]
            if me != who and later:
                ways.setdefault(("gun", who, me), []).append(min(later) * 1000)
    first = min(hit.values(), default=0)
    for (who, n), at in hit.items():
        for me in range(3):
            seen = [t for (m, o, k), t in sawhit.items() if m == me and o == who and k >= n]
            if me != who:
                ways.setdefault(("hit, busy" if at - first > 5 else "hit", who, me), []).append((min(seen) - at) * 1000 if seen else 9999)
    return ways

near, far = read(sys.argv[1]), read(sys.argv[2])
one, other, quick, way, all_seen = [], [], [], [], True
for key in sorted(near.keys() | far.keys()):
    a, b = near.get(key, [9999]), far.get(key, [9999])
    what, who, me = key
    ma, mb = statistics.median(a), statistics.median(b)
    print(f"  {what:10} {who} -> {me}: middle {ma:5.0f} -> {mb:5.0f} ms, longest {max(a):5.0f} -> {max(b):5.0f} ms, {len(a)} and {len(b)} times")
    all_seen = all_seen and len(a) > 9 and len(b) > 9 and max(a) < 9999 and max(b) < 9999
    quick.append(ma)
    if 2 in (who, me):
        way.append(mb - ma)
    else:
        one.append(ma), other.append(mb)

def check(ok, what):
    print(f"  {what:78} {'OK' if ok else 'FAIL'}")

kind = "hits" if any(k[0] != "gun" for k in near) else "handing over"
check(all_seen, f"{kind}: everybody saw everything")
check(bool(one) and max(b - a for a, b in zip(one, other)) < 25, f"{kind}: somebody else's long way isn't felt between the near two")
check(max(quick, default=9999) < 65, f"{kind}: nobody waits for a tenth of a second (155)")
check(bool(way) and 100 < min(way) and max(way) < 230, f"{kind}: to and from the far one it's their way, and little more")
