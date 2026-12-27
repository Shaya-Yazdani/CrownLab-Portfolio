# CrownLab
A C17 N-Queens algorithm research, benchmarking, and visualization project.

CrownLab is a CS3005 academic project. The required application is the compiled C command-line program; it searches for valid N-Queens boards using configurable genetic algorithms and a uniform random-search baseline. This public portfolio snapshot contains the reproducible technical core, small offline reference dashboard and archived experiment evidence. The `main` branch contains the reproducible C core; the optional V4 viewer is published separately on GitHub Pages.

**[Open the live CrownLab V4 demo](https://shaya-yazdani.github.io/CrownLab-Portfolio/)** — explore the recorded experiments and educational simulations in your browser. The demo does not execute the C solver. Its bundled dataset is ready to explore; optional CSV import accepts `experiments/configurations/main.csv`, `experiments/raw_results/results.csv` and the original per-run `logs/*.csv` files. Do not import the derived `summary.csv`.

## Build and run

Requirements: a C17 compiler (GCC or Clang), GNU Make, Python 3 for audit and tests, Node.js for the two dashboard rendering regression checks. The C solver does not need Python or Node.js.

**Windows PowerShell** (MinGW-w64 UCRT GCC and GNU Make on PATH):
```powershell
$strict = '-std=c17 -O2 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wtype-limits -Wformat=2 -Wcast-qual -Werror'
mingw32-make -B CC=gcc "CFLAGS=$strict" all
.\crownlab.exe --help
.\crownlab.exe solve tournament swap 8 80 2000 100000 0.9 0.15 2 3 42
mingw32-make -B CC=gcc "CFLAGS=$strict" test-all
py -3 -B tools/audit.py --replay .\crownlab.exe
```

If the Windows Python launcher is not available, give Make the actual interpreter command using its `PYTHON` variable; run the audit with that Python interpreter too. The Makefile uses the Windows wide entry point and links with `-municode`.

**Linux** (GCC/Clang, POSIX clocks, Python 3 and GNU Make):
```sh
make -B CC=gcc CFLAGS="-std=c17 -O2 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wtype-limits -Wformat=2 -Wcast-qual -Werror" all
./crownlab --help
./crownlab solve tournament swap 8 80 2000 100000 0.9 0.15 2 3 42
make -B CC=gcc CFLAGS="-std=c17 -O2 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wtype-limits -Wformat=2 -Wcast-qual -Werror" test-all
python3 -B tools/audit.py --replay ./crownlab
```

These Linux commands are reproduction instructions, not a claim of a fresh Linux runtime check. Use `make test` (or `mingw32-make test`) for C and Python tests when Node is unavailable; `test-all` includes Node. The previous Windows GCC 16.2 seeded N=8 example returned a validated solution after 4 completed generations and 424 evaluations; timings can vary. Always inspect your actual output.

## CLI

```text
crownlab solve METHOD MUTATION N POP GENS BUDGET CROSS MUT ELITE TOUR SEED [LOG.csv]
crownlab batch CONFIG.csv RESULTS.csv LOG_DIRECTORY
```

- Methods: tournament, rank, random; mutation: swap or inversion.
- N 1–128; N=1 trivial, N=2/3 mathematically impossible. POP 2–10000, GENS and BUDGET positive; CROSS and MUT finite probabilities in [0,1], ELITE in 0..POP-1, TOUR in 1..POP, SEED unsigned 64-bit integer. GA-specific fields are syntactically required but ignored in random search.
- A normal unsuccessful search is not proof of impossibility and returns exit status 0; nonzero indicates execution/configuration/I/O error.
- Optional single-solve log paths must be fresh: this command can replace a specified log. Batch requires a fresh results path and directory, preserves existing per-run logs and validates configuration before opening output.

Sample configuration and precise field order are available in [samples](samples/README.md) and [main configuration](experiments/configurations/main.csv). To run a new batch from the repository directory **without overwriting** reference data:

```powershell
$run = Join-Path 'local-runs' ([guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path "$run/logs" -ErrorAction Stop | Out-Null
.\crownlab.exe batch experiments/configurations/main.csv "$run/results.csv" "$run/logs"
if ($LASTEXITCODE -ne 0) { throw 'Batch failed' }
py -3 -B tools/audit.py --compare "$run"
```

On Linux, create a new directory such as `local-runs/demo/logs`, run `./crownlab batch experiments/configurations/main.csv local-runs/demo/results.csv local-runs/demo/logs` and `python3 -B tools/audit.py --compare local-runs/demo`. Use new output names for each run.

## Technical design

- Chromosome representation is a zero-based permutation, `board[column]=row`, so only diagonals need fitness evaluation. Fitness counts each attacking diagonal pair once. Separate O(N) occupancy validation checks row uniqueness and both diagonal families; pairwise fitness is O(N²).
- Fisher-Yates initialization uses seeded SplitMix64 and rejection sampling. Tournament selection samples with replacement and retains lower conflict counts; stable rank assigns weights P..1.
- Order Crossover (OX) copies an inclusive segment and fills unused numbers cyclically. Swap/inversion use distinct positions; mutation probability is per offspring. Elites reuse cached fitness, and chromosome copies own separate storage.
- Search stops at the first validated solution, evaluation budget or completed-generation limit. Partial-generation telemetry reflects actual individuals; generation 0 is initialization. Each new candidate is evaluated once. Random search uses independent permutations with the same budget and validator.
- CSV records include configuration, outcome, conflicts, generations, evaluations, chromosome and separate CPU/wall timing. Logs contain aggregate generation measurements, not intermediate chromosomes.

## Reproducible experiments

The [experiment plan](experiments/configurations/plan.md) and [main.csv](experiments/configurations/main.csv) specify four N values, four GA conditions and a random baseline, ten matched seeds per cell, and equal evaluation budgets at each N. The original frozen reference dataset includes [results.csv](experiments/raw_results/results.csv), [summary.csv](experiments/raw_results/summary.csv) and all 200 per-run logs. Do not overwrite it.

| N | A: tournament .15 | B: rank .15 | C: tournament .05 | D: tournament .35 | R: random |
|---:|---:|---:|---:|---:|---:|
| 4 | 10/10 | 10/10 | 10/10 | 10/10 | 10/10 |
| 8 | 10/10 | 10/10 | 10/10 | 10/10 | 10/10 |
| 16 | 6/10 | 2/10 | 3/10 | 8/10 | 0/10 |
| 32 | 6/10 | 0/10 | 3/10 | 8/10 | 0/10 |

136/200 successes (68%) include random search; the GA-only success rate was 116/160 (72.5%). D performed best for N=16 and N=32 in these trials; ten seeds per condition are limited and do not establish universal superiority. Evaluation-to-solution means exclude unsuccessful runs, failure conflict means exclude successes, and timing averages use all trials. Undefined statistics remain blank. Archived timings are historical measurements; deterministic replay comparison excludes timing.

`tools/audit.py` independently validates the stored data, checks log and summary invariants, and optionally compares a new batch. `tools/analyze.py` verifies the existing summary and regenerates the small self-contained [CrownLab_Dashboard.html](CrownLab_Dashboard.html) from genuine archived measurements using [its template](tools/dashboard_template.html). This reference HTML is retained because the existing Python/Node regression tests directly depend on it. It visualizes recorded data only; it does not execute C or reconstruct intermediate boards.

## Verification and scope

- Source, tests and original experiment inputs/results in this public core are selected from the verified technical project, with the algorithm unchanged.
- On 27 December 2026, Windows GCC strict test-all passed 71/71 checks, including Node dashboard regressions. A deterministic replay matched all 200 records in 19 non-timing fields, all 200 progress logs (40,484 data rows) and 20 recomputed summaries. Fresh Clang, sanitizer and Linux runtime checks were not part of that verification. A separate publication-staging rerun matched the same tests and non-timing results.
- The `gh-pages` branch serves the public V4 viewer and branding asset; `main` retains the technical core.
- AI assistance was used in this project.

## Repository layout

| Path | Purpose |
|---|---|
| `src/`, `include/`, `Makefile` | C implementation and build |
| `samples/`, `docs/sample_run.txt` | example inputs and prior sample execution evidence |
| `tests/` | C, Python and Node correctness and regression tests |
| `tools/audit.py`, `tools/analyze.py`, `tools/dashboard_template.html` | independent audit and reference visualization |
| `experiments/configurations/`, `experiments/raw_results/` | fixed experiment inputs, original results, summary and logs |
| `CrownLab_Dashboard.html` | small offline recorded-data reference required by tests |
