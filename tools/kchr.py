#!/usr/bin/env python3
"""Keyboard layouts as 'KCHR' resources (original work).

Each layout is the standard PC layout for its language, as printed on the
keys of PC and Raspberry Pi keyboards sold for that language (the Pi 400
ships in several of them); the right Alt key (AltGr) gives the third
level, and either Alt key works as the Mac's Option key. Written from the
layouts' published key charts, not copied from any operating system's
files.

The resource format is the one Inside Macintosh: Text describes for
'KCHR' (keyboard-layout) resources:

    version                 2 bytes
    modifier map            256 bytes: table number for each value of the
                            modifier byte (EventRecord.modifiers >> 8:
                            cmd 0x01, shift 0x02, caps lock 0x04, option
                            0x08, control 0x10, right shift 0x20, right
                            option 0x40, right control 0x80)
    table count             2 bytes
    tables                  128 bytes each, indexed by virtual key code
    dead-key count          2 bytes
    dead-key records        table number (1), virtual key code (1),
                            completion count (2), pairs of (next character,
                            result) (2 each), then a final pair whose second
                            byte is the character produced when the next
                            key is not a completion (its first byte is 0).

A character code 0 in a table means a dead key in that table (it has a
dead-key record) or no character.
"""
import struct
import unicodedata

# Virtual key codes (Apple Extended Keyboard, as in eventsrc.c) for the
# keys of the four main rows, in order: the number row from the key left
# of 1, the Q row, the A row with the key left of Return (ANSI \, ISO #),
# the Z row from the ISO key left of Z.
ROW_KEYS = [
    [0x32, 0x12, 0x13, 0x14, 0x15, 0x17, 0x16, 0x1a, 0x1c, 0x19, 0x1d, 0x1b, 0x18],
    [0x0c, 0x0d, 0x0e, 0x0f, 0x11, 0x10, 0x20, 0x22, 0x1f, 0x23, 0x21, 0x1e],
    [0x00, 0x01, 0x02, 0x03, 0x05, 0x04, 0x26, 0x28, 0x25, 0x29, 0x27, 0x2a],
    [0x0a, 0x06, 0x07, 0x08, 0x09, 0x0b, 0x2d, 0x2e, 0x2b, 0x2f, 0x2c],
]

# Keys that are the same in every layout: return, tab, space, delete,
# escape, enter, the arrows and the editing keys (as in hid.c's codes).
FIXED = {0x24: 0x0d, 0x30: 0x09, 0x31: 0x20, 0x33: 0x08, 0x35: 0x1b, 0x34: 0x03, 0x4c: 0x03,
         0x7b: 0x1c, 0x7c: 0x1d, 0x7d: 0x1f, 0x7e: 0x1e, 0x73: 0x01, 0x77: 0x04, 0x74: 0x0b,
         0x79: 0x0c, 0x75: 0x7f}

# Tables in every layout
T_PLAIN, T_SHIFT, T_CAPS, T_ALT, T_ALT_SHIFT, T_CTRL = range(6)

DEAD_COMBINING = {"^": "\u0302", "´": "\u0301", "`": "\u0300", "¨": "\u0308", "~": "\u0303"}
LETTERS = "aeiouyncAEIOUYNC"

# Each layout: rows of keys; per row the plain, shifted, AltGr and
# AltGr-shifted characters, one per key ("\0" for none). Dead keys are
# listed in `dead` as (row, key, level).
def L(*rows):
    return rows


