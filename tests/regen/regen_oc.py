# One-cauldron scenarios (herb, cauldron, escape): find a seed with a gather, a drop + filtered pickup, a kick, a missed check, an escape
import sys
from trace import *
SC='scenes/tests/one_cauldron.scene'
G=os.path.join(GAME, 'tests') + '/'
def stats(seed): return trace(SC,seed,['723s'],['kicks','skillFails','escapedCount'])['723s']
def find(seed):
    F=['kicks','skillFails','escapedCount']+slots('role','action','actionTarget','herbs','stir','skillStart','skillZone','stirPause.readyTick','escapeOrder','statueDeadline.readyTick','statueChoices[0]')+['cauldrons[0].user']
    d=trace(SC,seed,range(85,21700),F); ts=sorted(d); E={}
    for a,b in zip(ts,ts[1:]):
        p,r=d[a],d[b]
        for i in range(8):
            g=lambda f,x=r: x[f'slots[{i}].{f}']
            if 'gather' not in E and g('action')=='Gather' and p[f'slots[{i}].action']!='Gather' and int(d.get(b+160,{}).get(f'slots[{i}].herbs','0'))>int(g('herbs')) and d[b+160][f'slots[{i}].action']=='None': E['gather']=(b,i,int(g('actionTarget'))) # a gather that finishes (gatherTime 5 s = 150 ticks, and a margin)
            h0,h1=int(p[f'slots[{i}].herbs']),int(g('herbs'))
            if 'drop' not in E and h0 and not h1 and g('role')=='Tagger' and bin(h0).count('1')>=2:
                for j in range(8):
                    if j==i: continue
                    n=d.get(b+1,{}).get(f'slots[{j}].herbs')
                    if n is not None and int(n)>int(r[f'slots[{j}].herbs']) and (int(n)-int(r[f'slots[{j}].herbs'])) & h0 and (int(n)-int(r[f'slots[{j}].herbs']))!=h0:
                        E['drop']=(b,i,h0,j,int(r[f'slots[{j}].herbs']),int(n))
            if 'kick' not in E and g('action')=='Kick' and p[f'slots[{i}].action']!='Kick': E['kickstart']=(b,i)
            if 'fail' not in E and r['skillFails']!=p['skillFails'] and g('stirPause.readyTick')!=p[f'slots[{i}].stirPause.readyTick']: E['fail']=(b,i)
            if 'escape' not in E and g('role')=='Escaped' and p[f'slots[{i}].role']!='Escaped': E['escape']=(b,i)
        if 'kick' not in E and 'kickstart' in E and r['kicks']!=p['kicks']:
            E['kick']=(b,E['kickstart'][1],E['kickstart'][0])
    return d,E
if __name__=='__main__':
    for seed in range(1,40):
        s=stats(seed)
        if s['kicks']=='0' or s['skillFails']=='0' or int(s['escapedCount'])<1: continue
        d,E=find(seed)
        print(seed,s,sorted(E))
        if all(k in E for k in ('gather','drop','kick','fail','escape')): print('USE',seed); break
