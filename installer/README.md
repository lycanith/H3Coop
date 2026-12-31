# Installers

Makes `H3Linked-PC-Setup.exe` and `H3Linked-Quest-Setup.exe`, with the C# compiler that comes with Windows.

1. Install Node.js 22 or newer.
2. Unpack [Python's embeddable package](https://www.python.org/downloads/windows/) (3.12, 64-bit) into `kit/python`.
3. Run `node build.mjs`. The files end up in `out/`.

`kit` is what the PC installer unpacks: the built mod and the script that adds it to the game. The Quest installer does the same over USB.

The Quest version is always signed with the same key, or updates wouldn't install over each other. The build downloads that key from the website.
