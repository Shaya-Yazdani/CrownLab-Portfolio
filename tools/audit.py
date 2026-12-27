"""Validate the frozen baseline, then optionally check a fresh or saved batch."""
import argparse, csv, io, math, pathlib, subprocess, tempfile
from collections import defaultdict
ROOT = pathlib.Path(__file__).resolve().parents[1]
RAW = ROOT / 'experiments/raw_results'
CONFIG = 'label,method,mutation,n,population,max_generations,budget,crossover,mutation_rate,elite,tournament,seed_start,repetitions'.split(',')
RESULT = CONFIG[:-2] + 'seed,solved,reason,best_conflicts,generations,evaluations,cpu_seconds,evals_to_solution,chromosome,wall_seconds'.split(',')
SUMMARY = 'n,label,runs,successes,success_pct,mean_evals_success,sd_evals_success,mean_cpu_seconds,sd_cpu_seconds,mean_wall_seconds,sd_wall_seconds,mean_conflicts_failure,sd_conflicts_failure'.split(',')
PROGRESS = 'generation,best,average,worst,evaluations,phase,individuals,best_so_far'.split(',')
TIMES = ('cpu_seconds', 'wall_seconds')

def require(ok, message):
    if not ok:
        raise AssertionError(message)

def normalized_csv(path):
    """Preserve every byte except the CR in a CRLF pair, including final LF."""
    data = path.read_bytes().replace(b'\r\n', b'\n')
    require(b'\r' not in data, f'{path}: unexpected bare CR')
    return data

def read(path, schema):
    # The C exporter writes unquoted scalar fields. DictReader alone would
    # skip blank records and could silently collapse duplicate column names.
    text = normalized_csv(path).decode('utf-8')
    rows = csv.reader(io.StringIO(text, newline=''), quoting=csv.QUOTE_NONE)
    header = next(rows, None)
    require(header == schema, f'{path}: unexpected CSV header {header!r}')
    records = []
    for line, row in enumerate(rows, 2):
        if len(row) != len(schema):
            raise AssertionError(f'{path}:{line}: expected {len(schema)} fields, got {len(row)}')
        records.append(dict(zip(schema, row)))
    return records

def check_times(row, where):
    for field in TIMES:
        try:
            value = float(row[field])
        except ValueError as exc:
            raise AssertionError(f'{where}: invalid {field} {row[field]!r}') from exc
        require(math.isfinite(value) and value >= 0, f'{where}: invalid {field} {value}')

def stats(values):
    if not values:
        return None, None
    avg = math.fsum(values) / len(values)
    sd = math.sqrt(math.fsum((v-avg)**2 for v in values)/(len(values)-1)) if len(values)>1 else None
    return avg, sd

def compare_number(actual, expected):
    return actual == '' if expected is None else actual != '' and abs(float(actual)-expected)<=0.00000051

