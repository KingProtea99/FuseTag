# Finds the events of the plain-map scenarios (health, window, barrier) for a seed, or None if one is missing
import sys
from trace import *
SC='scenes/tests/plain.scene'
def find(seed, until=9000):
    F=['vaults']+slots('role','health','recover','action','actionTarget','moveTicks','walking')+\
      [f'barriers[{i}].{f}' for i in range(3) for f in ('state','user')]+[f'windows[{i}].user' for i in range(3)]
    d=trace(SC,seed,range(85,until),F)
    ts=sorted(d); E={}
    for a,b in zip(ts,ts[1:]):
        p,r=d[a],d[b]
        for i in range(8):
            g=lambda f,x=r: x[f'slots[{i}].{f}']
            if 'hit' not in E and p[f'slots[{i}].health']=='Healthy' and g('health')=='Vulnerable': E['hit']=(b,i,g('recover'))
            if 'down' not in E and p[f'slots[{i}].health']=='Vulnerable' and g('health')=='Downed': E['down']=(b,i,g('recover'))
            if g('action')=='Vault' and p[f'slots[{i}].action']!='Vault':
                k='vaultS' if g('role')=='Survivor' and g('moveTicks')=='27' else 'vaultT' if g('role')=='Tagger' and g('moveTicks')=='51' else None
                n=27 if k=='vaultS' else 51
                whole=all(d.get(t,{}).get(f'slots[{i}].action')=='Vault' for t in range(b,b+n))  # not cut short by a hit
                if k and k not in E and whole: E[k]=(b,i,int(g('actionTarget')))
            if g('action')=='Pass' and p[f'slots[{i}].action']!='Pass' and 'pass' not in E: E['pass']=(b,i,int(g('actionTarget')))
        for k in range(3):
            if 'raise' not in E and p[f'barriers[{k}].state']=='Down' and r[f'barriers[{k}].state']=='Raised': E['raise']=(b,k)
            if 'break' not in E and p[f'barriers[{k}].state']=='Raised' and r[f'barriers[{k}].state']=='Broken': E['break']=(b,k)
    # a downed survivor left alone for 30 ticks: the timer runs down one a tick (no healing by others in rules v3)
    if 'down' in E:
        t0,i,_=E['down']
        if all(d.get(t,{}).get(f'slots[{i}].health')=='Downed' and d[t].get(f'slots[{i}].role')=='Survivor' for t in range(t0,t0+31)): E['alone']=(t0,i)
    return d,E
need=['hit','down','alone','vaultS','vaultT','raise','break','pass']
if __name__=='__main__':
    for seed in range(int(sys.argv[1]),int(sys.argv[2])):
        d,E=find(seed)
        miss=[k for k in need if k not in E]
        print(seed,'missing',miss,E)
        if not miss: break
