# perks_a / perks_b: find a seed where every listed perk and ability triggers, then write the scenario from the first triggers
import sys
from trace import *
G=os.path.join(GAME, 'tests') + '/'
PERK=['QuickHands','SealingSill','BoilOver','HuntersEye','Dash','Breakfall','Leap','ShadowStep','Lightweight','DeadHard','HerbSense','SteadyHands']
ABIL=['Firewall','FrostField','Blink','VineSnare']
NEED={'perks_a':[0,1,4,6,7,9],'perks_b':[2,3,5,7,8,11]}
def counts(sc,seed):
    r=trace(f'scenes/tests/{sc}.scene',seed,['723s'],[f'perkUses[{i}]' for i in range(12)]+[f'abilityUses[{i}]' for i in range(4)]+['vineHits'])['723s']
    return all(r[f'perkUses[{i}]']!='0' for i in NEED[sc]) and all(r[f'abilityUses[{i}]']!='0' for i in range(4)) and r['vineHits']!='0'
def write(sc,seed,desc):
    SC=f'scenes/tests/{sc}.scene'
    F=[f'perkUses[{i}]' for i in range(12)]+[f'abilityUses[{i}]' for i in range(4)]+['vineHits']+slots('perkBoost.readyTick','perkBoostMul','exhaust','shadow.readyTick','deadHard.readyTick','rooted.readyTick','abilityReady.readyTick','action','moveTicks','stirPause.readyTick','role')+[f'windows[{i}].sealed.readyTick' for i in range(3)]+[f'cauldrons[{i}].revealed.readyTick' for i in range(3)]
    d=trace(SC,seed,range(88,21700),F); ts=sorted(d)
    first={}
    for a,b in zip(ts,ts[1:]):
        for k in [f'perkUses[{i}]' for i in range(12)]+[f'abilityUses[{i}]' for i in range(4)]+['vineHits']:
            if k not in first and d[a][k]=='0' and d[b][k]!='0': first[k]=b
    L=[]; C=[]
    def changed(t,f):
        return [i for i in range(8) if d[t][f'slots[{i}].{f}']!=d[t-1][f'slots[{i}].{f}']]
    for i in NEED[sc]:
        t=first[f'perkUses[{i}]']; n=d[t][f'perkUses[{i}]']; name=PERK[i]
        L+= [f'tick {t-1} perkUses[{i}] == 0',f'tick {t} perkUses[{i}] == {n}']
        if name in ('Dash','Breakfall'):
            s=changed(t,'perkBoost.readyTick')[0]
            L+= [f'tick {t} slots[{s}].perkBoost.readyTick == {d[t][f"slots[{s}].perkBoost.readyTick"]}',f'tick {t} slots[{s}].perkBoostMul == 1.5',f'tick {t} slots[{s}].exhaust == 1200']
            C.append(f'{name}: slot {s} at tick {t}: 1.5x until {d[t][f"slots[{s}].perkBoost.readyTick"]}, exhausted for 40 s.')
        elif name=='Leap':
            s=[i2 for i2 in changed(t,'action') if d[t][f'slots[{i2}].action']=='Vault'][0]
            L+= [f'tick {t} slots[{s}].action == Vault',f'tick {t} slots[{s}].moveTicks == {d[t][f"slots[{s}].moveTicks"]}']
            C.append(f'Leap: slot {s} vaults while running at {t} in {d[t][f"slots[{s}].moveTicks"]} ticks instead of 27.')
        elif name=='ShadowStep':
            s=changed(t,'shadow.readyTick')[0]; L.append(f'tick {t} slots[{s}].shadow.readyTick == {d[t][f"slots[{s}].shadow.readyTick"]}')
            C.append(f'Shadow Step: slot {s} at {t}: crouched running until {d[t][f"slots[{s}].shadow.readyTick"]}.')
        elif name=='DeadHard':
            s=changed(t,'deadHard.readyTick')[0]; L.append(f'tick {t} slots[{s}].deadHard.readyTick == {d[t][f"slots[{s}].deadHard.readyTick"]}')
            C.append(f'Dead Hard: slot {s} at {t}: attacks withstood until {d[t][f"slots[{s}].deadHard.readyTick"]} (0.5 s).')
        elif name=='SealingSill':
            w=[k for k in range(3) if d[t][f'windows[{k}].sealed.readyTick']!=d[t-1][f'windows[{k}].sealed.readyTick']][0]
            L.append(f'tick {t} windows[{w}].sealed.readyTick == {d[t][f"windows[{w}].sealed.readyTick"]}')
            C.append(f'Sealing Sill: a survivor vaults window {w} at {t}: sealed until the vault ends + 15 s ({d[t][f"windows[{w}].sealed.readyTick"]}).')
        elif name=='BoilOver':
            c=[k for k in range(3) if d[t][f'cauldrons[{k}].revealed.readyTick']!=d[t-1][f'cauldrons[{k}].revealed.readyTick']][0]
            s=changed(t,'stirPause.readyTick')[0]
            L+= [f'tick {t} cauldrons[{c}].revealed.readyTick == {d[t][f"cauldrons[{c}].revealed.readyTick"]}',f'tick {t} slots[{s}].stirPause.readyTick == {d[t][f"slots[{s}].stirPause.readyTick"]}']
            C.append(f'Boil Over: slot {s} misses a check at {t}: pause until {d[t][f"slots[{s}].stirPause.readyTick"]} (6 s, halved by Steady Hands if it has it), cauldron {c} shown to taggers for 5 s.')
        else:
            C.append(f'{name}: first counted at {t}.')
    for i in range(4):
        t=first[f'abilityUses[{i}]']; s=[k for k in changed(t,'abilityReady.readyTick') if d[t][f'slots[{k}].role']=='Tagger'][0]
        L+= [f'tick {t-1} abilityUses[{i}] == 0',f'tick {t} abilityUses[{i}] == 1',f'tick {t} slots[{s}].abilityReady.readyTick == {d[t][f"slots[{s}].abilityReady.readyTick"]}']
        C.append(f'{ABIL[i]}: slot {s} at {t} (cooldown until {d[t][f"slots[{s}].abilityReady.readyTick"]}).')
    t=first['vineHits']; s=changed(t,'rooted.readyTick')[0]
    L+= [f'tick {t-1} vineHits == 0',f'tick {t} vineHits == 1',f'tick {t} slots[{s}].rooted.readyTick == {d[t][f"slots[{s}].rooted.readyTick"]}']
    C.append(f'Vine Snare root: slot {s} at {t} for 1 s.')
    open(G+f'{sc}.scenario','w').write(desc.replace('SEED',str(seed))+''.join(f'#   {c}\n' for c in C)+'# Update with FuseTag_headless --test <file> --update-expected and check the comments still hold.\n'+f'seed {seed}\nscene {SC}\n'+'\n'.join(L)+'\n')
if __name__=='__main__':
    sc=sys.argv[1]
    for seed in range(int(sys.argv[2]),60):
        if counts(sc,seed): print('USE',sc,seed); break
