"""lagproxy.py LISTEN HOST_PORT ONE_WAY_MS [JITTER_MS] [LOSS_PERCENT]: a far away player. Their game talks to LISTEN, this passes
everything on to the host and back, each packet that much later. Packets keep their order, as on most real lines."""
import heapq, random, select, socket, sys, time

listen, host, way = int(sys.argv[1]), int(sys.argv[2]), float(sys.argv[3]) / 1000
jitter = float(sys.argv[4]) / 1000 if len(sys.argv) > 4 else 0
loss = float(sys.argv[5]) / 100 if len(sys.argv) > 5 else 0
near = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
near.bind(("127.0.0.1", listen))
far = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
far.connect(("127.0.0.1", host))
rnd, queue, n, last = random.Random(listen), [], 0, {near: 0.0, far: 0.0}
guest, seen = None, {near: 0, far: 0}
stop = time.monotonic() + 120
while time.monotonic() < stop:
    wait = max(0, queue[0][0] - time.monotonic()) if queue else 0.05
    for s in select.select([near, far], [], [], min(wait, 0.05))[0]:
        try:
            data, frm = s.recvfrom(65535)
        except ConnectionError:
            continue  # (the host isn't there yet)
        if s is near:
            guest = frm
        seen[s] += len(data)
        if rnd.random() < loss:
            continue
        last[s] = max(last[s], time.monotonic() + way + rnd.random() * jitter)
        n += 1
        heapq.heappush(queue, (last[s], n, s, data))
    while queue and queue[0][0] <= time.monotonic():
        _, _, s, data = heapq.heappop(queue)
        try:
            far.send(data) if s is near else guest and near.sendto(data, guest)
        except ConnectionError:
            pass
