# One-cauldron scenarios (cauldron, escape; rules v3): find a seed with a missed check, a kick (a stirrer, if any, is knocked off), the cauldron
# finishing (one is needed here, so that powers the gates), a gate opened all the way and an escape through it
import sys
from trace import *
SC='scenes/tests/one_cauldron.scene'
G=os.path.join(GAME, 'tests') + '/'
U='4294967295'
def find(seed, until=21700):
    F=['kicks','skillFails','escapedCount','cauldronsDone','gatesPowered','collapse','matchEnd','cauldrons[0].user','cauldrons[0].progress']+\
      [f'gates[{k}].{f}' for k in range(2) for f in ('user','progress','open')]+slots('role','action','actionTarget','skillStart','stirPause.readyTick')
    d=trace(SC,seed,range(85,until),F); ts=sorted(d); E={}
    for a,b in zip(ts,ts[1:]):
        p,r=d[a],d[b]
        for i in range(8):
            g=lambda f,x=r: x[f'slots[{i}].{f}']
            if 'kickstart' not in E and g('action')=='Kick' and p[f'slots[{i}].action']!='Kick' and r['cauldrons[0].progress']!='0': E['kickstart']=(b,i)
            if 'fail' not in E and r['skillFails']!=p['skillFails'] and g('stirPause.readyTick')!=p[f'slots[{i}].stirPause.readyTick']: E['fail']=(b,i)
            if 'opening' not in E and g('action')=='Gate' and p[f'slots[{i}].action']!='Gate': E['opening']=(b,i,int(g('actionTarget')))
            if 'escape' not in E and g('role')=='Escaped' and p[f'slots[{i}].role']!='Escaped' and r['collapse']=='true': E['escape']=(b,i)
        if 'kick' not in E and 'kickstart' in E and r['kicks']!=p['kicks']:
            E['kick']=(b,E['kickstart'][1],E['kickstart'][0])
        if 'done' not in E and r['cauldronsDone']=='1' and p['cauldronsDone']=='0': E['done']=(b,)
        for k in range(2):
            if 'open' not in E and r[f'gates[{k}].open']=='true' and p[f'gates[{k}].open']=='false': E['open']=(b,k,int(p[f'gates[{k}].user']))
    return d,E
need=['fail','done','opening','open','escape']  # kicks: kick_rules on academy (write_oc.py), taggers here always have someone to chase
if __name__=='__main__':
    for seed in range(int(sys.argv[1]) if len(sys.argv)>1 else 1, int(sys.argv[2]) if len(sys.argv)>2 else 40):
        d,E=find(seed)
        miss=[k for k in need if k not in E]
        print(seed,'missing',miss,E)
        if not miss: print('USE',seed); break
