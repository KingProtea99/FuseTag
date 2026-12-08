import sys
from trace import *
from regen_oc import find, SC, G
seed=int(sys.argv[1])
d,E=find(seed)
def q(t,*fs):
    r=trace(SC,seed,[t],list(fs))[t]; return [r[f] for f in fs]
hdr=f'seed {seed}\nscene {SC}\n'
upd='# Update with FuseTag_headless --test <file> --update-expected and check the comments still hold.\n'
HERB=['moonpetal','embermoss','frostroot','starcap','mandrake','wispbloom']
names=lambda bits: ', '.join(HERB[k] for k in range(6) if bits>>k&1)
# herbs
gt,gs,gsrc=E['gather']
herb,stock=q(0,f'herbSpots[{gsrc}].herb',f'herbSpots[{gsrc}].stock')
herb=int(herb); end=gt+120
p60,=q(gt+60,f'herbSpots[{gsrc}].progress')
h_end,refill,stock2,act=q(end,f'slots[{gs}].herbs',f'herbSpots[{gsrc}].refillAt[0]',f'herbSpots[{gsrc}].stock',f'slots[{gs}].action')
assert act=='None' and int(h_end)&(1<<herb), (act,h_end)
dt,ds,dbits,pj,before,after=E['drop']
picked=after-before
dropped=[q(dt,f'dropped[{k}].herb')[0] for k in range(6)]
slots_with=[(k,int(v)) for k,v in enumerate(dropped) if v.isdigit()]
exp,=q(dt,f'dropped[{slots_with[0][0]}].expires.readyTick')
lines=[f'tick 0 herbSpotCount == 6',f'tick 0 herbSpots[{gsrc}].herb == {herb}',f'tick 0 herbSpots[{gsrc}].stock == {stock}',
 f'tick {gt} slots[{gs}].action == Gather',f'tick {gt} slots[{gs}].actionTarget == {gsrc}',f'tick {gt+60} herbSpots[{gsrc}].progress == {p60}',
 f'tick {end} slots[{gs}].action == None',f'tick {end} slots[{gs}].herbs == {h_end}',f'tick {end} herbSpots[{gsrc}].progress == 0',
 f'tick {end} herbSpots[{gsrc}].stock == {stock2}',f'tick {end} herbSpots[{gsrc}].refillAt[0] == {refill}',
 f'tick {dt-1} slots[{ds}].herbs == {dbits}',f'tick {dt} slots[{ds}].role == Tagger',f'tick {dt} slots[{ds}].herbs == 0']
lines+= [f'tick {dt} dropped[{k}].herb == {v}' for k,v in slots_with]
lines+= [f'tick {dt} dropped[{slots_with[0][0]}].expires.readyTick == {exp}',f'tick {dt} slots[{pj}].herbs == {before}',f'tick {dt+1} slots[{pj}].herbs == {after}']
open(G+'herb_rules.scenario','w').write(f'''# Herbs on the one-cauldron test map (the M2 graybox with eight plain bots: fixed sets, no perks or abilities; seed {seed}). Slot {gs}
# holds interact at the {HERB[herb]} source (herbSpots[{gsrc}]) from tick {gt}; the source's progress grows one per tick and after gatherTime
# (4 s, 120 ticks) slot {gs} has {HERB[herb]} (bit {herb}), the stock drops and that herb comes back 45 s later (refillAt).
# At tick {dt} a tagger grabs slot {ds} carrying {names(dbits)}: they drop on the floor (back to their sources after 60 s), and
# slot {pj}, which needs only {names(picked)} of them, picks that up at {dt+1} and leaves the rest.
{upd}{hdr}'''+'\n'.join(lines)+'\n')
# cauldron
ft,fs=E['fail']
for t in range(ft,ft-200,-1):
    if d[t][f'slots[{fs}].skillStart']!='0' and d[t-1][f'slots[{fs}].skillStart']=='0': nt=t; break
