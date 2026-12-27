"""Exercise UTF-8 paths through the actual solve and batch command lines."""
import csv
from pathlib import Path
import subprocess
import sys
import tempfile


EXE = Path(sys.argv[1]).resolve()
CONFIG = (
    "label,method,mutation,n,population,max_generations,budget,crossover,"
    "mutation_rate,elite,tournament,seed_start,repetitions\n"
    "A,tournament,swap,4,21,100,300,.9,.15,2,3,42,2\n"
)
checks = []


def run(*args):
    return subprocess.run([str(EXE), *map(str, args)], capture_output=True, encoding="utf-8")


def rows(path):
    if not path.is_file():
        return []
    with path.open(encoding="utf-8", newline="") as stream:
        return list(csv.DictReader(stream))


def check(test_id, description, result, observation, passed):
    checks.append(passed)
    print(f"{test_id} | {description} | exit={result.returncode}, {observation} | "
          f"{'PASS' if passed else 'FAIL'}")


with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp) / "آزمایش با فاصله 🧪"
    root.mkdir()
    single = root / "گزارش تک.csv"
    result = run("solve", "tournament", "swap", 8, 80, 100000, 15000, ".9", ".15", 2, 3,
                 20261214, single)
    progress = rows(single)
    last = progress[-1]["evaluations"] if progress else None
    check("P01", "Unicode solve log", result, f"last evaluations={last}",
          result.returncode == 0 and last == "467" and progress[-1]["best_so_far"] == "0")

    config = root / "ورودی.csv"
    config.write_text(CONFIG, encoding="utf-8")
    original = config.read_bytes()
    out = root / "نتایج.csv"
    out.write_bytes(b"previous results")
    staged = Path(str(out) + ".tmp")
    logs = root / "لاگ ها"
    logs.mkdir()
    result = run("batch", config, out, logs)
    records = rows(out)
    names = sorted(p.name for p in logs.iterdir())
    check("P02", "Unicode batch and replacement", result,
          f"rows={len(records)}, logs={len(names)}, output path echoed={str(out) in result.stdout}",
          result.returncode == 0 and str(out) in result.stdout and not staged.exists()
          and [r["seed"] for r in records] == ["42", "43"]
          and names == ["A_N4_seed42.csv", "A_N4_seed43.csv"]
          and all(rows(logs / name)[-1]["evaluations"] == r["evaluations"]
                  for name, r in zip(names, records)))

    previous = out.read_bytes()
    fresh = root / "خروجی جدید"
    fresh.mkdir()
    alias = str(root) + "/./" + config.name
    result = run("batch", config, alias, fresh)
    preserved = config.read_bytes() == original
    check("P03", "Unicode input alias rejected", result, f"input preserved={preserved}",
          result.returncode == 1 and "different files" in result.stderr
          and preserved and not list(fresh.iterdir()) and not Path(str(config) + ".tmp").exists())

    collision = fresh / "A_N4_seed43.csv"
    collision.write_bytes(b"keep log")
    result = run("batch", config, out, fresh)
    preserved = out.read_bytes() == previous and collision.read_bytes() == b"keep log"
    check("P04", "Unicode rollback after second log collision", result,
          f"preserved={preserved}, remaining logs={len(list(fresh.iterdir()))}",
          result.returncode == 1 and "after 1 runs" in result.stderr and preserved
          and not staged.exists() and list(fresh.iterdir()) == [collision])

    collision.unlink()
    staged.write_bytes(b"keep temporary file")
    result = run("batch", config, out, fresh)
    preserved = staged.read_bytes() == b"keep temporary file" and out.read_bytes() == previous
    check("P05", "Unicode temporary file protected", result, f"preserved={preserved}",
          result.returncode == 1 and preserved and not list(fresh.iterdir()))
    staged.unlink()

    self_log = fresh / "A_N4_seed42.csv"
    result = run("batch", config, self_log, fresh)
    check("P06", "Unicode result and generated log alias", result,
          f"remaining files={len(list(fresh.iterdir()))}",
          result.returncode == 1 and "after 0 runs" in result.stderr and not list(fresh.iterdir()))

    target_dir = root / "پوشه"
    target_dir.mkdir()
    result = run("batch", config, target_dir, fresh)
    cleaned = not list(fresh.iterdir()) and not Path(str(target_dir) + ".tmp").exists()
    check("P07", "Unicode publish failure cleanup", result, f"cleaned={cleaned}",
          result.returncode == 1 and "Cannot publish results" in result.stderr
          and str(target_dir) in result.stderr and target_dir.is_dir() and cleaned)

    missing = root / "ناپیدا.csv"
    result = run("batch", missing, out, fresh)
    check("P08", "Unicode error path round trip", result, f"reported={str(missing) in result.stderr}",
          result.returncode == 1 and str(missing) in result.stderr and out.read_bytes() == previous
          and not staged.exists() and not list(fresh.iterdir()))

print(f"PATH TOTAL | {sum(checks)} passed | {len(checks) - sum(checks)} failed")
sys.exit(not all(checks))
