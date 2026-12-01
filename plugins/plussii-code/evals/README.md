# PlussII coding evaluations

Requests in plain words, the way people ask an assistant for PlussII code, each with the answer the program must print
(`tasks.json`), verified solutions (`reference/`), and a grader (`run_evals.py`).

```bash
python3 run_evals.py --pluss /path/to/plussii/bin/pluss                      # the reference solutions: all pass
python3 run_evals.py --pluss /path/to/plussii/bin/pluss --solutions attempt/ # an assistant's programs, <id>.cpp each
```

To measure an assistant, give it each task's `prompt`, save each program it writes as `<id>.cpp`, and grade the folder.
Run it with and without the PlussII plugin to see what the plugin changes. A task fails at `build` (it does not
compile, usually a name that does not exist), `run` (it stops with an error) or `answer` (it prints something else).
The names an assistant gets wrong point at documentation to improve, or at a name worth adding.