ns,nz=q(nt,f'slots[{fs}].skillStart',f'slots[{fs}].skillZone')
fp,fstir=q(ft,f'slots[{fs}].stirPause.readyTick',f'slots[{fs}].stir')
fstir2,=q(int(fp)-1,f'slots[{fs}].stir')
kt,kk,ks=E['kick']
victim,=q(ks-1,'cauldrons[0].user')
vb,=q(kt-1,f'slots[{victim}].stir'); va,lock=q(kt,f'slots[{victim}].stir','cauldrons[0].lockout.readyTick')
assert int(vb)+1-63==int(va) or int(vb)-63==int(va) or int(va)==0, (vb,va)
open(G+'cauldron_rules.scenario','w').write(f'''# Cauldrons on the one-cauldron test map (the M2 graybox with eight plain bots; seed {seed}). One user at a time (cauldrons[0].user).
# A timing check starts for slot {fs} at tick {nt} (skillStart {ns}, zone {nz} ticks in); the bot misses it (pressed early) at {ft}, so progress
# stops for skillFailPause (3 s → {fp}) and skillFails counts it. Slot {kk} holds interact on the cauldron while slot {victim} stirs from {ks}
# and kicks it after kickTime (1 s) at {kt}: slot {victim} stops and loses kickPenalty (15% of 14 s = 63 ticks) of its personal progress,
# and the cauldron is locked for 5 s.
{upd}{hdr}tick 0 cauldronCount == 1
tick {nt} slots[{fs}].skillStart == {ns}
tick {nt} slots[{fs}].skillZone == {nz}
tick {ft-1} skillFails == {int(q(ft-1,'skillFails')[0])}
tick {ft} skillFails == {int(q(ft,'skillFails')[0])}
tick {ft} slots[{fs}].stirPause.readyTick == {fp}
tick {ft} slots[{fs}].stir == {fstir}
tick {int(fp)-1} slots[{fs}].stir == {fstir2}
tick {ks} slots[{kk}].action == Kick
tick {ks} cauldrons[0].user == {victim}
tick {kt-1} kicks == {int(q(kt-1,'kicks')[0])}
tick {kt-1} slots[{victim}].stir == {vb}
tick {kt} kicks == {int(q(kt,'kicks')[0])}
tick {kt} slots[{victim}].stir == {va}
tick {kt} slots[{victim}].action == None
tick {kt} cauldrons[0].user == 4294967295
tick {kt} cauldrons[0].lockout.readyTick == {lock}
tick {kt+150} slots[{victim}].stir == {q(kt+150,f'slots[{victim}].stir')[0]}
''')
# escape
et,es=E['escape']
order,choice,dl=q(et,f'slots[{es}].escapeOrder',f'slots[{es}].statueChoices[0]',f'slots[{es}].statueDeadline.readyTick')
endc,=q('723s','escapedCount'); sc,=q('723s',f'slots[{es}].score')
open(G+'escape_rules.scenario','w').write(f'''# Escapes on the one-cauldron test map (the M2 graybox with eight plain bots; seed {seed}). Slot {es} stirs to stirTime (14 s) and escapes on
# tick {et}: role Escaped, escape order {order}, three statue looks offered; the bot doesn't pick, so after statueChoiceTime (5 s) it gets
# the first one, and it stays put until then (hold). The match ends on time with {endc} escaped; escaped players score by escape order.
{upd}{hdr}tick {et-1} slots[{es}].role == Survivor
tick {et} slots[{es}].role == Escaped
tick {et} slots[{es}].escapeOrder == {order}
tick {et} slots[{es}].escapeTick == {et}
tick {et} slots[{es}].statueLook == 4294967295
tick {et} slots[{es}].statueChoices[0] == {choice}
tick {et} slots[{es}].statueDeadline.readyTick == {dl}
tick {et} slots[{es}].hold.readyTick == {dl}
tick {et} cauldrons[0].user == 4294967295
tick {int(dl)-1} slots[{es}].statueLook == 4294967295
tick {dl} slots[{es}].statueLook == {choice}
tick 723s escapedCount == {endc}
tick 723s flow.phase == RoundEnd
tick 723s slots[{es}].score == {sc}
''')
print('written',E)
