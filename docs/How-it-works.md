# How it works

H3Coop is a native library in C++. It's added to your copy of the game, finds the game's own functions by name when it starts, and calls them. H3VR2 has no multiplayer, so every player's PC runs the whole game, and the mod keeps the games the same.

```mermaid
flowchart LR
    M([Meeting point])
    H[Host's game]
    A[Guest 1]
    B[Guest 2]
    A -. code .-> M
    B -. code .-> M
    H -. code .-> M
    A <== encrypted ==> H
    B <== encrypted ==> H
```

The meeting point only brings games with the same code together. After that everything goes between the players. What one guest tells another goes through the host.

## Who decides

**Everything that happens is decided in one game only, and the others show it.** Otherwise a shot would hurt twice and a payment would be made twice.

| What | Who decides |
|---|---|
| an item | whoever took it last. The others have a real copy that follows it |
| damage | the game of the player who hit |
| where enemies are | the host. If the host isn't in that level, the guest with the lowest number |
| money, storage, shops | the host. Guests ask, the host answers |
| the level | nobody: every game builds the same one from the same number |

## Keeping games the same

- **Levels** come out the same in every game, because they're made from one seed. Things in them are known by where they are.
- **Enemies** run in every game. They're paired when a level starts; then positions, damage, wounds and what they're up to are compared all the time.
- **Items** are given to the other games in the format the game itself uses for saving. Their place is told in relation to something: the world, a hand, another item.
- **Hands** that hold the same thing pull at it as forces, so two people can really work on one gun.
- **Movement** is shown a moment late and evenly. That's why it doesn't stutter when packets come late.

## Sending

Everything goes in small encrypted UDP packets. Some things may get lost, because a newer one follows at once: positions, hands, moving parts. Others have to arrive and are repeated until they're confirmed: hits, deaths, purchases, who has an item.

## Playing with strangers

Anybody can change their own copy of an open mod. So each game checks what **arrives**: who says it, whether they may, whether it can be true, and how much of it. A game that floods the others is reported to the host, then removed. Other mods are fine, and nobody is asked which ones they have.

It can't notice somebody who cheats believably in their own game. That's what kick and ban are for.

## The code

The mod is in `source/src`, the meeting point in `server`. Each file says at its top what it's for. [`source/BUILD.md`](../source/BUILD.md) says how to build it.
