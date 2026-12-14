# Writes tests/{health,window,barrier}_rules.scenario for a plain-map seed (regen_plain.find events)
import sys
from trace import *
from regen_plain import find, SC
seed=int(sys.argv[1]); until=int(sys.argv[2]) if len(sys.argv)>2 else 9000
d,E=find(seed, until)
T=lambda t,f: d[t][f] if f in d.get(t,{}) else trace(SC,seed,[t],[f])[t][f]
def q(t,f): return trace(SC,seed,[t],[f])[t][f]
def began(t, slot, action, back=120):
    """First tick of the run of `action` that slot is in at t-1 (the timed action that ends at t)."""
    d2=trace(SC,seed,range(t-back,t),[f'slots[{slot}].action'])
    b=t-1
    while b-1 in d2 and d2[b-1][f'slots[{slot}].action']==action: b-=1
    return b
hdr=f'seed {seed}\nscene {SC}\n'
upd='# Update with FuseTag_headless --test <file> --update-expected and check the comments still hold.\n'
G=os.path.join(GAME, 'tests') + '/'
# health
ht,hs,_=E['hit']; dt,ds,_=E['down']
open(G+'health_rules.scenario','w').write(f'''# Survivor states on {SC} (the graybox with eight plain bots: fixed sets, no perks or abilities; seed {seed}).
# Slot {hs} is hit at tick {ht} (vulnerable, full 40 s timer). Slot {ds} is downed at {dt} (20 s timer) and, left alone, its timer runs down one
# a tick (rules v3: nobody heals anyone else; Second Wind speeds up only your own).
{upd}{hdr}tick {ht-1} slots[{hs}].health == Healthy
tick {ht} slots[{hs}].health == Vulnerable
tick {ht} slots[{hs}].recover == 1199
tick {dt-1} slots[{ds}].health == Vulnerable
tick {dt} slots[{ds}].health == Downed
tick {dt} slots[{ds}].recover == 599
tick {dt+30} slots[{ds}].recover == 569
''')
# window
st,ss,sw=E['vaultS']; tt,ts_,tw=E['vaultT']
axis=q(0,f'windows[{sw}].axis')
open(G+'window_rules.scenario','w').write(f'''# Windows on {SC} (eight plain bots; seed {seed}). Running survivor slot {ss} vaults window {sw} at tick {st} in vaultRun
# (0.9 s, 27 ticks): its body leaves physics (ghost) and the window is taken until it lands at {st+27}.
# Tagger slot {ts_} vaults window {tw} at {tt} in vaultTagger (1.7 s, 51 ticks), landing at {tt+51}.
{upd}{hdr}tick 0 windowCount == 3
tick 0 windows[{sw}].axis == {axis}
tick {st} slots[{ss}].action == Vault
tick {st} slots[{ss}].moveTicks == 27
tick {st} slots[{ss}].walking == false
tick {st} windows[{sw}].user == {ss}
tick {st} pawns[{ss}].ghost == true
tick {st+26} slots[{ss}].action == Vault
tick {st+27} slots[{ss}].action == None
tick {st+27} windows[{sw}].user == 4294967295
tick {st+27} pawns[{ss}].ghost == false
tick {tt} slots[{ts_}].role == Tagger
tick {tt} slots[{ts_}].action == Vault
tick {tt} slots[{ts_}].moveTicks == 51
tick {tt+50} slots[{ts_}].action == Vault
tick {tt+51} slots[{ts_}].action == None
''')
# barrier
rt,rb=E['raise']; bt,bb=E['break']; pt,ps,pb=E['pass']
ru=q(rt-9,f'barriers[{rb}].user'); bu=int(q(bt-1,f'barriers[{bb}].user')); b0=began(bt,bu,'Break')
open(G+'barrier_rules.scenario','w').write(f'''# Magic barriers on {SC} (eight plain bots; seed {seed}). Survivor slot {ru} raises barriers[{rb}] holding interact from tick {rt-9}:
# after barrierRaise (0.3 s, 9 ticks) at {rt} it is a wall (a static body). Tagger slot {bu} holds interact at barriers[{bb}] from {b0}
# and breaks it after barrierBreak ({bt-b0} ticks) at {bt}: the body is gone and it stays broken. Survivor slot {ps} passes the raised
# barriers[{pb}] from tick {pt} in barrierPass (1.2 s, 36 ticks).
# Not covered yet: a tagger standing in the barrier when it's raised (stun) - no bot match here gets one.
{upd}{hdr}tick 0 barrierCount == 3
tick {rt-9} slots[{ru}].action == Raise
tick {rt-9} barriers[{rb}].user == {ru}
tick {rt-1} barriers[{rb}].state == Down
tick {rt} barriers[{rb}].state == Raised
tick {rt} slots[{ru}].action == None
tick {b0} slots[{bu}].role == Tagger
tick {b0} slots[{bu}].action == Break
tick {bt-1} barriers[{bb}].state == Raised
tick {bt} barriers[{bb}].state == Broken
tick {bt} barriers[{bb}].body == 4294967295
tick {pt} slots[{ps}].role == Survivor
tick {pt} slots[{ps}].action == Pass
tick {pt} slots[{ps}].moveTicks == 36
''')
print('written', E)
