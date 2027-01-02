"""Writes small languages of our own for the scenario languages.txt (docs/notes/mods.md, "Languages").

usage: python tools/make_languages.py <saves dir> [pair]

A scenario's prepare line: <saves dir> is the run's harness_saves, an overlay of the game folder, so the main menu's
lists find them. The texts are the install's own (EI_GAME_VANILLA; read only) with a few lines changed; nothing of it
is committed.
  Languages\\POL        a folder told by its name (Polish, 1250): Text\\Res\\texts.res, the install's with "string quit"
                       and the version line in that encoding (the archive takes the place of the game's), and
                       Text\\Res\\outro.res of one file
  Languages\\K.zip      Korean told by its language.toml (949), as a zip with its files below one folder: loose files over
                       the game's archive, "string quit" in two-byte text and a texts.toml (always UTF-8)
  Languages\\RUS        voices only: Sound\\Res\\sfx.res of one file, which takes the place of the game's
  packed_mod           a mod with a texts.res in Russian (1251) and its own pack for Polish, lang-packs\\pol (1250); with
                       "pair" the peer's harness_saves get the mod without the pack (net_pair_mod_language.txt), and no
                       language
"""
import os, sys, tomllib, zipfile

import make_mod_s19d as s19d
import make_test_mod as mod
import unpack_install

# The same words are in tests/scenarios/languages.txt.
POLISH_QUIT = 'Wyjdź z gry, żółwiu'
KOREAN_QUIT = '게임 끝내기'
KOREAN_NAME = '한국어'
MOD_QUIT = 'Бросить мод'
PACK_QUIT = 'Porzuć moda, żółwiu'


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
    texts = install_texts()
    texts['string quit'] = POLISH_QUIT.encode('cp1250')
    texts['string version_name'] = 'Wersja próbna'.encode('cp1250')
    s19d.write(os.path.join(root, 'Text', 'Res', 'texts.res'), mod.archive(texts))
    s19d.write(os.path.join(root, 'Text', 'Res', 'outro.res'), mod.archive({'outro.rtf': b'own credits\r\n'}))


def korean(target):
    os.makedirs(os.path.dirname(target), exist_ok=True)
    with zipfile.ZipFile(target, 'w', zipfile.ZIP_DEFLATED) as z:
        z.writestr('Korean/language.toml', f'name = "{KOREAN_NAME}"\nencoding = 949\n'.encode())
        z.writestr('Korean/Text/Res/texts/string quit', KOREAN_QUIT.encode('cp949'))
        z.writestr('Korean/Text/Res/texts/texts.toml', f'"string version_name" = "{KOREAN_NAME} 1.06"\n'.encode())


def voices(root):
    s19d.write(os.path.join(root, 'Sound', 'Res', 'sfx.res'), mod.archive({'own.wav': b'no wave'}))


def packed_mod(root, pack=True):
    s19d.write(os.path.join(root, 'config.reg'),
               mod.registry({'MOD': {'Title': 'Packed mod'}, 'RES': {'texts.res': 'Res\\texts.res'}}))
    s19d.write(os.path.join(root, 'Res', 'texts.res'), mod.archive({'string quit': MOD_QUIT.encode('cp1251')}))
    if pack:
        s19d.write(os.path.join(root, 'lang-packs', 'pol', 'res', 'texts.res'),
                   mod.archive({'string quit': PACK_QUIT.encode('cp1250')}))


def main():
    if len(sys.argv) not in (2, 3) or sys.argv[2:] not in ([], ['pair']):
        sys.exit(__doc__)
    folder = os.path.join(sys.argv[1], 'Languages')
    polish(os.path.join(folder, 'POL'))
    korean(os.path.join(folder, 'K.zip'))
    voices(os.path.join(folder, 'RUS'))
    packed_mod(os.path.join(sys.argv[1], 'packed_mod'))
    if sys.argv[2:]:
        peer = os.path.join(os.path.dirname(os.path.abspath(sys.argv[1])), 'peer', 'harness_saves')
        packed_mod(os.path.join(peer, 'packed_mod'), pack=False)


if __name__ == '__main__':
    main()
