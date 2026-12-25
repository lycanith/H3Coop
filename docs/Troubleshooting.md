# Troubleshooting

## We can't connect

| What it says | What to do |
|---|---|
| **Your versions don't match** | all of you need the same version of the mod and of the game |
| **There's no lobby with this code** | check it with the host, it's on their wrist menu. 0 and 1 are always numbers |
| **This lobby is full** | the host sets how many may play, on their wrist menu |
| **Can't reach the internet** | Windows may be blocking it: allow Venture in the firewall |
| it goes on trying for minutes | try another Wi-Fi or a phone's hotspot. Some networks don't allow direct connections |

## There's no Co-op in the main menu

The mod isn't in the game: an update of the game takes it out. Quit the game and run the [installer](Installation.md) again.

## The PC installer stops

| What it says | What to do |
|---|---|
| **H3VR2 wasn't found** | install it from the Meta store in Venture, then pick the folder where Venture installs games |
| **H3VR2 is running** | quit the game, then press Install again |
| **Windows didn't let the setup start** | your antivirus stopped it: allow H3Coop there |

## The Quest installer stops

| What it says | What to do |
|---|---|
| **Windows doesn't see a headset** | another USB port or another cable: some cables only charge |
| **Developer mode is off** | see [Installation](Installation.md#on-a-quest) |
| **Windows has no driver for it** | install [Meta's driver](https://developers.meta.com/horizon/downloads/package/oculus-adb-drivers/), then plug the headset in again |
| **An earlier try stopped halfway** | press **Put back** |

## Something looks different for each of us

Go on to the next level, or let the one it's wrong for leave the lobby and come back. If it happens again, please report it.

## Reporting a bug

Open an [issue](../../../issues) or tell us in the [Discord](https://discord.gg/qJJGTPsbZX). What helps most:

1. What happened, **for whom**, and at what time.
2. The logs of **everybody** who played: `h3coop.log`. Most faults only show when you compare them. Only the last few starts are kept, so copy them soon.
   - On a PC it's in `%LOCALAPPDATA%\Venture\data\users\(letters and numbers)\com.rustltd.h3vr2\external-data\files`.
   - On a Quest, press **Get the log** in the installer.
3. Which other mods you have.

Before you post a log, look through it and take out IP addresses and names. **Never post game files.**
