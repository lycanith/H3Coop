# The meeting point

Two games that know the same six-character code tell each other here how to reach them, and get a secret for their encryption. After that they talk to each other directly; what they play never comes through here. A small Cloudflare Worker (`src/index.js`, what it answers is at its top) with one Durable Object per room.

The mod talks to one running copy of it (`kMeetUrl` in `source/src/meet.inc`). One copy is online for everybody who plays with the mod. To run your own: `npx wrangler deploy` in this folder, with your own account, and put its address into `kMeetUrl`.

## Try it on this PC (no account, no key)

Node.js 22.19 or newer. In this folder:

```powershell
npm ci
```
```powershell
node test.mjs
```

`node test.mjs`: half a minute, everything about codes, rooms, time, guessing, garbage. `juice/meet_test.mjs`: two sides find each other through it with libjuice and send packets, directly and by the detour (first `juice/build.sh`, see there; needs WSL).

Once it's online: `node online_test.mjs ADDRESS` (with `detour` at the end it also tries the detour).

## Keys

| Name | What |
|---|---|
| `TURN_KEY_ID`, `TURN_KEY_TOKEN` | the detour (Realtime > TURN Server). Without them there's only the direct way |
| `GROUP_KEY` | a random password, 30 characters or more (under 20 counts as none), for a group of friends who may always use the detour, with a daily number of logins of their own. Each of them also puts it into their game once (`tools/group-password.bat`) |
| `USAGE_TOKEN`, `ACCOUNT_ID` | a token that may only read the account's analytics, and the account's number: with them everybody gets the detour while it's free (below). Without them only the group does, and there are no public lobbies |

Whoever owns the account puts them in, on Cloudflare's page or in their own terminal (`npx wrangler secret put NAME`). They never stand in a file here, in the mod, in the APK or in a chat. **`secret put` also puts the Worker online.**

## Limits (`wrangler.jsonc`)

Code: as long as the host is there, 12 hours without them (`CODE_SECONDS`). Wrong codes: 10 in 10 minutes for each home. Room: gone 6 hours after it was last used. A player's address: only in memory, never stored, gone 10 minutes after it was told. Detour: logins last 6 hours, 40 a day (`TURN_PER_DAY`; 0 switches the detour off). The log is off, because Cloudflare's own would keep every caller's address.

## Public lobbies

A second kind of object, `Lobbies`, is the list; how the questions work is at the top of `src/index.js`. It only works with `USAGE_TOKEN` and `ACCOUNT_ID` put in, as strangers need the detour.

- **An entry** has an id of its own, new each time a lobby goes public. It never has the code in it, not even hidden from view: only the room object's own id, which nobody can turn back into the code.
- **Full lobbies aren't in it**, and come back by themselves when somebody leaves. **Another version of the mod** is shown last, and can't be joined.
- **Off the list:** private, closed, full, or 5 minutes without a word from the host (`LIST_SECONDS`).
- **By the detour only:** the server takes every other address out of what the two sides tell each other, `raddr` and `rport` too. No login for the detour: no seat.
- **Sent away:** `/v1/leave` with a seat keeps that game and that home out of this room, by list, code or a new name. With `may: true` it only frees the seat. For that a seat holds its home as a keyed hash, a different one in each room, gone with the room. No address is stored.
- **Names and places** are cut (20 and 32 letters), only plain letters, digits and a few signs. An insult becomes "Player"; the filter is small.
- **For each home:** 30 looks a minute, 20 joins in 10 minutes, 12 logins a day from the list, 3 lobbies in the list, 30 times public in 10 minutes. In all: 50 lobbies (`LIST_MAX`).

### What the free plan allows

Each day, for everybody together, from 0:00 UTC: 100,000 questions to the Worker, 100,000 to the objects (counted apart; one question can cause several), 100,000 rows written, 5 million read. **When one is used up, joining by code stops too, until midnight UTC.** [Cloudflare's list](https://developers.cloudflare.com/durable-objects/platform/pricing/). An alarm set is a row too. The numbers below are counted from the code, not measured.

| What | Worker | Objects | Rows written |
|---|---|---|---|
| a private lobby waiting, an hour (every 4 s) | 900 | 900 | 24 |
| a public lobby waiting, an hour (every 12 s, `PUBLIC_WAIT`) | 300 | 330 | 84 |
| two playing, an hour | 2 | 2 | 4 |
| one look at the list | 1 | 1 to 2 | 0 |
| one join from the list, until connected | about 25 | about 35 | about 20 |

So 330 hours of public lobbies waiting would use up a day; 110 of private ones. An example that fits: 150 hours public (45,000), 30 private (27,000), 200 joins (5,000; `OPEN_PER_DAY` stops there), 5,000 looks: 82,000 questions, 83,000 to objects, 17,000 rows. **What gives way first is the number of questions while nobody comes.** If it gets tight: `PUBLIC_WAIT` up to 18 (a joiner's game gives up after 25 s) or a smaller `LIST_MAX`. For more, a connection that sleeps (WebSocket), which the game's own web requests can't do.

## The detour without a password

`Meter` in `src/index.js`: everybody gets a login for the detour while `USAGE_TOKEN` and `ACCOUNT_ID` are put in and less than `OPEN_GB` went out in 31 days (GraphQL `callsTurnUsageAdaptiveGroups`, tried on a real account: works). Over it, or when that can't be asked: no new logins for strangers, and theirs are revoked at the next look (`METER_SECONDS`). Strangers' logins are counted apart from the group's (`OPEN_PER_DAY`, `OPEN_PER_HOME`). Without the two secrets only the group gets one. Tried live with `online_test.mjs URL open`: 300 packets each way by the detour, without a password. That Cloudflare cancels a login when asked was only tried against the fake TURN server.
