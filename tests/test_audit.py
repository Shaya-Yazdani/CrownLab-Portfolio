"""Check replay comparisons against temporary copies of two real V3 runs."""
import contextlib
import io
import pathlib
import sys
import tempfile

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / 'tools'))
import audit


def check(case, description, observed, passed):
    print(f'{case} | {description} | {observed} | {"PASS" if passed else "FAIL"}')
    if not passed:
        raise AssertionError(case)


def main():
    records = [r for r in audit.read(audit.RAW / 'results.csv', audit.RESULT)
               if r['label'] == 'A' and r['n'] == '8'][:2]
    names = {f"A_N8_seed{r['seed']}.csv" for r in records}
    with tempfile.TemporaryDirectory() as temp:
        batch = pathlib.Path(temp) / 'آزمایش مجدد'
        logs = batch / 'logs'
        logs.mkdir(parents=True)
        for name in names:
            source = audit.normalized_csv(audit.RAW / 'logs' / name)
            (logs / name).write_bytes(source.replace(b'\n', b'\r\n'))
        log = logs / sorted(names)[0]
        progress = log.read_bytes()
        results = batch / 'results.csv'
        header = ','.join(audit.RESULT)
        rows = []
        for record in records:
            changed = dict(record, cpu_seconds='0', wall_seconds='0.125')
            rows.append(','.join(changed[k] for k in audit.RESULT))
        csv_bytes = ('\r\n'.join([header, *rows]) + '\r\n').encode('utf-8')

        def compare(data=csv_bytes, trace=progress):
            results.write_bytes(data)
            log.write_bytes(trace)
            try:
                with contextlib.redirect_stdout(io.StringIO()):
                    audit.compare_batch(batch, records, names)
            except AssertionError as error:
                return str(error)
            return ''

        check('A01', 'Accept CRLF and new finite timings under a Persian path',
              '2 records and 2 logs', not compare() and log.read_bytes() == progress
              and results.read_bytes() == csv_bytes)

        changed_logs = [
            progress.replace(b'4.737500', b'4.737501', 1),
            progress.replace(b'best,', b'BEST,', 1),
            progress.replace(b',complete,', b', complete,', 1),
            progress[:-2],
            progress + b'\r\n',
        ]
        failures = sum('progress CSV differs' in compare(trace=trace) for trace in changed_logs)
        check('A02', 'Reject changed value, header, whitespace, final newline or blank row',
              f'{failures}/5 rejected', failures == 5)
        check('A03', 'Reject bare carriage returns', 'invalid separator',
              'bare CR' in compare(trace=progress.replace(b'\r\n', b'\r', 1)))

        second = logs / sorted(names)[1]
        moved = second.rename(batch / second.name)
        missing = second.name in compare()
        moved.rename(second)
        extra = logs / 'extra.csv'
        extra.write_bytes(progress)
        unexpected = extra.name in compare()
        extra.unlink()
        check('A04', 'Check progress log filename coverage',
              f'missing={missing}, extra={unexpected}', missing and unexpected)

        changed_fields = [k for k in audit.RESULT if k not in audit.TIMES]
        rejected = 0
        for field in changed_fields:
            values = rows[0].split(',')
            values[audit.RESULT.index(field)] += ' '
            changed = csv_bytes.replace(rows[0].encode(), ','.join(values).encode(), 1)
            rejected += f'{field}: expected' in compare(data=changed)
        check('A05', 'Compare every non-timing field exactly',
              f'{rejected}/19 changes rejected', rejected == len(changed_fields) == 19)

        malformed = [
            csv_bytes.replace(b'wall_seconds', b'cpu_seconds'),
            csv_bytes.replace(b'label,method', b'method,label'),
            csv_bytes.replace(b'\r\n', b'\r\n\r\n', 1),
            csv_bytes.replace(b'0.125\r\n', b'0.125,extra\r\n', 1),
        ]
        rejected = sum(bool(compare(data=data)) for data in malformed)
        check('A06', 'Reject duplicate or reordered columns, blank rows and extra fields',
              f'{rejected}/4 malformed files rejected', rejected == 4)

        bad_rows = [[rows[0]], rows * 2, rows[::-1], [rows[0], rows[0]]]
        rejected = sum(bool(compare(data=('\n'.join([header, *group]) + '\n').encode()))
                       for group in bad_rows)
        check('A07', 'Reject dropped, added, reordered and duplicated results',
              f'{rejected}/4 batches rejected', rejected == 4)

        rejected = 0
        for timer in audit.TIMES:
            for invalid in ('nan', 'inf', '-1', '', 'invalid'):
                values = rows[0].split(',')
                values[audit.RESULT.index(timer)] = invalid
                changed = csv_bytes.replace(rows[0].encode(), ','.join(values).encode(), 1)
                rejected += f'invalid {timer}' in compare(data=changed)
        check('A08', 'Require finite nonnegative CPU and wall measurements',
              f'{rejected}/10 invalid times rejected', rejected == 10)


if __name__ == '__main__':
    main()
