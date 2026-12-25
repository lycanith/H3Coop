# Server

A small Cloudflare Worker that introduces players to each other. Once they're connected, it's out of the picture. It also keeps the list of public lobbies.

## Try it

With Node.js 22.19 or newer:

    npm ci
    node test.mjs

## Run your own

`npx wrangler deploy`, then put your address into `kMeetUrl` in `source/src/meet.inc` and build the mod.

Without any keys, players can only connect directly. Add more with `npx wrangler secret put NAME`:

| Name | What it's for |
|---|---|
| `TURN_KEY_ID`, `TURN_KEY_TOKEN` | the relay, for when a direct connection doesn't work |
| `USAGE_TOKEN`, `ACCOUNT_ID` | lets everyone use the relay while it's free, and turns on public lobbies |
| `GROUP_KEY` | a password for a group that can always use the relay (30 characters or more) |

The limits are in `wrangler.jsonc`. On Cloudflare's free plan, everything stops for the day once 100,000 requests are used up.

## Privacy

- Players' addresses are only kept in memory, for ten minutes.
- Public lobbies always use the relay, so strangers never see each other's address.
- The lobby list never contains the code.
