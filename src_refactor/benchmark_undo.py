"""Run the Qt session undo benchmark after configuring xmake in release mode."""
import argparse
import json
import math
import os
from pathlib import Path
from statistics import median
import subprocess
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parent
binary = root / 'build/tests' / ('undo_benchmark.exe' if os.name == 'nt' else 'undo_benchmark')
cases = [(n, s, 'mixed') for n in (10, 50, 200, 500) for s in (1, 5)]
cases += [(50, s, mode) for s in (1, 5) for mode in ('rename', 'calculated')]
cases.append((47, 1, 'fixture'))


move_cases = [(50, 5, 'move'), (50, 5, 'move-calculated'), (47, 1, 'move-fixture'),
              (200, 5, 'move'), (500, 5, 'move')]


def summarize(runs):
    samples = [step for run in runs for step in run['samples']]
    rss = [r['rssFullKiB'] - r['rssBeforeKiB'] for r in runs
           if min(r['rssFullKiB'], r['rssBeforeKiB']) >= 0]
    print('  Serialized states (MiB):', round(median(r['allStatesBytes'] for r in runs) / 2**20, 3))
    print('  RSS change (MiB):', round(median(rss) / 1024, 3) if rss else 'unavailable')
    print('  operation     n    edit  commit    idle    undo  undo95    redo  redo95  read-U  read-R  post-U  post-R  (ms)')
    for op in ['all', *sorted({step['op'] for step in samples})]:
        rows = [step for step in samples if op == 'all' or step['op'] == op]
        values = []
        for key in ('edit', 'commit', 'idle', 'undo', 'redo', 'readUndo', 'readRedo',
                    'afterUndo', 'afterRedo'):
            timings = sorted(row[key] for row in rows)
            values.append(median(timings))
            if key in ('undo', 'redo'):
                values.append(timings[math.ceil(.95 * len(timings)) - 1])
        print(f'  {op:10s} {len(rows):4d}', *(f'{t:7.3f}' for t in values), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--repeats', type=int, default=1, help='Processes per case (48 edits each)')
    parser.add_argument('--output', type=Path, help='Save raw timings and memory readings as JSON')
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--local", action="store_true", help="Resize, measurement and mixed edits")
    group.add_argument('--moves', action='store_true', help='Only benchmark moving connected units')
    args = parser.parse_args()
    if args.repeats < 1:
        parser.error('--repeats must be positive')
    subprocess.run(['xmake', 'build', '-P', '.', 'undo_benchmark'], cwd=root, check=True)
    results = []
    selected = move_cases if args.moves else cases
    if args.local:
        selected = [(n, 5, mode) for n in (50, 200) for mode in ("resize", "measure", "mixed")]
    for units, scenarios, mode in selected:
        runs = []
        for _ in range(args.repeats):
            with TemporaryDirectory() as sandbox:
                env = dict(os.environ, QT_QPA_PLATFORM='offscreen', XDG_CONFIG_HOME=sandbox,
                           XDG_DATA_HOME=sandbox, QT_HASH_SEED='0')
                raw = subprocess.check_output([binary, str(units), str(scenarios), mode, '48'],
                                              cwd=root, env=env, timeout=300)
            runs.append(json.loads(raw))
        results.extend(runs)
        print(f'{units} units, {scenarios} scenarios, {mode}, Qt {runs[0]["qt"]}')
        summarize(runs)
    if args.output:
        args.output.write_text(json.dumps(results, indent=2) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()
