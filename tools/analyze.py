"""Analyze real C output; no solver or experiment simulation in Python."""
import csv, collections, statistics as st, pathlib, json
ROOT=pathlib.Path(__file__).resolve().parents[1]; RAW=ROOT/'experiments/raw_results'

def read_csv(path):
    with path.open(encoding='utf-8', newline='') as source:
        return list(csv.DictReader(source))

rows=read_csv(RAW/'results.csv')
assert len(rows)==200
sets=collections.defaultdict(list)
for r in rows:
    n=int(r['n']); b=list(map(int,r['chromosome'].split())); f=sum(abs(b[i]-b[j])==j-i for i in range(n) for j in range(i+1,n))
    assert sorted(b)==list(range(n)) and f==int(r['best_conflicts']) and (f==0)==(r['solved']=='1')
    assert int(r['evaluations'])<=int(r['budget']) and float(r['cpu_seconds'])>=0 and float(r['wall_seconds'])>=0
    assert (r['evals_to_solution']==r['evaluations']) if r['solved']=='1' else not r['evals_to_solution']
    assert r['solved']=='1' or (r['reason']=='evaluation_limit' and r['evaluations']==r['budget'])
    log=read_csv(RAW/'logs'/f"{r['label']}_N{n}_seed{r['seed']}.csv")
    assert int(log[-1]['evaluations'])==int(r['evaluations']) and int(log[-1]['best_so_far'])==f
    assert all(int(x['best'])<=float(x['average'])<=int(x['worst']) for x in log)
    sets[n,r['label']].append(r)
assert len(sets)==20
for n in (4,8,16,32):
    assert len({r['budget'] for (nn,_),rs in sets.items() if nn==n for r in rs})==1
    assert len({tuple(sorted(r['seed'] for r in rs)) for (nn,_),rs in sets.items() if nn==n})==1

def mean(a): return round(st.mean(a),6) if a else ''
def sd(a): return round(st.stdev(a),6) if len(a)>1 else ''
summary=[]
for (n,label),rs in sorted(sets.items()):
    assert len(rs)==10
    yes=[int(r['evaluations']) for r in rs if r['solved']=='1']; no=[int(r['best_conflicts']) for r in rs if r['solved']=='0']; times=[float(r['cpu_seconds']) for r in rs]; wall=[float(r['wall_seconds']) for r in rs]
    summary.append(dict(n=n,label=label,runs=len(rs),successes=len(yes),success_pct=len(yes)*10,mean_evals_success=mean(yes),sd_evals_success=sd(yes),mean_cpu_seconds=mean(times),sd_cpu_seconds=sd(times),mean_wall_seconds=mean(wall),sd_wall_seconds=sd(wall),mean_conflicts_failure=mean(no),sd_conflicts_failure=sd(no)))
# A published summary belongs to its original measurements. Never replace it.
target = RAW/'summary.csv'
if target.exists():
    expected = [{k: str(v) for k,v in row.items()} for row in summary]
    if read_csv(target) != expected:
        raise ValueError('Existing summary differs from results. Use a fresh analysis directory.')
else:
    with target.open('x', encoding='utf-8', newline='') as f:
        w=csv.DictWriter(f,fieldnames=summary[0]);w.writeheader();w.writerows(summary)
# Selected fixed seed for each condition: cumulative best observed, not interpolated beyond termination.
curves={}
for (n,l),rs in sets.items():
    r=rs[0]; log=read_csv(RAW/'logs'/f"{l}_N{n}_seed{r['seed']}.csv")
    curves[f'{n}-{l}']=[[int(x['evaluations']),int(x['best_so_far'])] for x in log]
# embed all data so the dashboard runs offline.
template=(ROOT/'tools/dashboard_template.html').read_text(encoding='utf-8')
payload=json.dumps(dict(rows=rows,summary=summary,curves=curves))
with (ROOT/'CrownLab_Dashboard.html').open('w', encoding='utf-8', newline='\n') as html:
    html.write(template.replace('/*DATA*/', payload))
print('Verified 200 chromosomes, budgets, final logs and 20 matched groups. Generated the UTF-8 dashboard.')
