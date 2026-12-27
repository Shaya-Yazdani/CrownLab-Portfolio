"""Black-box tests with observed values and file preservation checks."""
import csv, pathlib, subprocess, sys, tempfile, os
exe=str(pathlib.Path(sys.argv[1]).resolve())
def run(*args): return subprocess.run([exe,*map(str,args)],encoding='utf-8',capture_output=True)
base=['solve','tournament','swap','32','21','100','35','.9','.15','2','3','42']
header='label,method,mutation,n,population,max_generations,budget,crossover,mutation_rate,elite,tournament,seed_start,repetitions\n'
valid=header+'A,tournament,swap,4,21,100,300,.9,.15,2,3,42,2\nB,random,swap,4,21,100,300,.9,.15,2,3,42,2\n'
checks=[]
def test(id,desc,actual,ok):
    checks.append(bool(ok));print(f'{id} | {desc} | {actual} | {"PASS" if ok else "FAIL"}')
def rejected(id,desc,*args):
    r=run(*args);test(id,desc,f'exit={r.returncode}',r.returncode!=0)
with tempfile.TemporaryDirectory() as d:
    p=pathlib.Path(d);log=p/'one.csv'
    r=run(*base,log); rows=list(csv.DictReader(log.open(encoding='utf-8',newline=''))) if log.exists() else [];last=rows[-1]['evaluations'] if rows else None; failure='UNSUCCESSFUL SEARCH' in r.stdout
    test('T24','CLI log and exact budget: last evaluation=35',f'exit={r.returncode}; last evaluations={last}; unsuccessful={failure}',r.returncode==0 and last=='35' and failure)
    rejected('T25','invalid unsigned input returns error',*base[:3],'-1',*base[4:])
    rejected('T26','NaN probability rejected',*base[:7],'nan',*base[8:])
    rejected('T27','missing output directory rejected',*base,p/'missing'/'log.csv')
    conf=p/'conf.csv';out=p/'out.csv'; logs=p/'logs';logs.mkdir();conf.write_text(valid,encoding='utf-8')
    r=run('batch',conf,out,logs);data=list(csv.DictReader(out.open(encoding='utf-8',newline=''))) if out.exists() else [];seeds=[x['seed'] for x in data];nl=len(list(logs.glob('*.csv')))
    test('T28','batch four rows and four logs, reproducible seed list',f'exit={r.returncode}; rows={len(data)}; logs={nl}; seeds={seeds}',r.returncode==0 and len(data)==4 and nl==4 and seeds==['42','43','42','43'])
    before=out.read_bytes();conf.write_text(header+'broken,row\n',encoding='utf-8')
    r=run('batch',conf,out,logs);same=out.read_bytes()==before
    test('T29','malformed batch rejected without replacing prior results',f'exit={r.returncode}; output unchanged={same}',r.returncode!=0 and same)
    rejected('T30','unknown command rejected','unknown')
    rejected('T31','missing batch input rejected','batch',p/'missing.csv',out,logs)
    conf.write_text(valid,encoding='utf-8');original=conf.read_bytes();fresh=p/'fresh';fresh.mkdir()
    r=run('batch',conf,out,p/'missing');same=out.read_bytes()==before;tmp=pathlib.Path(str(out)+'.tmp').exists()
    test('T36','missing log directory preserves old results',f'exit={r.returncode}; output unchanged={same}; temp remains={tmp}',r.returncode!=0 and same and not tmp)
    alias=str(p)+'/./conf.csv';r=run('batch',conf,alias,fresh);same=conf.read_bytes()==original
    test('T37','aliased input/output rejected',f'exit={r.returncode}; input unchanged={same}; new logs={len(list(fresh.iterdir()))}',r.returncode!=0 and same and not list(fresh.iterdir()))
    oldlog=logs/'A_N4_seed43.csv';freshlog=fresh/oldlog.name;freshlog.write_bytes(b'keep existing log');r=run('batch',conf,out,fresh);same=out.read_bytes()==before;names=sorted(x.name for x in fresh.iterdir());preserved=freshlog.read_bytes()==b'keep existing log'
    test('T38','late log collision rolls back new logs and preserves prior data',f'exit={r.returncode}; output unchanged={same}; old log unchanged={preserved}; remaining logs={names}',r.returncode!=0 and same and preserved and names==[oldlog.name])
    freshlog.unlink();tmpfile=pathlib.Path(str(out)+'.tmp');tmpfile.write_bytes(b'keep existing temp');r=run('batch',conf,out,fresh);preserved=tmpfile.read_bytes()==b'keep existing temp'
    test('T39','existing temporary file never truncated',f'exit={r.returncode}; temp unchanged={preserved}; output unchanged={out.read_bytes()==before}',r.returncode!=0 and preserved and out.read_bytes()==before);tmpfile.unlink()
    conf.write_text(valid+valid.splitlines()[1].replace('A,','a,',1)+'\n',encoding='utf-8');r=run('batch',conf,out,fresh)
    test('T40','case-insensitive duplicate label rejected',f'exit={r.returncode}; output unchanged={out.read_bytes()==before}',r.returncode!=0 and out.read_bytes()==before)
    conf.write_text(valid,encoding='utf-8');r=run('batch',conf,out,fresh);data=list(csv.DictReader(out.open(encoding='utf-8',newline='')));times=[float(x['wall_seconds']) for x in data]
    test('T41','successful replacement publishes complete results with wall time',f'exit={r.returncode}; rows={len(data)}; wall_seconds={times}',r.returncode==0 and len(data)==4 and all(t>=0 for t in times))
    # Output path itself equals a not-yet-existing generated log.
    another=p/'another';another.mkdir();outalias=another/'A_N4_seed42.csv';r=run('batch',conf,outalias,another)
    test('T42','result path cannot become its own log',f'exit={r.returncode}; output exists={outalias.exists()}; entries={len(list(another.iterdir()))}',r.returncode!=0 and not list(another.iterdir()))
print(f'CLI TOTAL | {sum(checks)} passed | {len(checks)-sum(checks)} failed')
sys.exit(not all(checks))
