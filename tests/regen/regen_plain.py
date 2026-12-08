# Finds the events of the plain-map scenarios (health, window, cabinet, barrier) for a seed, or None if one is missing
import sys
from trace import *
SC='scenes/tests/plain.scene'
def find(seed, until=9000):
    F=['vaults','catches']+slots('role','health','recover','action','actionTarget','moveTicks','cabinet','walking')+\
      [f'barriers[{i}].{f}' for i in range(3) for f in ('state','user')]+[f'cabinets[{i}].{f}' for i in range(6) for f in ('occupant','openedAt')]+\
      [f'windows[{i}].user' for i in range(3)]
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
                if k and k not in E: E[k]=(b,i,int(g('actionTarget')))
            if 'enter' not in E and p[f'slots[{i}].cabinet']=='4294967295' and g('cabinet')!='4294967295' and p[f'slots[{i}].action']=='Enter': E['enter']=(b,i,int(g('cabinet')))
            if 'leave' not in E and p[f'slots[{i}].cabinet']!='4294967295' and g('cabinet')=='4294967295' and p[f'slots[{i}].action']=='Leave' and g('role')=='Survivor': E['leave']=(b,i,int(p[f'slots[{i}].cabinet']))
            if g('action')=='Pass' and p[f'slots[{i}].action']!='Pass' and 'pass' not in E: E['pass']=(b,i,int(g('actionTarget')))
        if 'catch' not in E and r['catches']!=p['catches']:
            for i in range(8):
                if p[f'slots[{i}].action']=='Open': E['catch']=(b,i,int(p[f'slots[{i}].actionTarget']))
        for k in range(3):
            if 'raise' not in E and p[f'barriers[{k}].state']=='Down' and r[f'barriers[{k}].state']=='Raised': E['raise']=(b,k)
            if 'break' not in E and p[f'barriers[{k}].state']=='Raised' and r[f'barriers[{k}].state']=='Broken': E['break']=(b,k)
    # continuous heal of >= 31 ticks
    runs={}
    for t in ts:
        for i in range(8):
            if d[t][f'slots[{i}].action']=='Heal':
                key=(i,d[t][f'slots[{i}].actionTarget'])
                st=runs.setdefault(key,[t,t])
                if st[1]==t-1: st[1]=t
                elif st[1]!=t: runs[key]=[t,t]
                if runs[key][1]-runs[key][0]>=40 and 'heal' not in E: E['heal']=(runs[key][0]+5,i,int(key[1]))
    return d,E
need=['hit','down','vaultS','vaultT','enter','leave','catch','raise','break','pass','heal']
if __name__=='__main__':
    for seed in range(int(sys.argv[1]),int(sys.argv[2])):
        d,E=find(seed)
        miss=[k for k in need if k not in E]
        print(seed,'missing',miss,E)
        if not miss: break