LAYOUTS = [
    # (resource ID, name, rows, dead keys)
    (0, "U.S.", L(
        ("`1234567890-=", "~!@#$%^&*()_+", "", ""),
        ("qwertyuiop[]", "QWERTYUIOP{}", "", ""),
        ("asdfghjkl;'\\", "ASDFGHJKL:\"|", "", ""),
        ("\\zxcvbnm,./", "|ZXCVBNM<>?", "", "")), []),
    (2, "British", L(
        ("`1234567890-=", "¬!\"£$%^&*()_+", "\0\0\0\0€", ""),
        ("qwertyuiop[]", "QWERTYUIOP{}", "\0\0é\0\0\0úíó", "\0\0É\0\0\0ÚÍÓ"),
        ("asdfghjkl;'#", "ASDFGHJKL:@~", "á", "Á"),
        ("\\zxcvbnm,./", "|ZXCVBNM<>?", "", "")), []),
    (3, "German", L(
        ("^1234567890ß´", "°!\"§$%&/()=?`", "\0\0\0\0\0\0\0{[]}\\", ""),
        ("qwertzuiopü+", "QWERTZUIOPÜ*", "@\0€\0\0\0\0\0\0\0\0~", ""),
        ("asdfghjklöä#", "ASDFGHJKLÖÄ'", "", ""),
        ("<yxcvbnm,.-", ">YXCVBNM;:_", "|\0\0\0\0\0\0µ", "")),
        [(0, 0, 0), (0, 12, 0), (0, 12, 1)]),
    (1, "French", L(
        ("\0&é\"'(-è_çà)=", "\0001234567890°+", "\0\0~#{[|`\\^@]}", ""),
        ("azertyuiop^$", "AZERTYUIOP¨£", "\0\0€", ""),
        ("qsdfghjklmù*", "QSDFGHJKLM%µ", "", ""),
        ("<wxcvbn,;:!", ">WXCVBN?./§", "", "")),
        [(1, 10, 0), (1, 10, 1), (0, 2, 2), (0, 7, 2)]),
    (8, "Spanish", L(
        ("º1234567890'¡", "ª!\"·$%&/()=?¿", "\\|@#~€¬", ""),
        ("qwertyuiop`+", "QWERTYUIOP^*", "\0\0€\0\0\0\0\0\0\0[]", ""),
        ("asdfghjklñ´ç", "ASDFGHJKLÑ¨Ç", "\0\0\0\0\0\0\0\0\0\0{}", ""),
        ("<zxcvbnm,.-", ">ZXCVBNM;:_", "", "")),
        [(1, 10, 0), (1, 10, 1), (2, 10, 0), (2, 10, 1)]),
    (4, "Italian", L(
        ("\\1234567890'ì", "|!\"£$%&/()=?^", "", ""),
        ("qwertyuiopè+", "QWERTYUIOPé*", "\0\0€\0\0\0\0\0\0\0[]", "\0\0\0\0\0\0\0\0\0\0{}"),
        ("asdfghjklòàù", "ASDFGHJKLç°§", "\0\0\0\0\0\0\0\0\0@#", ""),
        ("<zxcvbnm,.-", ">ZXCVBNM;:_", "", "")), []),
    (7, "Swedish", L(
        ("§1234567890+´", "\0!\"#\0%&/()=?`", "\0\0@£$€\0{[]}\\", ""),
        ("qwertyuiopå¨", "QWERTYUIOPÅ^", "\0\0€\0\0\0\0\0\0\0\0~", ""),
        ("asdfghjklöä'", "ASDFGHJKLÖÄ*", "", ""),
        ("<zxcvbnm,.-", ">ZXCVBNM;:_", "|\0\0\0\0\0\0µ", "")),
        [(0, 12, 0), (0, 12, 1), (1, 11, 0), (1, 11, 1), (1, 11, 2)]),
    (9, "Danish", L(
        ("\0001234567890+´", "§!\"#\0%&/()=?`", "\0\0@£$€\0{[]}\0|", ""),
        ("qwertyuiopå¨", "QWERTYUIOPÅ^", "\0\0€\0\0\0\0\0\0\0\0~", ""),
        ("asdfghjklæø'", "ASDFGHJKLÆØ*", "", ""),
        ("<zxcvbnm,.-", ">ZXCVBNM;:_", "\\\0\0\0\0\0\0µ", "")),
        [(0, 12, 0), (0, 12, 1), (1, 11, 0), (1, 11, 1), (1, 11, 2)]),
    (12, "Norwegian", L(
        ("|1234567890+\\", "§!\"#\0%&/()=?`", "\0\0@£$€\0{[]}\0´", ""),
        ("qwertyuiopå¨", "QWERTYUIOPÅ^", "\0\0€\0\0\0\0\0\0\0\0~", ""),
        ("asdfghjkløæ'", "ASDFGHJKLØÆ*", "", ""),
        ("<zxcvbnm,.-", ">ZXCVBNM;:_", "\0\0\0\0\0\0\0µ", "")),
        [(0, 12, 1), (0, 12, 2), (1, 11, 0), (1, 11, 1), (1, 11, 2)]),
    (10, "Portuguese", L(
        ("\\1234567890'«", "|!\"#$%&/()=?»", "\0\0@£§€\0{[]}", ""),
        ("qwertyuiop+´", "QWERTYUIOP*`", "\0\0€\0\0\0\0\0\0\0¨", ""),
        ("asdfghjklçº~", "ASDFGHJKLÇª^", "", ""),
        ("<zxcvbnm,.-", ">ZXCVBNM;:_", "", "")),
        [(1, 11, 0), (1, 11, 1), (1, 10, 2), (2, 11, 0), (2, 11, 1)]),
]


