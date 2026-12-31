# H3-Linked

![H3-Linked: co-op for H3VR2, up to four players](docs/banner.svg)

Co-op for H3VR2, up to four players. The Hub, the campaign, the ranges, all of it.

For PC through Venture, and Quest 3 and 3S.

> Found a bug? [Tell us](https://github.com/lycanith/H3Linked/issues). And it's always a good idea to back up your saves.

## Features

- Join with a code, or pick a public lobby
- Friends: see where they are, invite them, or ask for an invite
- Items are really shared: hand them over, grab them out of a friend's hands, rack and aim one gun together
- Same enemies, wounds, loot, doors, shops and weather for everyone
- Everyone plays in the host's save, and yours stays as it is
- Join mid-run, or come back after you die
- More enemies and loot for bigger groups, if the host wants
- Voice chat, and a radio that reaches everyone
- PvP, if the host turns it on
- Kick and ban, and choose who may use your resources
- Discord shows what you play and how many are in your lobby

## Install

Grab it from the **[latest release](../../releases/latest)**:

- **PC:** `H3Linked-PC-Setup.exe`
- **Quest:** `H3Linked-Quest-Setup.exe`, on a Windows PC with the headset plugged in. Or [from your browser](https://h3linked.pages.dev/#quest).
- **Quest without a PC:** `H3Linked-Headset.apk`, an app [on the headset itself](https://h3linked.pages.dev/headset).

Everyone needs the same version of the mod and the game. More in [Installation](docs/Installation.md).

## Play

Press **Linked** in the main menu before you pick a save. One of you hosts and shares the code. The rest is on your wrist menu.

[Playing together](docs/Playing.md) · [Troubleshooting](docs/Troubleshooting.md) · [Discord](https://discord.gg/qJJGTPsbZX)

## Good to know

- The installer has to re-sign the game, so the mod skips the game's signature check. The purchase check isn't touched. Please don't share patched copies.
- Leaderboards are off while the mod is in.
- Joining by code connects you directly, so your PCs see each other's IP address. Public lobbies go through a relay.

## Code

`source` is the mod, `server` helps players find each other, `installer` makes the two .exe files. See [How it works](docs/How-it-works.md) and [Building](source/BUILD.md).

[GPL 3.0](LICENSE). Uses [libjuice](https://github.com/paullouisageneau/libjuice) (MPL 2.0, slightly changed), [Monocypher](https://monocypher.org) (BSD), [And64InlineHook](https://github.com/Rprop/And64InlineHook) (MIT) and Android's apksigner (Apache 2.0).

A fan project, not affiliated with RUST LTD, Venture or Meta.