def audit():
    configs = read(ROOT/'experiments/configurations/main.csv', CONFIG)
    records = read(RAW/'results.csv', RESULT)
    summary = read(RAW/'summary.csv', SUMMARY)
    budgets = {4:5000, 8:15000, 16:40000, 32:80000}
    methods = {'A':('tournament', .15), 'B':('rank', .15), 'C':('tournament', .05), 'D':('tournament', .35), 'R':('random', .15)}
    cells = {(n,label) for n in budgets for label in methods}
    require(len(configs)==20 and {(int(c['n']),c['label']) for c in configs}==cells, 'configuration grid')
    fields = ['method','mutation','n','population','max_generations','budget','crossover','mutation_rate','elite','tournament']
    expected={}
    for c in configs:
        n, label = int(c['n']), c['label']
        require((c['method'],float(c['mutation_rate']))==methods[label], 'selection/mutation isolation')
        require(c['mutation']=='swap' and int(c['population'])==80 and int(c['elite'])==2 and int(c['tournament'])==3 and float(c['crossover'])==.9, 'fixed GA settings')
        require(int(c['budget'])==budgets[n] and int(c['max_generations'])==100000, 'matched budgets and generation cap')
        require(int(c['max_generations'])*(int(c['population'])-int(c['elite']))+int(c['population'])>=budgets[n], 'nonbinding generation cap')
        require(int(c['seed_start'])==20261214 and int(c['repetitions'])==10, 'seed rule')
        for seed in range(20261214,20261224): expected[n,label,seed]=c
    print('PASS: 20 configuration cells, 200 distinct run keys, matched budgets and seeds; A/B and A/C/D isolate intended factors.')
    seen=set(); groups=defaultdict(list); log_names=set(); count=0; init_success=0; partial_success=0
    for r in records:
        n,label,seed=int(r['n']),r['label'],int(r['seed']); key=n,label,seed
        require(key in expected and key not in seen, f'run key {key}');seen.add(key)
        c=expected[key]
        for f in fields:
            a,b=r[f],c[f]
            require(float(a)==float(b) if f in ('mutation_rate','crossover') else a==b, f'configuration mismatch {key} {f}')
        b=list(map(int,r['chromosome'].split())); require(len(b)==n and set(b)==set(range(n)), f'permutation {key}')
        # Independent diagonal occupancy counts: sum choose(count,2), not the C pair loop.
        down,up=defaultdict(int),defaultdict(int)
        for col,row in enumerate(b):down[row-col]+=1;up[row+col]+=1
        conflicts=sum(k*(k-1)//2 for k in (*down.values(),*up.values()))
        solved=r['solved']=='1'; e=int(r['evaluations']); g=int(r['generations']); budget=int(r['budget'])
        require(r['solved'] in ('0','1') and conflicts==int(r['best_conflicts']) and solved==(conflicts==0),f'fitness/solution {key}')
        require(0<e<=budget, f'budget {key}')
        check_times(r, key)
        require((r['reason']=='solution' and int(r['evals_to_solution'])==e) if solved else (r['reason']=='evaluation_limit' and e==budget and r['evals_to_solution']==''),f'outcome {key}')
        name=f'{label}_N{n}_seed{seed}.csv';log_names.add(name); logs=read(RAW/'logs'/name, PROGRESS)
        require(bool(logs), f'empty log {key}')
        prev_e=0; prev_global=10**9
        for i,x in enumerate(logs):
            ee,lo,hi,global_best,ind,gen=map(int,(x['evaluations'],x['best'],x['worst'],x['best_so_far'],x['individuals'],x['generation']))
            require(prev_e<ee<=budget and 0<=global_best<=prev_global and 0<=lo<=float(x['average'])<=hi<=n*(n-1)//2 and global_best<=lo,f'log invariant {key} row {i}')
            require(global_best!=0 or (solved and i==len(logs)-1), f'early zero {key}')
            phase=x['phase']; terminal=i==len(logs)-1
            if label=='R': require(len(logs)==1 and gen==0 and ind==1 and phase=='random_final' and g==0,f'random log {key}')
            else:
                require(gen==i, f'generation order {key}')
                if phase=='complete': require(ind==80 and ee-prev_e==(80 if i==0 else 78),f'complete count {key}')
                elif phase=='partial_initial':require(i==0 and terminal and 0<ind<80 and ee==ind,f'partial initial {key}')
                elif phase=='partial_final':require(i>0 and terminal and 2<ind<80 and ee-prev_e==ind-2,f'partial final {key}')
                else: raise AssertionError(f'phase {key}')
                if terminal:require(g==gen-(phase=='partial_final'), f'completed generations {key}')
            prev_e=ee;prev_global=global_best;count+=1
        require(prev_e==e and prev_global==conflicts, f'final log {key}')
        if solved and label!='R':
            if logs[-1]['generation']=='0':init_success+=1
            if logs[-1]['phase']=='partial_final':partial_success+=1
        groups[n,label].append(r)
    require(seen==set(expected) and len(records)==200 and {p.name for p in (RAW/'logs').glob('*.csv')}==log_names,'complete result/log coverage')
    print(f'PASS: 200 chromosomes independently verified by diagonal occupancy; {count:,} log rows checked; {init_success} GA solutions during initialization and {partial_success} during partial final generations.')
    require(len(summary)==20 and {(int(s['n']),s['label']) for s in summary}==cells, 'summary cells')
    for s in summary:
        rs=groups[int(s['n']),s['label']];yes=[int(r['evals_to_solution']) for r in rs if r['solved']=='1'];no=[int(r['best_conflicts']) for r in rs if r['solved']=='0'];times=[float(r['cpu_seconds']) for r in rs];wall=[float(r['wall_seconds']) for r in rs]
        require(int(s['runs'])==len(rs)==10 and int(s['successes'])==len(yes) and float(s['success_pct'])==100*len(yes)/len(rs),'success statistics')
        for vals,mean,sd in [(yes,'mean_evals_success','sd_evals_success'),(no,'mean_conflicts_failure','sd_conflicts_failure'),(times,'mean_cpu_seconds','sd_cpu_seconds'),(wall,'mean_wall_seconds','sd_wall_seconds')]:
            a,b=stats(vals);require(compare_number(s[mean],a) and compare_number(s[sd],b),f'summary {s["n"]}/{s["label"]} {mean}')
    print('PASS: all 20 summary rows recomputed; sample SD uses n-1; undefined means/SD are blank; time covers all runs; effort and failures are conditional.')
    return records,log_names

def compare_batch(directory, records, log_names, baseline=RAW):
    """Compare an independent batch against the records already validated by audit()."""
    results = directory / 'results.csv'
    fresh = read(results, RESULT)
    require(len(fresh) == len(records), f'{results}: expected {len(records)} rows, got {len(fresh)}')
    for line, (original, current) in enumerate(zip(records, fresh), 2):
        key = f"{original['label']}/{original['n']}/{original['seed']}"
        check_times(current, f'{results}:{line} {key}')
        for field in RESULT:
            if field not in TIMES and current[field] != original[field]:
                raise AssertionError(f'{results}:{line} {key} {field}: '
                                     f'expected {original[field]!r}, got {current[field]!r}')

    logs = directory / 'logs'
    names = {p.name for p in logs.iterdir() if p.suffix.lower() == '.csv'}
    require(names == log_names, f'{logs}: missing {sorted(log_names - names)}, '
                                f'unexpected {sorted(names - log_names)}')
    for name in sorted(log_names):
        expected = normalized_csv(baseline / 'logs' / name)
        actual = normalized_csv(logs / name)
        if expected != actual:
            index = next((i for i, (a, b) in enumerate(zip(expected, actual)) if a != b),
                         min(len(expected), len(actual)))
            line = expected.count(b'\n', 0, index) + 1
            raise AssertionError(f'{logs / name}:{line}: progress CSV differs at normalized byte {index}')
    print(f'PASS: {len(fresh)} records match in all {len(RESULT)-len(TIMES)} non-timing fields. '
          f'Both timers are finite and nonnegative. All {len(names)} progress logs match after '
          'CRLF-to-LF normalization only.')

def replay(exe,records,log_names):
    with tempfile.TemporaryDirectory() as d:
        p=pathlib.Path(d); (p/'logs').mkdir(); out=p/'results.csv'
        subprocess.run([str(exe.resolve()),'batch',str(ROOT/'experiments/configurations/main.csv'),str(out),str(p/'logs')],check=True)
        compare_batch(p, records, log_names)

if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--replay', type=pathlib.Path, metavar='EXE',
                      help='run a fresh C batch in a temporary directory')
    mode.add_argument('--compare', type=pathlib.Path, metavar='DIR',
                      help='verify a saved batch containing results.csv and logs/ without writing files')
    args = parser.parse_args()
    try:
        records, log_names = audit()
        if args.replay:
            replay(args.replay, records, log_names)
        elif args.compare:
            compare_batch(args.compare, records, log_names)
    except (AssertionError, ValueError, csv.Error, OSError, subprocess.CalledProcessError) as exc:
        parser.exit(1, f'FAIL: {exc}\n')
