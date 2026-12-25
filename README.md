# H3Coop

![H3Coop: co-op for H3VR2, up to four players](docs/banner.svg)

A co-op mod for H3VR2. Up to four players play the whole game together: the Hub, the campaign, the ranges and everything in between.

It's made for the Quest version of H3VR2: on a Windows PC in Venture, or on a Quest 3 or 3S.

> **Work in progress.** Much of the newest version has only been through the automatic tests, not through real play sessions. Expect bugs, and keep a backup of your saves.

## Features

- **Play together:** up to four in one lobby, by a code of six characters or from a list of public lobbies.
- **Real shared items:** hand things over, take them out of a friend's hands, load, rack and aim one gun together.
- **The same enemies for everybody:** damage, wounds, cuts, falls and deaths.
- **The same world:** doors, alarms, loot, shops, vending machines, weather, levers.
- **One save:** everybody plays in the host's. Yours is never written to.
- **Come and go:** join in the middle of a run, and come back at the next level after you die.
- **You see each other:** as hot dogs, with your own gloves, clothes and fingers.
- **More with more players:** levels can have more enemies and loot. The host decides.
- **PvP:** only when both players switched it on.
- **The host is in charge:** kick, ban, a whitelist, who may use their money and storage.

## Install

Get the installer from the **[Releases page](../../releases/latest)**. It brings everything it needs.

- **PC, in Venture:** `H3Coop-PC-Setup.exe`. Quit the game, open it, press **Install H3Coop**.
- **Quest 3 or 3S:** `H3Coop-Quest-Setup.exe`, on a Windows PC. Turn on developer mode, plug the headset in, press **Install or update H3Coop**.

If Windows says it protected your PC, press **More info**, then **Run anyway**. Step by step, updating and going back: **[Installation](docs/Installation.md)**.

## Play

In the main menu, before you pick a save, press **Co-op**. One presses **Host** and shares the code, the others press **Join** and type it in. Everything else is on your wrist menu, on the page Co-op.

## Documentation

| Page | What's in it |
|---|---|
| [Installation](docs/Installation.md) | installing, updating, back to the normal game |
| [Playing together](docs/Playing.md) | lobbies, runs, dying, shared things, PvP |
| [Troubleshooting](docs/Troubleshooting.md) | can't connect, something looks wrong, reporting a bug |
| [How it works](docs/How-it-works.md) | who decides what, and how the games stay the same |

Questions, or looking for players? Come to the [Discord](https://discord.gg/qJJGTPsbZX).

## Networking

Two games find each other through a small server of our own (`server/`), then talk directly, encrypted. If there's no direct way, the encrypted packets take a detour through a Cloudflare relay. With a direct connection, the players' PCs know each other's IP addresses.

## What it changes in the game

- The installer adds the mod to the game and signs it anew. The game's check of its signature would stop such a copy, so the mod skips that check.
- **The game's purchase check isn't touched.** There are no game files in here. Please don't share patched copies.
- The game's online service (leaderboards) is off while the mod is in. No scores are sent from a modded game.

## Credits

| What | Licence |
|---|---|
| [libjuice](https://github.com/paullouisageneau/libjuice) 1.7.6, with small changes (`h3coop.patch`) | MPL 2.0 |
| [Monocypher](https://monocypher.org) 4.0.3 | BSD 2-clause or CC0 |
| [And64InlineHook](https://github.com/Rprop/And64InlineHook) | MIT |
| apksigner, from the Android SDK | Apache 2.0 |

Their notices are beside them, in `source/third_party` and `signing`.

## Licence

[GPL 3.0](LICENSE). You may use, study, change and share it. A changed version that you share stays under the GPL, with its source.

## Disclaimer

This is an unofficial fan project. It isn't made, supported or approved by RUST LTD, Venture or Meta. H3VR2 belongs to RUST LTD.
