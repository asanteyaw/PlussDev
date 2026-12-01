"""Grade PlussII programs written for the tasks in tasks.json.

    python3 run_evals.py --pluss /path/to/plussii/bin/pluss [--solutions DIR] [--only 03-fill-missing ...] [--json out.json]

Each task is a request in plain words, the way a user asks an assistant, with the answer it must print. A solution is
DIR/<task id>.cpp, a complete program with int main(). Every solution is built with `pluss check --json` and, when it
builds, run with `pluss run`; a check passes when some line of the output holds all of the check's words and a number
within its tolerance of the expected one, so a table and "name: value" lines both count. The default DIR is
reference/, the verified solutions: run against them, every task passes, which shows the tasks and the grader agree.

To measure an assistant: give it each task's prompt (with the PlussII plugin or without), save each program it writes
as <id>.cpp in a folder, and run this on that folder. A task fails at "build" (it does not compile: often a name that
does not exist), at "run" (it stops with an error) or at "answer" (it prints something else).
"""
import argparse
import json
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
NUMBER = re.compile(r"[-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?")


def passes(check, output):
    words = [word.lower() for word in check["line"]]
    for line in output.splitlines():
        lowered = line.lower()
        if all(word in lowered for word in words):
            for text in NUMBER.findall(line):
                try:
                    if abs(float(text) - check["number"]) <= check["tolerance"]:
                        return True
                except ValueError:
                    continue
    return False


def grade(task, source, pluss):
    if not os.path.exists(source):
        return {"id": task["id"], "status": "missing", "detail": "no %s" % os.path.basename(source)}
    checked = subprocess.run([pluss, "check", source, "--json"], capture_output=True, text=True, timeout=1800)
    try:
        report = json.loads(checked.stdout)
    except json.JSONDecodeError:
        return {"id": task["id"], "status": "build", "detail": (checked.stdout + checked.stderr).strip()[-300:]}
    if not report.get("ok"):
        first = next((d["message"] for d in report.get("diagnostics", []) if d["severity"] == "error"), report.get("output", ""))
        return {"id": task["id"], "status": "build", "detail": first[:300]}
    ran = subprocess.run([pluss, "run", source], capture_output=True, text=True, timeout=600)
    if ran.returncode != 0:
        return {"id": task["id"], "status": "run", "detail": (ran.stderr or ran.stdout).strip()[-300:]}
    failed = [check for check in task["checks"] if not passes(check, ran.stdout)]
    if failed:
        wanted = "; ".join("%s %s" % (" ".join(c["line"]) or "a value", c["number"]) for c in failed)
        return {"id": task["id"], "status": "answer", "detail": "expected " + wanted, "output": ran.stdout[-500:]}
    return {"id": task["id"], "status": "pass", "detail": ""}


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--pluss", required=True, help="the pluss command of the PlussII download to test against")
    parser.add_argument("--solutions", default=os.path.join(HERE, "reference"))
    parser.add_argument("--only", nargs="*", default=None, help="task ids to grade (default: all)")
    parser.add_argument("--json", default=None, help="also write the results to this file")
    args = parser.parse_args()
    tasks = json.load(open(os.path.join(HERE, "tasks.json")))
    if args.only:
        tasks = [task for task in tasks if task["id"] in args.only]
    results = []
    for task in tasks:
        result = grade(task, os.path.join(args.solutions, task["id"] + ".cpp"), args.pluss)
        results.append(result)
        print("%-24s %-7s %s" % (result["id"], result["status"], result["detail"]), flush=True)
    passed = sum(1 for r in results if r["status"] == "pass")
    print("\n%d of %d tasks pass (%s)" % (passed, len(results), args.solutions))
    if args.json:
        json.dump(results, open(args.json, "w"), indent=2)
    return 0 if passed == len(results) else 1


if __name__ == "__main__":
    sys.exit(main())
