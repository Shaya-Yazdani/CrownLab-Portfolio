# Sample input and test data
From the project directory, create a fresh `sample_logs` directory (`mkdir sample_logs`). Run:

```sh
./crownlab batch samples/single_run.csv sample_results.csv sample_logs
./crownlab batch samples/batch_small.csv small_results.csv sample_logs
./crownlab batch samples/edge_cases.csv edge_results.csv sample_logs
./crownlab batch samples/invalid_elite.csv invalid_results.csv sample_logs
./crownlab batch samples/invalid_syntax.csv invalid_results.csv sample_logs
```

Use `crownlab.exe` on Windows. The first three commands should succeed (1, 6, and 4 records respectively). `edge_cases.csv` includes N=1, impossible N=2/3 and a budget smaller than the population. The last two commands should fail without creating or replacing the results file. `docs/sample_run.txt` records the actual Linux verification. For a direct single run use `./crownlab solve tournament swap 8 80 100000 15000 .9 .15 2 3 20261214 demo.csv`.
