import subprocess, re, collections, os, sys
GAME=os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
EXE=os.path.join(GAME, 'build', 'linux', 'Release', 'bin', 'FuseTag_headless' + ('.exe' if sys.platform == 'win32' else ''))
TMP=os.path.join(GAME, 'build', f'regen.{os.getpid()}.scenario') # one file per process: searches can run side by side
def trace(scene, seed, ticks, fields):
    L=[f'seed {seed}']
    if scene: L.append(f'scene {scene}')
    for t in ticks:
        for f in fields: L.append(f'tick {t} {f} == 0')
    open(TMP,'w').write('\n'.join(L)+'\n')
    subprocess.run([EXE,'--test',TMP,'--update-expected'],cwd=GAME,capture_output=True)
    d=collections.defaultdict(dict)
    for l in open(TMP):
        m=re.match(r'tick (\S+) (\S+) == (.*?)( \(cannot read the expected value\))?$',l.rstrip('\n'))
        if m: d[int(m[1]) if m[1].isdigit() else m[1]][m[2]]=m[3]
    return d
def slots(*names): return [f'slots[{i}].{n}' for i in range(8) for n in names]
