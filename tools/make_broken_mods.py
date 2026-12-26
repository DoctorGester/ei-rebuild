"""Writes two folders that are no mods for the scenario mod_zip_menu.txt (docs/notes/mods.md, "The mod window").

usage: python tools/make_broken_mods.py <saves dir>

A scenario's prepare line: <saves dir> is the run's harness_saves, an overlay of the game folder.
  starter\\Mods\\00_broken.zip   bytes that are no zip
  starter\\Mods\\00_folder       a folder with a text file and no config.reg
"""
import os
import sys


def main():
    mods = os.path.join(sys.argv[1], 'starter', 'Mods')
    os.makedirs(os.path.join(mods, '00_folder'), exist_ok=True)
    with open(os.path.join(mods, '00_broken.zip'), 'wb') as out:
        out.write(b'no zip')
    with open(os.path.join(mods, '00_folder', 'notes.txt'), 'wb') as out:
        out.write(b'no mod')


if __name__ == '__main__':
    main()
