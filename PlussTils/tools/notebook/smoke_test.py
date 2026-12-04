"""Run the PlussII notebook kernel end to end and check what a user would see.

    python3 smoke_test.py /path/to/plussii-download [--clang-repl path]

It registers the kernel in a temporary Jupyter folder, starts it, runs cells and checks the output:
state kept between cells, a name defined again, a table and a plot shown inline, help from the bundled
documentation, a crash that restarts the engine, an interrupt and a compile error that do not.
Exit status 0 means every check passed.
"""
import argparse
import os
import queue
import subprocess
import sys
import tempfile
import threading

HERE = os.path.dirname(os.path.abspath(__file__))
failures = []


def check(name, ok, detail=""):
    print(("ok   " if ok else "FAIL ") + name + ("" if ok else "  -- " + str(detail)[:300]), flush=True)
    if not ok:
        failures.append(name)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("prefix")
    parser.add_argument("--clang-repl", default=None)
    parser.add_argument("--use-installed", action="store_true", help="test the kernel that is already registered (from pluss kernel install)")
    args = parser.parse_args()
    if not args.use_installed:
        os.environ["JUPYTER_DATA_DIR"] = tempfile.mkdtemp(prefix="pluss_jupyter_")
    cmd = [sys.executable, os.path.join(HERE, "install_kernel.py"), "--prefix", args.prefix]
    if args.clang_repl:
        cmd += ["--clang-repl", args.clang_repl]
    if not args.use_installed:
        installed = subprocess.run(cmd, capture_output=True, text=True)
        print(installed.stdout, installed.stderr)
        check("kernel installs", installed.returncode == 0, installed.stderr)
        if installed.returncode != 0:
            return 1

    # The kernel writes what it sends to the engine and gets back to this file; it is printed when a check fails.
    log = os.path.join(tempfile.mkdtemp(prefix="pluss_notebook_log_"), "engine.log")
    os.environ["PLUSS_NOTEBOOK_LOG"] = log

    from jupyter_client.manager import start_new_kernel

    # A project: headers in include/mylib/, their implementations in src/ (without the namespace folder, as projects do),
    # and the notebook in a folder below the top, so include/ is found by looking upward.
    project = tempfile.mkdtemp(prefix="pluss_notebook_project_")
    os.makedirs(os.path.join(project, "include", "mylib"))
    os.makedirs(os.path.join(project, "src"))
    os.makedirs(os.path.join(project, "notebooks"))
    km, kc = start_new_kernel(kernel_name="pluss", startup_timeout=600, cwd=os.path.join(project, "notebooks"))
    kc.kernel_info()
    info = kc.get_shell_msg(timeout=60)["content"].get("language_info", {})
    check("the kernel reports the language its registration declares", info.get("name") == "cpp", info)

    def show_log():
        if os.path.exists(log):
            # What the kernel and the compile engine said to each other, so a failure on one machine can be read.
            lines = open(log, errors="replace").read().splitlines()
            print("---- engine log (last %d of %d lines) ----" % (min(len(lines), 150), len(lines)))
            print("\n".join(line[:400] for line in lines[-150:]), flush=True)

    def run(code, timeout=300):
        mid = kc.execute(code)
        seen = {"text": "", "err": "", "mime": [], "error": None}
        while True:
            try:
                m = kc.get_iopub_msg(timeout=timeout)
            except queue.Empty:
                # The cell never finished: say which one and what the engine was doing, then stop.
                check("a cell finishes within %d s" % timeout, False, code)
                show_log()
                km.shutdown_kernel(now=True)
                sys.exit(1)
            if m["parent_header"].get("msg_id") != mid:
                continue
            t, c = m["msg_type"], m["content"]
            if t == "stream":
                seen["err" if c["name"] == "stderr" else "text"] += c["text"]
            elif t == "display_data":
                seen["mime"] += list(c["data"])
            elif t == "error":
                seen["error"] = c["evalue"]
                seen["traceback"] = "\n".join(c.get("traceback", []))
            elif t == "status" and c["execution_state"] == "idle":
                return seen

    try:
        r = run("double square(double v) { return v * v; }")
        check("a function is defined", r["error"] is None, r["err"])
        r = run("std::cout << square(3) << std::endl;")
        check("a later cell uses it", r["text"].strip() == "9", r)
        run("double square(double v) { return v * v * 10; }")
        r = run("std::cout << square(2) << std::endl;")
        check("a function defined again replaces it", r["text"].strip() == "40", r)
        run("struct Point { double x, y; };")
        run("struct Point { double x, y, z; };")
        r = run("Point q{1, 2, 3}; std::cout << q.z << std::endl;")
        check("a type defined again replaces it", r["text"].strip() == "3", r)
        # The edit-and-run-again flow: change a type and run the cell that makes the object again, twice.
        run("struct Box { int w; };\nBox box{1};")
        r = run("struct Box { int w; int h = 5; };\nBox box{2};\nstd::cout << box.w + box.h << std::endl;")
        check("a type defined again with a variable of it declared again in the same cell", r["text"].strip() == "7", r)
        r = run("struct Box { int w; int h = 5; int d = 7; };\nBox box{3};\nstd::cout << box.w + box.h + box.d << std::endl;")
        check("and once more", r["text"].strip() == "15", r)
        r = run("struct Box { int w; };\nBox box{3};\nstd::cout << box.nope << std::endl;")
        check("a real error in such a cell is still reported", r["error"] and "nope" in r["error"], r)
        run("auto v = 1;")
        run("auto v = 2;")
        r = run("std::cout << v << std::endl;")
        check("a variable defined again is rebound", r["text"].strip() == "2", r)
        r = run("int broken = ;")
        check("a compile error is reported", r["error"] is not None, r)
        check("it names the user's line and shows no internal call",
              "int broken = ;" in r.get("traceback", "") and "pluss::nb::show" not in r.get("traceback", ""), r)
        r = run("an_undeclared_name")
        check("an undeclared name on the last line is shown as the user wrote it",
              r["error"] is not None and "an_undeclared_name" in r.get("traceback", "") and "pluss::nb::show" not in r.get("traceback", ""), r)
        r = run("std::cout << v << std::endl;")
        check("the engine survives a compile error", r["text"].strip() == "2", r)
        # A cell that does not compile after one that brought in new template code (a vector of pairs) used to break the
        # engine for good, so it waited forever; now it is checked first and never reaches the engine.
        run("std::vector<std::pair<std::string, pluss::kindle::Stream>> pairs_before;")
        r = run("std::vector<std::pair<std::string, pluss::scribble::Slot>> more;\nmore.reserve(not_declared_anywhere);", timeout=120)
        check("a cell that does not compile is reported, not waited on", r["error"] is not None and "not_declared_anywhere" in r.get("traceback", ""), r)
        r = run("std::cout << pairs_before.size() << std::endl;")
        check("and the engine keeps what earlier cells made", r["text"].strip() == "0", r)
        r = run("const double nan = 1.0;\nstd::vector<double> uses_it{nan, nan};", timeout=120)
        check("a name that clashes with a library's (nan) is reported, not waited on", r["error"] is not None and "nan" in r.get("traceback", ""), r)
        r = run('std::cout << "after a clash" << std::endl;')
        check("the next cell runs after it", r["text"].strip() == "after a clash", r)
        run("#include <pluss/tils/kit/datastore.h>")  # a notebook starts with <pluss/pluss.h> only, as a main.cpp would
        r = run('auto df = pluss::loader::datastore("sales").frame(); df')
        check("a table is shown inline", "text/html" in r["mime"], r)
        r = run("df.show();")
        check(".show() on a table goes inline", "text/html" in r["mime"], r)
        r = run('df.plot().line("month", "revenue").show();')
        check("a plot is shown inline as a picture when show() is called", "image/svg+xml" in r["mime"], r)
        r = run('df.plot().line("month", "revenue")')
        check("a plot left on the last line shows nothing and is not an error", not r["mime"] and r["error"] is None, r)
        r = run("df.head()")
        check("a frame a method returns (head) is shown as a table", "text/html" in r["mime"], r)
        run("#include <pluss/tils/kit/output.h>\npluss::tils::OutputEngine out_engine;")
        r = run('out_engine.writeln("written", 42)')
        check("a call that returns something that cannot be shown (writeln) prints its text and is not an error", r["error"] is None and "written 42" in r["text"], r)
        r = run("df.plot()")
        check("a builder on the last line (plot) is not an error", r["error"] is None, r)
        r = run("df.info()")
        check("a call that returns nothing (info) prints its text and is not an error", r["error"] is None and r["text"].strip() != "" and not r["mime"], r)
        r = run("#include <pluss/tils.h>", timeout=180)  # the whole PlussTils umbrella, which pulls the BI headers
        check("the PlussTils umbrella includes without an error", r["error"] is None, r)
        r = run('std::cout << pluss::timeline::make("2024-03-05").strftime("%Y") << std::endl;')
        check("a Timeline method is available in a cell", "2024" in r["text"], r)
        run("#include <pluss/tils/doc.h>")
        r = run('pluss::tils::doc("DataFrame");')
        check("doc() answers offline from the download", len(r["text"].strip()) > 50 and "not found" not in r["text"].lower(), r)
        run("int kept_through_an_error = 41;")
        # A cell run again that defines many names again (a simulation re-run with a new seed) runs and prints.
        many = "".join("double v%d = %d;\n" % (i, i) for i in range(30)) + "std::cout << v29 + SEED << std::endl;"
        run(many.replace("SEED", "1"))
        r = run(many.replace("SEED", "2"))
        check("a cell run again with many names runs and prints", r["text"].strip() == "31", r)
        r = run('throw std::runtime_error("boom from a cell");')
        check("an error a cell throws is shown with its own message", r["error"] is not None and "boom from a cell" in r.get("traceback", ""), r)
        r = run("pluss::series::arange(0.0, 6.0, 1.0).reshape({5});")
        check("a PlussII error at run time is shown with its message", r["error"] is not None and "must match" in r.get("traceback", ""), r)
        r = run("std::cout << kept_through_an_error + 1 << std::endl;")
        check("a cell that throws keeps the variables of earlier cells", r["text"].strip() == "42", r)
        r = run("int* n = nullptr; *n = 1;")
        check("a crash restarts the engine and says so", r["error"] is not None, r)
        r = run('std::cout << "alive" << std::endl;')
        check("the next cell runs after a crash", r["text"].strip() == "alive", r)
        run("int kept_through_a_stop = 7;")
        threading.Timer(5, km.interrupt_kernel).start()
        r = run("while (true) {}")
        check("a running cell can be interrupted", r["error"] is not None and "kept" in r["error"], r)
        r = run('std::cout << "alive2 " << kept_through_a_stop << std::endl;')
        check("the next cell runs after an interrupt, with the variables of earlier cells", r["text"].strip() == "alive2 7", r)
        def completions(text):
            """What the kernel offers at the end of `text` (the first request waits for the prelude's precompiled header)."""
            mid = kc.complete(text, len(text))
            while True:
                m = kc.get_shell_msg(timeout=600)
                if m["parent_header"].get("msg_id") == mid:
                    return m["content"]["matches"]

        r = run("#include <numeric>\n#include <vector>")
        r = run("std::vector<int> nums{1, 2, 3, 4}; auto total = std::accumulate(nums.begin(), nums.end(), 0); "
                "auto square_of = [](int x) { return x * x; }; std::cout << total << ' ' << square_of(5) << std::endl;")
        check("plain C++ runs, not only PlussII code", r["text"].strip() == "10 25", r)
        run("auto sv = pluss::make_series({1.0, 2.0, 3.0});")
        names = completions("std::cou")
        check("names complete", "cout" in names, names)
        check("a variable from an earlier cell completes", "sv" in completions("s"), "sv not offered")
        check("a dot offers the members of the variable", "sum" in completions("sv."), "sum not offered after sv.")
        run("sv")  # a cell that ends in a bare expression shows its value and declares nothing
        run("pluss::Series after_shown = pluss::make_series({4.0, 5.0});")
        check("a variable declared after a cell that only showed a value completes", "after_shown" in completions("after_s"), "after_shown not offered")
        check("and its members", "sum" in completions("after_shown."), "sum not offered after after_shown.")
        for seed in ("1.0", "1.0", "2.0"):  # one cell run three times, the last time edited
            run("auto rerun_p = pluss::make_series({%s, 3.0}).mean();" % seed)
        offered = completions('std::cout << "price: " << rerun_p.it')
        check("a cell run three times still offers its variable's members, mid-line", "item" in offered, offered)

        def hover(code):
            """What the kernel says about the end of `code`, as an editor asks for a suggestion's help."""
            mid = kc.inspect(code, len(code))
            while True:
                m = kc.get_shell_msg(timeout=120)
                if m["parent_header"].get("msg_id") == mid:
                    return m["content"]

        completions("sv.")
        r = hover("sv.sum")
        check("a member's help comes from the documentation", r.get("found") and "Series::sum" in r["data"].get("text/plain", ""), r)
        r = hover("no_such_name_anywhere")
        check("a name with no page has no help popup", not r.get("found"), r)

        # A notebook gives what a C++ script gives: include a header of your own, and its implementation is built.
        def write(relative, text):
            with open(os.path.join(project, relative), "w") as handle:
                handle.write(text)

        write("include/mylib/shape.h", "#pragma once\nint answer();\nstruct Box { int width; int height; };\ninline int area(const Box& b) { return b.width * b.height; }\n")
        write("src/shape.cpp", '#include "mylib/shape.h"\nint answer() { return 41; }\n')
        r = run('#include "mylib/shape.h"')
        check("a header in the project's include/ (above the notebook) is found, and its implementation in src/ is built", r["error"] is None, r)
        r = run("std::cout << answer() << ' ' << area(Box{3, 4}) << std::endl;")
        check("its functions can be used at once", r["text"].strip() == "41 12", r)
        r = run('#include "mylib/shape.h"\nstd::cout << "again" << std::endl;')
        check("including it again is harmless (#pragma once)", r["text"].strip() == "again" and r["error"] is None, r)
        r = run('#if 0\n#include "mylib/does_not_exist.h"\n#endif\nstd::cout << "skipped" << std::endl;')
        check("an include the preprocessor skips is not looked for (#if 0)", r["text"].strip() == "skipped" and r["error"] is None, r)
        write("src/shape.cpp", '#include "mylib/shape.h"\nint answer() { return 42; }\n')
        r = run("std::cout << answer() << std::endl;")
        check("an edited implementation is built and used by the next cell, without an include and without a restart", r["text"].strip() == "42", r)
        # A header that gained code (a new declaration, a new function) is read again by the next cell.
        write("include/mylib/shape.h", "#pragma once\nint answer();\nint twice(int);\nstruct Box { int width; int height; };\ninline int area(const Box& b) { return b.width * b.height; }\ninline int cube(int x) { return x * x * x; }\n")
        write("src/shape.cpp", '#include "mylib/shape.h"\nint answer() { return 42; }\nint twice(int x) { return 2 * x; }\n')
        r = run("std::cout << twice(21) << ' ' << cube(3) << std::endl;")
        check("a header that gained a declaration and an inline function is read again", r["text"].strip() == "42 27", r)
        # A header that changed lines the session already has cannot be applied: it says so at once and the session lives on.
        write("include/mylib/shape.h", "#pragma once\nint answer();\nint twice(int);\nstruct Box { int width; int height; int depth = 2; };\ninline int area(const Box& b) { return b.width * b.height; }\ninline int cube(int x) { return x * x * x; }\n")
        r = run("std::cout << 1 << std::endl;")
        check("a changed struct is refused at once with a restart hint", r["error"] and "Restart the kernel" in r["error"], r)
        r = run("std::cout << area(Box{3, 4}) << std::endl;")
        check("and the session goes on with the header it has", r["text"].strip() == "12" and r["error"] is None, r)
        write("include/mylib/guarded.h", "#ifndef MYLIB_GUARDED_H\n#define MYLIB_GUARDED_H\ninline int seven() { return 7; }\n#endif\n")
        r = run('#include "mylib/guarded.h"\nstd::cout << seven() << std::endl;')
        check("a header with an #ifndef guard works", r["text"].strip() == "7", r)
        write("include/mylib/guarded.h", "#ifndef MYLIB_GUARDED_H\n#define MYLIB_GUARDED_H\ninline int seven() { return 7; }\ninline int eight() { return 8; }\n#endif\n")
        r = run("std::cout << eight() << std::endl;")
        check("and one that gained a function is read again through its guard", r["text"].strip() == "8", r)
        # A header whose implementation does not exist: the function it declares is named in the message, not a silent restart.
        write("include/mylib/orphan.h", "#pragma once\nint orphan(int);\n")
        run('#include "mylib/orphan.h"')
        r = run("std::cout << orphan(1) << std::endl;")
        check("a function with no implementation is named in the message", r["error"] and "orphan(int)" in r["error"] and "Nothing defines" in r["error"], r)
        r = run("std::cout << 6 * 7 << std::endl;")
        check("and the engine works after it", r["text"].strip() == "42", r)
    finally:
        km.shutdown_kernel(now=True)
    print("%d check(s) failed" % len(failures))
    if failures:
        show_log()
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
