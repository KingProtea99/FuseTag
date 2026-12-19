#!/usr/bin/env python3
"""Bot self-play balance sweep: runs headless bot matches over many seeds for one or more tuning variants and prints per-variant stats (length = real round length from endTick, timeUp% = rounds that ran out the clock instead of ending with nobody left).

  python3 tests/balance/sweep.py --seeds 30                                    # baseline (assets/game.tuning)
  python3 tests/balance/sweep.py --seeds 30 --sweep brewTime=40,70,100         # one variant per value (a bare name is looked up in sim/tuning/: cauldron.brewTime)
  python3 tests/balance/sweep.py --seeds 20 --set taggerCount=3 --set hitCooldown=2   # one variant with several overrides
  options: --scene academy  --seconds 700 (cap: ticks run)  --jobs N  --first-seed 1  --csv out.csv

Needs a Release (or Headless) build of FuseTag_headless. Values are in the units of Tuning.h (seconds for Ticks fields). Bots only: results say
how the bots fare, so compare variants against the baseline instead of reading absolute numbers (docs: notes/IDEAS_AND_REPLAY_GOLDEN_2026-12-17.md).
"""
import argparse, collections, concurrent.futures, csv, os, re, statistics, subprocess, sys

GAME = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
EXE = os.path.join(GAME, 'build', 'linux', 'Release', 'bin', 'FuseTag_headless' + ('.exe' if sys.platform == 'win32' else ''))
OUT = os.path.join(GAME, 'build', 'sweep')
FIELDS = ['flow.phase', 'escapedCount', 'cauldronsDone', 'gatesPowered', 'collapse', 'hits', 'downs', 'swaps', 'kicks', 'matchEnd', 'roundStart', 'endTick', 'endReason']
TICK_RATE = 30  # const-ok: only turns tick counts into seconds for the report

def run_one(job):
    name, overrides, scene, seed, seconds, exe = job
    d = os.path.join(OUT, name)
    os.makedirs(d, exist_ok=True)
    tuning = os.path.join(d, 'variant.tuning')
    if not os.path.exists(tuning) or open(tuning).read() != '@format tuning 1\n' + ''.join(f'{k} {v}\n' for k, v in overrides):
        open(tuning, 'w').write('@format tuning 1\n' + ''.join(f'{k} {v}\n' for k, v in overrides))
    sc = os.path.join(d, f'seed{seed}.scenario')
    lines = [f'seed {seed}', f'scene scenes/{scene}.scene'] + [f'tick {seconds}s {f} == 0' for f in FIELDS]
    open(sc, 'w').write('\n'.join(lines) + '\n')
    subprocess.run([exe, '--test', sc, '--update-expected', '--tuning', tuning], cwd=GAME, capture_output=True)
    row = {'variant': name, 'seed': seed}
    for l in open(sc):
        m = re.match(r'tick \S+ (\S+) == (.*?)( \(cannot read the expected value\))?$', l.rstrip('\n'))
        if m: row[m[1]] = m[2]
    return row

def resolve_key(key):
    """A bare field name (brewTime) becomes its tuning path (cauldron.brewTime) using the group structs in source/sim/tuning/."""
    if '.' in key: return key
    d = os.path.join(GAME, 'source', 'sim', 'tuning')
    for f in sorted(os.listdir(d)):
        m = re.fullmatch(r'(\w+)Tuning\.h', f)
        if m and f != 'EngineTuning.h' and re.search(r'MEALKIT_FIELD\([^\n]*?,\s*' + re.escape(key) + r',', open(os.path.join(d, f), encoding='utf-8').read()):
            return m[1][0].lower() + m[1][1:] + '.' + key
    return key

def num(v):
    return {'true': 1, 'false': 0}.get(v, v) if not re.fullmatch(r'-?\d+(\.\d+)?', str(v)) else float(v)

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--seeds', type=int, default=30)
    ap.add_argument('--first-seed', type=int, default=1)
    ap.add_argument('--scene', default='academy')
    ap.add_argument('--seconds', type=int, default=700)
    ap.add_argument('--jobs', type=int, default=max(1, (os.cpu_count() or 2) - 2))
    ap.add_argument('--set', action='append', default=[], help='key=value override applied to every variant')
    ap.add_argument('--sweep', help='key=v1,v2,...: one variant per value')
    ap.add_argument('--exe', default=EXE)
    ap.add_argument('--csv', default='')
    a = ap.parse_args()
    if not os.path.exists(a.exe): sys.exit(f'Build first: {a.exe} not found')
    base = [(resolve_key(k), v) for k, v in (s.split('=', 1) for s in a.set)]
    variants = []
    if a.sweep:
        k, vs = a.sweep.split('=', 1)
        k = resolve_key(k)
        variants = [(f'{k}={v}', base + [(k, v)]) for v in vs.split(',')]
    else:
        variants = [('+'.join(f'{k}={v}' for k, v in base) or 'baseline', base)]
    jobs = [(re.sub(r'[^\w=.+-]', '_', n), o, a.scene, s, a.seconds, a.exe) for n, o in variants for s in range(a.first_seed, a.first_seed + a.seeds)]
    rows = []
    with concurrent.futures.ThreadPoolExecutor(a.jobs) as ex:
        for i, r in enumerate(ex.map(run_one, jobs), 1):
            rows.append(r)
            (sys.stderr.isatty() and print(f'\r{i}/{len(jobs)}', end='', file=sys.stderr, flush=True))
    print(file=sys.stderr)
    print(f'{"variant":<26}{"n":>4}{"reachedResults":>15}{"anyEscape%":>11}{"escaped":>9}{"cauldrons":>10}{"hits":>7}{"downs":>7}{"swaps":>7}{"length s":>10}{"timeUp%":>8}')
    for n, _ in variants:
        key = re.sub(r'[^\w=.+-]', '_', n)
        rs = [r for r in rows if r['variant'] == key and 'escapedCount' in r]
        if not rs: print(f'{n:<26}   0 (no results)'); continue
        m = lambda f: statistics.mean(num(r[f]) for r in rs)
        done = sum(r.get('flow.phase') == 'Results' for r in rs) / len(rs) * 100
        anyesc = sum(num(r['escapedCount']) >= 1 for r in rs) / len(rs) * 100
        print(f'{n:<26}{len(rs):>4}{done:>14.0f}%{anyesc:>10.0f}%{m("escapedCount"):>9.2f}{m("cauldronsDone"):>10.2f}{m("hits"):>7.1f}{m("downs"):>7.1f}{m("swaps"):>7.1f}{statistics.mean(num(r["endTick"]) - num(r["roundStart"]) for r in rs) / TICK_RATE:>10.0f}{sum(r.get("endReason") == "TimeUp" for r in rs) / len(rs) * 100:>7.0f}%')
    if a.csv:
        with open(a.csv, 'w', newline='') as f:
            w = csv.DictWriter(f, ['variant', 'seed'] + FIELDS); w.writeheader(); [w.writerow({k: r.get(k, '') for k in w.fieldnames}) for r in rows]
        print('wrote', a.csv)

if __name__ == '__main__':
    main()
