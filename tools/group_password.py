"""The group's password for the detour, typed in once per PC: python tools/group_password.py (or group-password.bat)

Only games that know it may use the detour, for when two homes can't connect directly (server/README.md, GROUP_KEY).
It goes into h3coop-group.txt in the game's own folder, beside h3coop.log: not into h3coop.cfg, because that one goes
along with a playtest report. It's never shown, and nothing else reads it. Quit the game first; it's read at the start.
"""
import ctypes, getpass, glob, os, sys

PKG = "com.rustltd.h3vr2"

def folders():
    local = os.environ.get("LOCALAPPDATA", "")
    return sorted(glob.glob(os.path.join(local, "Venture", "data", "users", "*", PKG, "external-data", "files")))

def clipboard():
    """The text that was copied, or nothing."""
    u, k = ctypes.WinDLL("user32"), ctypes.WinDLL("kernel32")
    u.OpenClipboard.argtypes = [ctypes.c_void_p]
    u.GetClipboardData.restype = k.GlobalLock.restype = ctypes.c_void_p
    k.GlobalLock.argtypes = k.GlobalUnlock.argtypes = [ctypes.c_void_p]
    if not u.OpenClipboard(None):
        return ""
    try:
        h = u.GetClipboardData(13)  # (CF_UNICODETEXT)
        at = k.GlobalLock(h) if h else None
        if not at:
            return ""
        text = ctypes.wstring_at(at)
        k.GlobalUnlock(h)
        return text
    finally:
        u.CloseClipboard()

def main():
    where = folders()
    if not where:
        print("The game's folder isn't there yet. Start the game in Venture once, then try again.")
        return 1
    print("The group's password for the detour. It isn't shown while you type or paste it.")
    print("Paste with Ctrl+V or a right click, then Enter. Nothing and Enter: takes the old one out.")
    word = getpass.getpass("Password: ")
    if "\x16" in word:  # Ctrl+V: this kind of prompt gets it as a key of its own
        pasted = clipboard().strip()
        if not pasted:
            print("Nothing is copied. Copy the password first, then try again. Nothing was changed.")
            return 1
        word = pasted if word.strip("\x16 ") == "" else word.replace("\x16", pasted)
    word = word.strip()
    if word and len(word) < 20:
        print(f"That's only {len(word)} characters; the right one has 20 or more. Nothing was changed.")
        return 1
    if any(ord(c) < 33 or ord(c) > 126 for c in word):
        print("There's a blank or a special character in it that can't be right. Nothing was changed.")
        return 1
    for d in where:
        path = os.path.join(d, "h3coop-group.txt")
        if word:
            with open(path, "w", encoding="ascii", newline="\n") as f:
                f.write(word + "\n")
        elif os.path.exists(path):
            os.remove(path)
    print("Done. The game reads it the next time it starts." if word else "Taken out. Only direct connections from now on.")
    return 0

if __name__ == "__main__":
    sys.exit(main())
