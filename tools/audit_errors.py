"""List the error messages of PlussII's checks that do not say how to fix what went wrong, most-used types first.

    python3 tools/audit_errors.py [--out docs/error_audit.md] [--json errors.json] [--top 60]

A user (or an assistant writing code for one) reads a failed check's message and must know what to do next. Every
PLUSS_CHECK and PLUSS_FAIL in the libraries' sources is read and its message sorted into three groups:

  fix       names the fix: "use ...", "call ...", "did you mean", "instead", "pass ...", "try ...", or the check passes
            the valid names (so the error says "Did you mean ..."), or the error adds the fix for its kind of message
  expected  says what was expected ("expected ...", "must ...", "requires ...") but not what to do
  bare      neither: only that something failed

The report ranks the files by how central their types are (Series, DataFrame and Shelf first, then the kindle and
scribble stacks and plots) and lists each one's bare and expected-only messages with their place, so the messages
people meet most are improved first.
"""
import argparse
import collections
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LIBRARIES = ["PlussQit", "PlussMic", "PlussMa", "PlussPl", "PlussTils", "PlussAI"]
CALL = re.compile(r"\bPLUSS_(CHECK|FAIL|FAIL_UNKNOWN)\s*\(")
# The endings for which the error itself adds what to do (pluss::exception::fix_for in PlussQit's Errors.h).
CENTRAL_FIX = ("undefined handle", ": undefined", "undefined Series", "undefined operand", "undefined catalog",
               "undefined registry", "undefined stream", "undefined slot", "undefined shelf", "undefined frame",
               "expected defined Series", "callback is empty", "predicate is empty", "fn is empty", "function is empty",
               "callback returned undefined", "is undefined", "lhs undefined", "rhs undefined", "dim out of range",
               "dimension out of range", "index out of range", "index out of bounds")
CENTRAL_FIX_PARTS = ("duplicate key '", "duplicate field '", "duplicate feature '", "duplicate output feature '",
                     "duplicate name '")
FIX = re.compile(r"\b(use|call|did you mean|instead|pass|try|set|give|add|remove|convert|rename|choose|see)\b", re.I)
EXPECTED = re.compile(r"\b(expected|expects|must|requires?|needs?|should|only|cannot|can't|not allowed|out of range|at least|at most)\b", re.I)
# Where the types people use most live: a file's place decides its rank.
WEIGHTS = [
    ("PlussQit/src/CodeM", 5, "Series"), ("PlussQit/include/pluss/codem", 5, "Series"),
    ("PlussMic/src/table", 5, "DataFrame / Shelf"), ("PlussMic/src/kindle", 4, "Catalog / Stream"),
    ("PlussMic/src/scribble", 4, "Registry / Slot"), ("PlussPl/", 4, "plots"),
    ("PlussQit/src/CodeN", 3, "Note"), ("PlussQit/src/CodeH", 3, "Timeline / Duration"),
    ("PlussMic/", 3, "PlussMic (other)"), ("PlussTils/", 2, "PlussTils"), ("PlussMa/", 2, "PlussMa"),
    ("PlussQit/", 2, "PlussQit (other)"), ("PlussAI/", 1, "PlussAI"),
]


def place(path):
    for prefix, weight, family in WEIGHTS:
        if path.startswith(prefix):
            return weight, family
    return 1, "other"


def arguments(text, start):
    """The text of a call's arguments, from just after its "(" to its matching ")" (strings and chars skipped)."""
    depth, i, quote = 1, start, None
    while i < len(text) and depth:
        c = text[i]
        if quote:
            if c == "\\":
                i += 1
            elif c == quote:
                quote = None
        elif c in "\"'":
            quote = c
        elif c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
        i += 1
    return text[start:i - 1]


def split_top(args):
    """The top-level comma-separated parts of an argument list."""
    parts, depth, quote, current = [], 0, None, ""
    i = 0
    while i < len(args):
        c = args[i]
        if quote:
            current += c
            if c == "\\" and i + 1 < len(args):
                current += args[i + 1]
                i += 1
            elif c == quote:
                quote = None
        elif c in "\"'":
            quote = c
            current += c
        elif c in "([{<" and not (c == "<" and depth == 0 and current.rstrip().endswith((" ", "<"))):
            depth += c in "([{"
            current += c
        elif c in ")]}":
            depth -= 1
            current += c
        elif c == "," and depth == 0:
            parts.append(current)
            current = ""
        else:
            current += c
        i += 1
    parts.append(current)
    return parts


