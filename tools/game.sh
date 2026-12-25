#!/bin/bash
# Looks things up in the game's code; see game.py
exec python3 -I "$(dirname "$0")/game.py" "$@"
