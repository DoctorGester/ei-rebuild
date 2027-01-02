r"""A mod with the settings Rebirth's addon reads from a mod's ai.reg (docs/notes/mods.md, "The addon's settings").

usage: python tools/make_addon_mod.py <saves dir>

Writes <saves dir>\addon_mod (the scenarios' `mod harness_saves\addon_mod`): a Config\ai.reg.toml over the game's
ai.reg, in which every quest of a multiplayer base is offered (tests/scenarios/net_mod_all_quests.txt) and the trade
panel trains Melee to 103 and Archery to 20 (tests/scenarios/mod_skill_caps.txt); the rest is what
tests/scenarios/mod_addon_settings.txt looks at.
"""
import os, sys

import make_test_mod as mod

MOD = 'addon_mod'
AI_REG = '''[Addon]
ShowAllQuests = 1
AttackAnimSpeed = 1
ImproveInfoWindows = 1
DisableCrippledHL = 1

[AddonPerk]
Melee = 103
Archery = 20
'''


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    root = os.path.join(sys.argv[1], MOD)
    os.makedirs(os.path.join(root, 'Config'), exist_ok=True)
    with open(os.path.join(root, 'config.reg'), 'wb') as f:
        f.write(mod.registry({'MOD': {'Title': 'Addon settings'}}))
    with open(os.path.join(root, 'Config', 'ai.reg.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(AI_REG)
    print(f'{root}: written')


if __name__ == '__main__':
    main()