def message_text(expression):
    """The words of a message expression: its string literals, with "…" where a value is put in."""
    pieces = re.findall(r'"((?:[^"\\]|\\.)*)"', expression)
    if not pieces:
        return ""
    text = "".join(pieces) if len(pieces) == 1 else "…".join(pieces)
    return " ".join(text.replace("\\n", " ").split())


def scan():
    found = []
    for library in LIBRARIES:
        for folder in ("src", "include"):
            base = os.path.join(ROOT, library, folder)
            for directory, _, files in os.walk(base):
                if "/test" in directory or "/third_party" in directory:
                    continue
                for name in files:
                    if not name.endswith((".cpp", ".h", ".hpp", ".inc")):
                        continue
                    path = os.path.join(directory, name)
                    text = open(path, encoding="utf-8", errors="replace").read()
                    for match in CALL.finditer(text):
                        if text[max(0, match.start() - 8):match.start()].strip().endswith("#define"):
                            continue
                        parts = split_top(arguments(text, match.end()))
                        macro = match.group(1)
                        expression = parts[1] if macro == "CHECK" and len(parts) > 1 else parts[0]
                        words = message_text(expression)
                        rel = os.path.relpath(path, ROOT)
                        # The valid names passed after the message: the error suggests the closest one.
                        suggests = macro == "FAIL_UNKNOWN" or len(parts) >= (4 if macro == "CHECK" else 3)
                        central = words.rstrip().endswith(CENTRAL_FIX) or any(p in words for p in CENTRAL_FIX_PARTS)
                        kind = ("fix" if suggests or central or FIX.search(words) else
                                "expected" if EXPECTED.search(words) else "bare")
                        weight, family = place(rel)
                        found.append({"file": rel, "line": text.count("\n", 0, match.start()) + 1, "message": words,
                                      "kind": kind, "weight": weight, "family": family})
    return found


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--out", default=None, help="write the report here (Markdown); default: print a summary")
    parser.add_argument("--json", default=None, help="also write every check and its group as JSON")
    parser.add_argument("--top", type=int, default=60, help="how many files to list in the report")
    args = parser.parse_args()
    found = scan()
    by_family = collections.defaultdict(collections.Counter)
    for item in found:
        by_family[(item["weight"], item["family"])][item["kind"]] += 1
    lines = ["# Error messages that do not name a fix", "",
             "Made by `tools/audit_errors.py`. %d checks: %d name the fix, %d say what was expected, %d are bare." % (
                 len(found), sum(i["kind"] == "fix" for i in found), sum(i["kind"] == "expected" for i in found),
                 sum(i["kind"] == "bare" for i in found)), "",
             "| types | checks | name the fix | expected only | bare |", "|---|---|---|---|---|"]
    for (weight, family), counts in sorted(by_family.items(), key=lambda kv: (-kv[0][0], kv[0][1])):
        total = sum(counts.values())
        lines.append("| %s | %d | %d | %d | %d |" % (family, total, counts["fix"], counts["expected"], counts["bare"]))
    files = collections.defaultdict(list)
    for item in found:
        if item["kind"] != "fix":
            files[item["file"]].append(item)
    ranked = sorted(files.items(), key=lambda kv: (-kv[1][0]["weight"], -len(kv[1]), kv[0]))
    lines += ["", "## Files to improve first", ""]
    for path, items in ranked[:args.top]:
        lines.append("### `%s` (%s, %d)" % (path, items[0]["family"], len(items)))
        lines.append("")
        for item in sorted(items, key=lambda i: i["line"]):
            lines.append("- line %d, %s: %s" % (item["line"], item["kind"], item["message"] or "(message built from values only)"))
        lines.append("")
    report = "\n".join(lines) + "\n"
    if args.out:
        open(args.out, "w").write(report)
        print("wrote %s" % args.out)
    print("\n".join(lines[2:8 + len(by_family)]))
    if args.json:
        json.dump(found, open(args.json, "w"), indent=1)
    return 0


if __name__ == "__main__":
    sys.exit(main())
