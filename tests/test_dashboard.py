"""Regenerate the offline viewer in a Persian directory with Python UTF-8 mode off."""
import csv
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def check(identifier, description, observed, passed):
    print(f'{identifier} | {description} | {observed} | {"PASS" if passed else "FAIL"}')
    if not passed:
        raise AssertionError(identifier)


with tempfile.TemporaryDirectory() as tmp:
    copy = Path(tmp) / 'آزمایش نمایش'
    tools = copy / 'tools'
    tools.mkdir(parents=True)
    for name in ('analyze.py', 'dashboard_template.html'):
        shutil.copyfile(ROOT / 'tools' / name, tools / name)
    raw = copy / 'experiments' / 'raw_results'
    shutil.copytree(ROOT / 'experiments' / 'raw_results', raw)
    before = (raw / 'summary.csv').read_bytes()
    subprocess.run([sys.executable, '-X', 'utf8=0', '-B', str(tools / 'analyze.py')], check=True)
    page = (copy / 'CrownLab_Dashboard.html').read_text(encoding='utf-8')
    shipped = (ROOT / 'CrownLab_Dashboard.html').read_text(encoding='utf-8')
    check('D01', 'UTF-8 viewer regeneration in a Persian path',
          f'queen literals={page.count(chr(0x265b))}, matches shipped={page == shipped}',
          page == shipped and "d.textContent='♛'" in page and '\ufffd' not in page)

    data = json.loads(page.split('const data=', 1)[1].split(';const $=', 1)[0])
    with (raw / 'results.csv').open(encoding='utf-8', newline='') as stream:
        rows = list(csv.DictReader(stream))
    with (raw / 'summary.csv').open(encoding='utf-8', newline='') as stream:
        summary = list(csv.DictReader(stream))
    embedded_summary = [{k: str(v) for k, v in r.items()} for r in data['summary']]
    curves = {}
    for r in rows:
        if r['seed'] == '20261214':
            log = raw / 'logs' / f"{r['label']}_N{r['n']}_seed{r['seed']}.csv"
            with log.open(encoding='utf-8', newline='') as stream:
                curves[f"{r['n']}-{r['label']}"] = [
                    [int(x['evaluations']), int(x['best_so_far'])] for x in csv.DictReader(stream)]
    check('D02', 'Embedded rows, summary and curves match the frozen data',
          f'rows={len(rows)}, groups={len(summary)}, points={sum(map(len, curves.values()))}',
          len(rows) == 200 and len(summary) == len(curves) == 20 and data['rows'] == rows
          and embedded_summary == summary and data['curves'] == curves
          and (raw / 'summary.csv').read_bytes() == before)
