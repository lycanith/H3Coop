# How it works

H3VR2 has no multiplayer. So everyone runs the whole game, and H3-Linked, a C++ library loaded into it, keeps those games the same.

```mermaid
flowchart LR
    M([Server])
    H[Host]
    A[Guest]
    B[Guest]
    A -. code .-> M
    B -. code .-> M
    H -. code .-> M
    A <== encrypted ==> H
    B <== encrypted ==> H
```

The server only introduces players who have the same code. After that they talk directly, and guests reach each other through the host.

## One game decides

If two games both decided a shot, it would hurt twice. So for everything, one game decides and the others show it.

| What | Who decides |
|---|---|
| an item | whoever took it last |
| damage | whoever hit |
| where enemies are | the host, or a guest if the host isn't in that level |
| money, storage, shops | the host |

## Staying the same

- **Levels** are built from the same seed, so they come out identical.
- **Enemies** run in every game. Their positions, damage and wounds are compared all the time.
- **Items** are real objects in every game, copied in the game's own save format.
- **Hands** pull on things as forces, so two people can hold one gun.
- **Movement** is shown slightly late, so it stays smooth when the connection isn't.

Positions can get lost on the way, because the next one is right behind. Hits, deaths and purchases are repeated until they arrive.

## Strangers

Anyone can change an open mod, so every game checks what it receives: who sent it, whether they're allowed to, and whether it makes sense. Someone who cheats believably in their own game won't get caught. That's what kick and ban are for.
