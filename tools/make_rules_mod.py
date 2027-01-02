r"""A mod with rules of its own (tests/scenarios/mod_rules*.txt; docs/notes/lua-scripting.md, "Rules").

usage: python tools/make_rules_mod.py <saves dir>

Writes <saves dir>\rules_mod (the scenarios' `mod harness_saves\rules_mod`): a SPELLADDON.INI with SpellAddon's
settings, the label of a unit's hearing, and a Res\rules\rules.lua that is asked after the settings.
"""
import os, sys

import make_test_mod as mod

MOD = 'rules_mod'
FILES = {
    'SPELLADDON.INI': '''[gameplay]
changeexpforint=1 ;experience without regard to intelligence
expforint=1.0
fullexpforall=1
nonstopmanaregen=1
possessioncharmlink=1
splashdamageonair=2
batterycharge=1
nightpowervisionpatch=1
visionevening=18.0
visionnight=22.0
visionmorning=4.0
visionday=8.0
visionmulpowbetween=0.25
visioninweather=1
visionweathermul=0.1
heroscanhideweapons=1
longnick=1
strengthstats=1
strhp=0.05
strdmg=0.05
strweight=15
damageboost=1
str=0.5
dex=200
int=10
linkremaster=1
infowindowremake=1
showtype=1
showmanaforeveryone=1
visionfix=1
backstabsforall=1
aggrmod=6
losehardcore=60000
losefactor1=32
losefactor2=12
losefactor3=16
difffactor=2
maxadd=2
follow=1
loseallyfast=1
visiondependence=1.0
[rebalanceengine]
rewriterunabilitytime=1
newrunsystem=2
runconst=0.004
runconstex=0.4
''',
    os.path.join('Res', 'texts', 'texts.toml'): '"string infounit_19" = "  Hearing:"\n',
    os.path.join('Res', 'rules', 'rules.lua'): '''-- Running costs ten times what SPELLADDON.INI came to.
return {
    RunCost = function(unit, cost, maxMana) return cost * 10 end,
}
''',
}


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    root = os.path.join(sys.argv[1], MOD)
    for name, text in FILES.items():
        path = os.path.join(root, name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'w', encoding='utf-8', newline='\n') as f:
            f.write(text)
    with open(os.path.join(root, 'config.reg'), 'wb') as f:
        f.write(mod.registry({'MOD': {'Title': 'Rules'}}))
    print(f'{root}: written')


if __name__ == '__main__':
    main()