def mac(ch):
    """A character in Mac Roman, or 0 if it has none."""
    if not ch or ch == "\0":
        return 0
    try:
        b = ch.encode("mac_roman")
    except UnicodeEncodeError:
        return 0
    return b[0] if len(b) == 1 else 0


def at(s, i):
    return s[i] if i < len(s) else "\0"


def build(rows, dead):
    tables = [bytearray(128) for _ in range(6)]
    for t in tables:
        for vk, c in FIXED.items():
            t[vk] = c
    deadset = set(dead)
    dead_chars = {}                                     # (table, vk) -> accent character
    for r, (plain, shift, alt, alt_shift) in enumerate(rows):
        for k, vk in enumerate(ROW_KEYS[r]):
            levels = [at(plain, k), at(shift, k), at(alt, k), at(alt_shift, k)]
            p, s, a, a_s = (mac(c) for c in levels)
            caps_ch = levels[0].upper() if levels[0].isalpha() and len(levels[0].upper()) == 1 else levels[0]
            tables[T_PLAIN][vk] = p
            tables[T_SHIFT][vk] = s
            tables[T_CAPS][vk] = mac(caps_ch) if levels[0].isalpha() else p
            tables[T_ALT][vk] = a
            tables[T_ALT_SHIFT][vk] = a_s
            tables[T_CTRL][vk] = (p & 0x1f) if chr(p).isalpha() and p < 0x80 else p
            for lvl, table in ((0, T_PLAIN), (1, T_SHIFT), (2, T_ALT)):
                if (r, k, lvl) in deadset:
                    dead_chars[(table, vk)] = levels[lvl]
                    if lvl == 0:
                        dead_chars[(T_CAPS, vk)] = levels[0]
    # dead keys: completions with the letters, space gives the accent itself
    recs = []
    for (table, vk), accent in sorted(dead_chars.items()):
        tables[table][vk] = 0
        pairs = []
        comb = DEAD_COMBINING[accent]
        for ch in LETTERS:
            out = unicodedata.normalize("NFC", ch + comb)
            if len(out) == 1 and mac(out):
                pairs.append((mac(ch), mac(out)))
        pairs.append((0x20, mac(accent)))
        recs.append(struct.pack(">BBH", table, vk, len(pairs)) + b"".join(struct.pack("BB", a, b) for a, b in pairs)
                    + struct.pack("BB", 0, mac(accent)))
    # modifier byte -> table: control wins, then option (either), shift,
    # caps lock; command does not change the character
    modmap = bytearray(256)
    for m in range(256):
        shift = m & 0x22
        if m & 0x90:
            modmap[m] = T_CTRL
        elif m & 0x48:
            modmap[m] = T_ALT_SHIFT if shift else T_ALT
        elif shift:
            modmap[m] = T_SHIFT
        elif m & 0x04:
            modmap[m] = T_CAPS
        else:
            modmap[m] = T_PLAIN
    out = struct.pack(">H", 2) + bytes(modmap) + struct.pack(">H", len(tables))
    out += b"".join(bytes(t) for t in tables)
    out += struct.pack(">H", len(recs)) + b"".join(recs)
    return out


def resources():
    """[(id, name, data)] for every layout."""
    return [(rid, name, build(rows, dead)) for rid, name, rows, dead in LAYOUTS]


if __name__ == "__main__":
    for rid, name, data in resources():
        print(rid, name, len(data))
