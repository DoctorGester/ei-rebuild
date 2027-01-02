r"""A mod that names an allod's maps for multiplayer (tests/scenarios/net_mod_allod_maps.txt).

usage: python tools/make_allod_maps_mod.py <saves dir>

Writes <saves dir>\allod_maps_mod (the scenario's `mod harness_saves\allod_maps_mod`): a config.reg whose [MPZone]
gives Gipath only zone9, so the first multiplayer base offers the quest zones on that map alone (docs/notes/mods.md,
"A mod's config.reg").
"""
import os, sys

import make_test_mod as mod

MOD = 'allod_maps_mod'


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    root = os.path.join(sys.argv[1], MOD)
    os.makedirs(root, exist_ok=True)
    with open(os.path.join(root, 'config.reg'), 'wb') as f:
        f.write(mod.registry({'MOD': {'Title': 'Allod maps'}, 'MPZone': {'Gipath': ['zone9']}}))
    print(f'{root}: written')


if __name__ == '__main__':
    main()
