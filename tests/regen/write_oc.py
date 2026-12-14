# Writes tests/{cauldron,escape}_rules.scenario for a one-cauldron seed (regen_oc.find events; rules v3)
import sys
from trace import *
from regen_oc import find, SC, G, U
seed=int(sys.argv[1])
d,E=find(seed)
def q(t,*fs):
    r=trace(SC,seed,[t],list(fs))[t]; return [r[f] for f in fs]
hdr=f'seed {seed}\nscene {SC}\n'
upd='# Update with FuseTag_headless --test <file> --update-expected and check the comments still hold.\n'
# cauldron: a missed check, a kick, done
ft,fs=E['fail']
for t in range(ft,ft-200,-1):
    if d[t][f'slots[{fs}].skillStart']!='0' and d[t-1][f'slots[{fs}].skillStart']=='0': nt=t; break
ns,=q(nt,f'slots[{fs}].skillStart')
fp,=q(ft,f'slots[{fs}].stirPause.readyTick')
p0,=q(ft,'cauldrons[0].progress'); p1,=q(int(fp)-1,'cauldrons[0].progress')
(dt,)=E['done']
stirrer=[i for i in range(8) if d[dt-1][f'slots[{i}].action']=='Stir'][0]
open(G+'cauldron_rules.scenario','w').write(f'''# Cauldrons on the one-cauldron test map (the M2 graybox with eight plain bots; seed {seed}; rules v3). One stirrer at a time
# (cauldrons[0].user); the progress is the cauldron's (shared), brewTime (70 s, 2100 ticks) to finish.
# A reverse check starts for slot {fs} at tick {nt} (skillStart {ns}); the bot misses it at {ft}, so the cauldron stops for skillFailPause
# (3 s → {fp}) and skillFails counts it (kicks: kick_rules.scenario).
# Slot {stirrer} finishes it at {dt}: done, cauldronsDone 1, and as this map needs only one (cauldronsNeeded = min(5, cauldrons)) the
# exit gates are powered.
{upd}{hdr}tick 0 cauldronCount == 1
tick {nt} slots[{fs}].skillStart == {ns}
tick {ft-1} skillFails == {int(q(ft-1,'skillFails')[0])}
tick {ft} skillFails == {int(q(ft,'skillFails')[0])}
tick {ft} slots[{fs}].stirPause.readyTick == {fp}
tick {ft} cauldrons[0].progress == {p0}
tick {int(fp)-1} cauldrons[0].progress == {p1}
tick {dt-1} slots[{stirrer}].action == Stir
tick {dt-1} cauldrons[0].done == false
tick {dt-1} gatesPowered == false
tick {dt} cauldrons[0].done == true
tick {dt} cauldrons[0].progress == 2100
tick {dt} cauldronsDone == 1
tick {dt} gatesPowered == true
tick {dt} slots[{stirrer}].action == None
''')
# escape: a gate opened, the collapse, an escape through it
ot,os_,og=E['opening']; gt,gk,gu=E['open']; et,es=E['escape']
gp0,=q(ot,f'gates[{og}].progress')
end_before,=q(gt-1,'matchEnd'); end_after,=q(gt,'matchEnd')
order,choice,dl=q(et,f'slots[{es}].escapeOrder',f'slots[{es}].statueChoices[0]',f'slots[{es}].statueDeadline.readyTick')
open(G+'escape_rules.scenario','w').write(f'''# Exits on the one-cauldron test map (the M2 graybox with eight plain bots; seed {seed}; rules v3). Once the cauldron is done the
# gates are powered; slot {os_} starts opening gates[{og}] at tick {ot} (holding interact, gateOpenTime 15 s; progress is kept when they let go).
# Slot {gu} finishes gates[{gk}] at {gt}: its body goes, and the first open gate starts the collapse: matchEnd {end_before} → {end_after}
# (collapseTime 2 min). Slot {es} walks into an open gate at {et} and escapes: role Escaped, escape order {order}, three statue looks offered;
# the bot doesn't pick, so after statueChoiceTime (5 s) it gets the first one, and it stays put until then (hold).
{upd}{hdr}tick 0 gateCount == 2
tick 0 hatchCount == 2
tick {ot-1} gatesPowered == true
tick {ot} slots[{os_}].action == Gate
tick {ot} gates[{og}].user == {os_}
tick {ot} gates[{og}].progress == {gp0}
tick {gt-1} gates[{gk}].open == false
tick {gt-1} collapse == false
tick {gt-1} matchEnd == {end_before}
tick {gt} gates[{gk}].open == true
tick {gt} gates[{gk}].body == {U}
tick {gt} gates[{gk}].progress == 450
tick {gt} collapse == true
tick {gt} matchEnd == {end_after}
tick {et-1} slots[{es}].role == Survivor
tick {et} slots[{es}].role == Escaped
tick {et} slots[{es}].escapeOrder == {order}
tick {et} slots[{es}].escapeTick == {et}
tick {et} slots[{es}].statueLook == {U}
tick {et} slots[{es}].statueChoices[0] == {choice}
tick {et} slots[{es}].statueDeadline.readyTick == {dl}
tick {et} slots[{es}].hold.readyTick == {dl}
tick {int(dl)-1} slots[{es}].statueLook == {U}
tick {dl} slots[{es}].statueLook == {choice}
''')
# kicks (academy, seed 1: the first kick of the match)
KSC='scenes/academy.scene'
KF=['kicks']+[f'cauldrons[{c}].{f}' for c in range(7) for f in ('progress','user','lockout.readyTick')]+slots('role','action','actionTarget')
kd=trace(KSC,1,range(85,18000),KF); kts=sorted(kd)
kt=next(b for a,b in zip(kts,kts[1:]) if kd[a]['kicks']=='0' and kd[b]['kicks']=='1')
kk=next(i for i in range(8) if kd[kt-1][f'slots[{i}].action']=='Kick')
kc=int(kd[kt-1][f'slots[{kk}].actionTarget'])
ks=kt-1
while kd[ks-1][f'slots[{kk}].action']=='Kick': ks-=1
vb=kd[kt-1][f'cauldrons[{kc}].progress']; va=kd[kt][f'cauldrons[{kc}].progress']; lock=kd[kt][f'cauldrons[{kc}].lockout.readyTick']
victim=kd[kt-1][f'cauldrons[{kc}].user']
assert int(va)==max(int(vb)-315,0) or int(va)==max(int(vb)+1-315,0) or int(va)==max(int(vb)+2-315,0), (vb,va)
vl=f'\ntick {kt} slots[{victim}].action == None' if victim!=U else ''
qh=', halved by its Quick Hands' if kt-ks<45 else ''
open(G+'kick_rules.scenario','w').write(f'''# Kicks on the academy map (eight bots; seed 1; rules v3). Tagger slot {kk} holds Space at cauldrons[{kc}] from tick {ks} and kicks it after
# {kt-ks} ticks (kickTime 1.5 s = 45{qh}) at {kt}: the cauldron loses kickPenalty (15% of brewTime = 315 ticks: {vb} → {va}), anyone stirring it is
# knocked off, and it is locked for kickLockout (5 s → {lock}).
{upd}seed 1
scene {KSC}
tick {ks} slots[{kk}].role == Tagger
tick {ks} slots[{kk}].action == Kick
tick {ks} slots[{kk}].actionTarget == {kc}
tick {kt-1} kicks == 0
tick {kt-1} cauldrons[{kc}].progress == {vb}
tick {kt-1} cauldrons[{kc}].user == {victim}
tick {kt} kicks == 1
tick {kt} cauldrons[{kc}].progress == {va}
tick {kt} cauldrons[{kc}].user == {U}
tick {kt} cauldrons[{kc}].lockout.readyTick == {lock}
tick {kt} slots[{kk}].action == None{vl}
''')
print('written',E)
