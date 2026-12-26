"""Writes small translations of our own for the translation scenarios (docs/notes/mods.md, "Translations").

usage: python tools/make_translation.py <saves dir>

A scenario's prepare line: <saves dir> is the run's harness_saves, an overlay of the game folder, so the main menu's
list finds them. The texts are the install's own (EI_GAME_VANILLA; read only) with a few lines changed; nothing of it is
committed.
  starter\\Translations\\T1        "Polski", 1250, as a folder: Res\\texts.res, the install's with "string quit" and the
                                  version line in that encoding (the archive takes the place of the game's), and
                                  Res\\outro.res of one file
  starter\\Translations\\T2.zip    Korean, 949, as a zip with its files below one folder: loose files over the game's
                                  archive, "string quit" in two-byte text and a texts.toml (always UTF-8). The
                                  game's own font cannot draw its name and it brings no other, so the list shows the
                                  zip's
"""
import os, sys, tomllib, zipfile

import make_mod_s19d as s19d
import make_test_mod as mod
import unpack_install

# The same words are in tests/scenarios/translations.txt.
POLISH_QUIT = 'Wyjdź z gry, żółwiu'
KOREAN_QUIT = '게임 끝내기'
KOREAN_NAME = '한국어'


def install_texts():
    """Every text of the install's texts.res by its lower-case name (packed, unpacked or converted: its texts.toml)."""
    source = s19d.vanilla('Res', 'texts.res')
    texts = {}
    if os.path.exists(source):
        with open(source, 'rb') as f:
            data = f.read()
        return {name.lower(): data[offset:offset + size] for name, offset, size, _ in unpack_install.entries(data)}
    folder = os.path.splitext(source)[0]
    for name in os.listdir(folder):
        with open(os.path.join(folder, name), 'rb') as f:
            texts[name.lower()] = f.read()
    for name, text in tomllib.loads(texts.pop('texts.toml', b'').decode()).items():
        texts[name.lower()] = text.encode('cp1251')
    return texts


def polish(root):
    s19d.write(os.path.join(root, 'translation.toml'), 'name = "Polski"\nencoding = 1250\n'.encode())
    texts = install_texts()
    texts['string quit'] = POLISH_QUIT.encode('cp1250')
    texts['string version_name'] = 'Wersja próbna'.encode('cp1250')
    s19d.write(os.path.join(root, 'Res', 'texts.res'), mod.archive(texts))
    s19d.write(os.path.join(root, 'Res', 'outro.res'), mod.archive({'outro.rtf': b'own credits\r\n'}))


def korean(target):
    os.makedirs(os.path.dirname(target), exist_ok=True)
    with zipfile.ZipFile(target, 'w', zipfile.ZIP_DEFLATED) as z:
        z.writestr('Korean/translation.toml', f'name = "{KOREAN_NAME}"\nencoding = 949\n'.encode())
        z.writestr('Korean/Res/texts/string quit', KOREAN_QUIT.encode('cp949'))
        z.writestr('Korean/Res/texts/texts.toml', f'"string version_name" = "{KOREAN_NAME} 1.06"\n'.encode())


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    folder = os.path.join(sys.argv[1], 'starter', 'Translations')
    polish(os.path.join(folder, 'T1'))
    korean(os.path.join(folder, 'T2.zip'))


if __name__ == '__main__':
    main()
