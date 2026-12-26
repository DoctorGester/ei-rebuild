#!/usr/bin/env python3
"""Writes src/lib/code_pages_two_byte.inc: the two-byte characters of code pages 936 (Simplified Chinese), 949 (Korean)
and 950 (Traditional Chinese), from Python's own codecs with the few characters Windows maps in another way (--check on
Windows compares every pair of bytes with MultiByteToWideChar).

usage: python tools/gen_code_pages.py [--check]
"""
import sys
from pathlib import Path

OUT = Path(__file__).resolve().parent.parent / "src" / "lib" / "code_pages_two_byte.inc"
CODECS = {936: "gbk", 949: "cp949", 950: "cp950"}
FIRST_LEAD, FIRST_TRAIL = 0x81, 0x40
NONE = "\uFFFD"
# Where Windows differs from Python's codec.
WINDOWS = {936: {0xA1A4: "\u00B7", 0xA1AA: "\u2014"}, 949: {}, 950: {}}


def character(page, lead, trail):
    special = WINDOWS[page].get(lead << 8 | trail)
    if special:
        return special
    try:
        text = bytes((lead, trail)).decode(CODECS[page])
    except UnicodeDecodeError:
        return NONE
    return text if len(text) == 1 and not 0xE000 <= ord(text) <= 0xF8FF else NONE


def rows(page):
    """Each lead byte's characters from trail byte 0x40 on, the missing ones at the end left out."""
    return ["".join(character(page, lead, trail) for trail in range(FIRST_TRAIL, 0xFF)).rstrip(NONE)
            for lead in range(FIRST_LEAD, 0xFF)]


def check():
    import ctypes
    wrong = 0
    for page in CODECS:
        for lead, row in enumerate(rows(page), FIRST_LEAD):
            for trail in range(FIRST_TRAIL, 0xFF):
                at = trail - FIRST_TRAIL
                ours = row[at] if at < len(row) else NONE
                wide = ctypes.create_unicode_buffer(4)
                n = ctypes.windll.kernel32.MultiByteToWideChar(page, 8, bytes((lead, trail)), 2, wide, 4)
                theirs = wide[0] if n == 1 and not 0xE000 <= ord(wide[0]) <= 0xF8FF else NONE
                if ours != theirs:
                    wrong += 1
                    print(f"{page} {lead:02X}{trail:02X}: {ord(ours):04X}, Windows {ord(theirs):04X}")
    print(f"{wrong} differences from Windows")
    return wrong != 0


def main():
    if "--check" in sys.argv:
        return check()
    lines = ["// Written by tools/gen_code_pages.py: each lead byte's characters (0x81 to 0xFE) from trail byte 0x40 on, U+FFFD",
             "// for a pair that is none."]
    for page in CODECS:
        lines.append(f"constexpr std::u16string_view kTwoByte{page}[] = {{")
        lines += [f'    u"{row.replace(NONE, chr(92) + "uFFFD")}",' for row in rows(page)]
        lines.append("};")
    OUT.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
