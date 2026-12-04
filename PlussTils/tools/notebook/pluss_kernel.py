"""A Jupyter kernel for PlussII C++ (prototype).

Each cell is C++ that is compiled and run by clang-repl, which keeps variables, functions and
includes alive from one cell to the next. The kernel starts clang-repl once, loads the PlussII
libraries into it, and sends it every cell followed by an end marker; what the cell prints comes
back as the cell's output. Tables and plots are returned as rich output:

    df                      // the last expression of a cell is shown
    pluss::nb::show(df);    // or show anything explicitly

The settings come from the environment, which `install_kernel.py` writes into the kernel's
kernel.json:

    PLUSS_CLANG_REPL   path to clang-repl
    PLUSS_SYSROOT      the SDK to compile against (macOS)
    PLUSS_INCLUDE      the PlussII include folder
    PLUSS_LIBRARY      one shared library holding PlussII (see make_library.py)
    PLUSS_EXTRA_FLAGS  anything else clang-repl should be told, e.g. -DACCELERATE_NEW_LAPACK
"""
import atexit
import ctypes
import hashlib
import os
import platform
import queue
import re
import shlex
import shutil
import signal
import subprocess
import sys
import time
import tempfile
import threading

from ipykernel.kernelbase import Kernel

END = "\x1e<<pluss-end>>"
MIME = "\x1e<<pluss-mime "

# What the kernel adds in front of the first cell. `pluss::nb::show` writes a rich value to the
# output as a marker line the kernel turns into a Jupyter display message.
# The library is built with these on (a CMake project gets them from the pluss target); without them the compiler sees
# Timeline and Duration without their methods, and PlussTils headers such as bi/studio.h fail to compile.
SURFACE_DEFINES = ["-DCODEH_ENABLE_TIMELINE_SURFACE", "-DCODEH_ENABLE_INDEX_ACCESSOR_SURFACE", "-DCODEH_ENABLE_DURATION_SURFACE"]

PRELUDE = r'''
#include <pluss/pluss.h>
#include <exception>
#include <iostream>
#include <type_traits>
namespace pluss::nb {
// An exception that escapes a cell ends the engine; before it does, its message (a PlussII error's what() is its
// traceback) is written behind a marker, so the kernel can show what went wrong instead of only that the engine stopped.
inline const bool uncaught_reported = [] {
  std::set_terminate([] {
    if (const auto error = std::current_exception()) {
      std::cerr << "\x1e<<pluss-uncaught>>";
      try {
        std::rethrow_exception(error);
      } catch (const std::exception& e) {
        std::cerr << e.what();
      } catch (...) {
        std::cerr << "an exception that is not a std::exception";
      }
      std::cerr << "\x1e<<pluss-uncaught-end>>" << std::flush;
    }
    std::abort();
  });
  return true;
}();
inline void emit(const std::string& mime, const std::string& body) {
  std::cout << "\x1e<<pluss-mime " << mime << " " << body.size() << ">>\n" << body << std::flush;
}
// What a cell's last value looks like, chosen once for every type, best first: a figure shows nothing (a figure appears
// only when its show() is called, as in a program), a table type is an HTML table (see
// pluss::table::display::NotebookTable: a frame and every frame a method returns, head() and describe() included),
// anything that prints is shown as the terminal shows it, and anything else is not shown at all.
struct as_nothing {};
struct as_text : as_nothing {};
struct as_table : as_text {};
struct as_figure : as_table {};
template <class T>
auto show_(T& figure, as_figure) -> decltype(figure.save_svg(std::string()), void()) {
  (void)figure;
}
template <class T>
  requires pluss::table::display::NotebookTable<std::remove_cvref_t<T>>
void show_(T& table, as_table) {
  emit("text/html", pluss::table::display::render_notebook_html(table));
}
template <class T>
auto show_(T& value, as_text) -> decltype(std::cout << value, void()) {
  std::cout << value << std::endl;
}
// A value with no way to be shown (an OutputEngine that writeln() returns for chaining, a plot builder, an accessor) is
// not shown: the cell runs, and what it printed along the way is its output, as it would be in a program.
template <class T>
void show_(T&, as_nothing) {}
template <class T>
void show(T&& value) {
  show_(value, as_figure{});
}
// A cell's last expression is sent as display(((expression), shown{})): a value meets this comma operator and is shown;
// an expression with no value (df.info() prints its report itself and returns nothing) meets the built-in comma and is
// only run. A lambda would say the same more plainly, but clang's interpreter cannot run one that returns a value here.
struct shown {};
template <class T>
shown operator,(T&& value, shown) {
  show(value);
  return {};
}
inline void display(shown) {}
}  // namespace pluss::nb
'''


class EngineStopped(RuntimeError):
    """The clang-repl process ended, for example because a cell crashed it; `report` is what it said before."""

    def __init__(self, report=""):
        super().__init__("the engine stopped")
        self.report = report


class EngineBroken(EngineStopped):
    """The engine is running but can no longer link what it compiles; `report` is what it said before that."""

    def __init__(self, report, detail=""):
        super().__init__(report)
        self.detail = detail  # everything the engine said, including the names it could not find


def missing_symbols(said):
    """What the JIT could not find, in words: the names it lists ("Symbols not found: [ a, b ]") demangled, with the usual cause."""
    found = re.search(r"Symbols not found: \[ (.*?) \]", said, re.S)
    if not found:
        return ""
    names = [n.strip() for n in found.group(1).split(",") if n.strip()]
    if any("emutls" in n for n in names):
        return ("This code uses a thread_local variable, which the notebook engine cannot run. Declare it in a .cpp file under src/ "
                "(next to the header that needs it) and reach it through a function.")
    try:
        demangled = subprocess.run(["c++filt"], input="\n".join(n[1:] if n.startswith("_") else n for n in names), text=True,
                                   capture_output=True, timeout=10).stdout.split("\n")
        shown = [d for d in demangled if d.strip()] or names
    except (OSError, subprocess.SubprocessError):
        shown = names
    listing = "; ".join(shown[:4]) + (" and %d more" % (len(shown) - 4) if len(shown) > 4 else "")
    return ("Nothing defines %s. A function a header of your own declares needs its implementation, in a .cpp beside the header or "
            "in src/ (named like the header, e.g. include/x/y.h and src/y.cpp); a library function needs the library's header included." % listing)


def number_end(code, i):
    """Where the number that starts at i ends, or None when none starts there. A number keeps its digit separators
    (10'000), exponents (1e-5) and suffixes (2.5f) together, so a separator is never read as the start of a character."""
    n = len(code)
    if not (code[i].isdigit() or (code[i] == "." and i + 1 < n and code[i + 1].isdigit())):
        return None
    j = i + 1
    while j < n and (code[j].isalnum() or code[j] in "._'" or (code[j] in "+-" and code[j - 1] in "eEpP")):
        j += 1
    return j


def rename_identifier(code, base, new):
    """Replace the identifier `base` by `new` in C++ code, leaving strings, characters and comments alone."""
    out, i, n = [], 0, len(code)
    while i < n:
        c = code[i]
        if code.startswith("//", i):
            j = code.find("\n", i)
            j = n if j < 0 else j
            out.append(code[i:j])
            i = j
        elif code.startswith("/*", i):
            j = code.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append(code[i:j])
            i = j
        elif number_end(code, i) is not None:
            j = number_end(code, i)
            out.append(code[i:j])
            i = j
        elif c in "\"'":
            j = i + 1
            while j < n and code[j] != c:
                j += 2 if code[j] == "\\" else 1
            out.append(code[i:j + 1])
            i = j + 1
        elif c.isalpha() or c == "_":
            j = i
            while j < n and (code[j].isalnum() or code[j] == "_"):
                j += 1
            word = code[i:j]
            out.append(new if word == base else word)
            i = j
        else:
            out.append(c)
            i += 1
    return "".join(out)


TYPE_DEFINITION = re.compile(r"\b(?:struct|class|union|enum(?:\s+class|\s+struct)?)\s+(\w+)\s*(?:final\s*)?(?::[^;{]*)?\{")
VERSION = re.compile(r"(\w+?)__v\d+\b")
# A cell run again defines its names again; that is renamed and retried. A name that clashes with a library's (a variable
# called `nan` beside the C library's nan()) is "a different kind of symbol": that is the user's error to see, not a rerun.
REDEFINED = re.compile(r"redefinition of '(\w+)'(?! as different kind of symbol)")
# What the engine says when its compiled code can no longer be linked (after a failed cell left half-made definitions): it
# will not finish the cell, so waiting for it would wait forever.
ENGINE_BROKEN = ("JIT session error", "Failed to materialize symbols")

# One line of the compiler's report that starts a diagnostic: "cell:1:17: error: use of undeclared identifier 'b'".
DIAGNOSTIC = re.compile(r"^(?P<file>\S[^:]*):(?P<line>\d+):(?P<column>\d+): (?P<kind>fatal error|error|warning|note): (?P<message>.*)$")
# What the kernel wraps a cell's last expression in so that it is shown; a reader never sees it. One that has no value
# (df.info() prints and returns void) is run instead of shown (see display() in the prelude).
SHOW_CALL = "pluss::nb::display((("
SHOW_END = "), pluss::nb::shown{}));"


def format_compile_error(report, code, sent, undef_lines, number):
    """The compiler's report as a traceback about the user's own code, in the style of a pluss::Error:

        Traceback (most recent call last):
          Cell [3], line 2
            auto y = f(x);
                       ^
        CompileError: use of undeclared identifier 'x'

    The compiler talks about the text the kernel sent, which can differ from what the user wrote (the last
    expression is wrapped in a call that shows it, a header may be undefined first), so each place is mapped back to
    the user's line and column. Returns (traceback text, message of the first error)."""
    user_lines = code.rstrip("\n").split("\n")
    sent_lines = sent.rstrip("\n").split("\n")
    wrapped = bool(sent_lines) and SHOW_CALL in sent_lines[-1] and SHOW_CALL not in user_lines[-1]

    def locate(line, column):
        """The user's line number, line text and 0-based column for a place in the text that was sent."""
        number_in_cell = line - undef_lines
        if not 1 <= number_in_cell <= len(user_lines):
            return None
        text = user_lines[number_in_cell - 1]
        offset = column - 1
        inside_wrapper = False
        if wrapped and number_in_cell == len(sent_lines):
            call = sent_lines[-1].find(SHOW_CALL)
            payload = call + len(SHOW_CALL)
            start = PlussKernel._last_statement_start(text)
            first = start + (len(text[start:]) - len(text[start:].lstrip()))
            if offset < call:
                pass
            elif offset < payload:
                offset = first  # inside the display wrapper: point at the expression it shows
                inside_wrapper = True
            else:
                offset = first + (offset - payload)
        return number_in_cell, text, max(0, min(offset, len(text))), inside_wrapper

    blocks, current = [], None
    for raw in report.split("\n"):
        found = DIAGNOSTIC.match(raw)
        if found:
            current = {"head": found, "rest": []}
            blocks.append(current)
        elif current is not None:
            current["rest"].append(raw)
    sections, first_message = [], ""
    for block in blocks:
        head = block["head"]
        kind, message = head.group("kind"), VERSION.sub(r"\1", head.group("message"))
        if kind != "note" and not first_message and kind != "warning":
            first_message = message
        place = locate(int(head.group("line")), int(head.group("column"))) if head.group("file") == "cell" else None
        if place is None:
            # Inside a header or somewhere the user did not write: the compiler's own words are all there is.
            lines = ["%s:%s:%s: %s: %s" % (head.group("file"), head.group("line"), head.group("column"), kind, message)]
            lines += [l for l in block["rest"] if l.strip()]
            sections.append("\n".join(lines))
            continue
        where, text, column, inside_wrapper = place
        if inside_wrapper:
            message = "this value cannot be displayed (%s)" % message
        label = {"error": "CompileError", "fatal error": "CompileError", "warning": "Warning", "note": "Note"}[kind]
        sections.append("\n".join([
            "  Cell [%d], line %d" % (number, where),
            "    " + text,
            "    " + " " * column + "^",
            "%s: %s" % (label, message),
        ]))
    if not sections:
        return report.strip(), first_message
    return "Traceback (most recent call last):\n" + "\n\n".join(sections), first_message


# One line of the compiler's code-completion report: "COMPLETION: sum : [#Series#]sum(<#int dim#>)".
COMPLETION = re.compile(r"^COMPLETION: (?P<name>\S+?)(?: : (?P<signature>.*))?$")
IDENTIFIER = re.compile(r"^[A-Za-z_]\w*$")
# A library header a cell includes (`#include <...>`): the kind the completer compiles once instead of on every request.
# A header in quotes is the user's own and may need what earlier cells defined, so it stays where it is.
LIBRARY_INCLUDE = re.compile(r"^\s*#\s*include\s*<[^>]+>\s*$")
# A header of the user's own: `#include "stochastic_vol/bs.h"`.
QUOTED_INCLUDE = re.compile(r'^\s*#\s*include\s*"([^"]+)"', re.M)
IMPLEMENTATION_SUFFIXES = (".cpp", ".cc", ".cxx")


SYSTEM_INCLUDE_DIRS = ("/usr/include", "/usr/local/include", "/opt/homebrew/include", "/opt/include")


def project_include(folder):
    """The project's include/ folder for a notebook or a program: the one in its own folder, or in the nearest folder
    above it that has one (the usual layout keeps include/ at the top and the notebooks and programs in folders below)."""
    folder = os.path.abspath(folder)
    for _ in range(8):
        include = os.path.join(folder, "include")
        if os.path.isdir(include) and include not in SYSTEM_INCLUDE_DIRS:
            return include
        parent = os.path.dirname(folder)
        if parent == folder:
            break
        folder = parent
    return None


def user_include_dirs(cwd=None):
    """The folders a notebook's own headers are looked for in, as a Python notebook finds the modules beside it: the
    notebook's folder, the project's include/ folder (in the notebook's folder or the nearest one above), and the folders
    named in PLUSS_INCLUDE_PATH (separated as PATH is)."""
    cwd = os.path.abspath(cwd or os.getcwd())
    wanted = [cwd, project_include(cwd)]
    wanted += [os.path.abspath(d) for d in os.environ.get("PLUSS_INCLUDE_PATH", "").split(os.pathsep) if d]
    wanted = [w for w in wanted if w]
    found, seen = [], set()
    for folder in wanted:
        real = os.path.realpath(folder)
        if os.path.isdir(folder) and real not in seen:
            seen.add(real)
            found.append(folder)
    return found


def include_flags(folders):
    return [flag for folder in folders for flag in ("-I", folder)]


DIRECTIVE = re.compile(r'\s*#\s*(?:define|undef|if|ifdef|ifndef|elif|else|endif|include\s*")')


def directives_of(text):
    """The lines of a cell that decide which files it includes: conditionals, macros and includes of the user's own
    headers. Asking the compiler about these alone is quick and applies its include rules to what the cell says."""
    kept = []
    for line in text.split("\n"):
        if DIRECTIVE.match(line):
            kept.append(line.rstrip("\\").rstrip())  # a continued line is cut: its body does not matter here
    return "\n".join(kept)


def uncommented_lines(text):
    """The lines of a header with comments cut out (the count of lines is kept)."""
    text = re.sub(r"/\*.*?\*/", lambda m: re.sub(r"[^\n]", " ", m.group(0)), text, flags=re.S)
    return [re.sub(r"//.*$", "", line) for line in text.split("\n")]


def enclosing_namespaces(lines, upto):
    """The namespaces the position before line `upto` is inside, outermost first, or None when it is inside anything
    else (a class, a function, an anonymous namespace): code cannot be added to those from outside."""
    stack, prefix = [], ""
    for line in lines[:upto]:
        if line.lstrip().startswith("#"):
            continue
        quote = None
        i = 0
        while i < len(line):
            c = line[i]
            if quote:
                if c == "\\":
                    i += 1
                elif c == quote:
                    quote = None
            elif c in "\"'":
                quote = c
            elif c == "{":
                found = re.search(r"\bnamespace\b\s*([\w:]*)\s*$", prefix)
                stack.append(found.group(1) if found else None)
                prefix = ""
            elif c == "}":
                if stack:
                    stack.pop()
                prefix = ""
            elif c == ";":
                prefix = ""
            else:
                prefix += c
            i += 1
        prefix += " "
    return None if any(not name for name in stack) else stack


def balanced(text):
    """Whether the braces, parentheses and brackets of a piece of code close (string and character literals aside)."""
    text = re.sub(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'', "", text)
    return all(text.count(a) == text.count(b) for a, b in ("{}", "()", "[]"))
# How many completions one request returns. The editor filters the first reply as the user keeps typing and does not ask
# again, so a reply has to carry every member of a type (a Series has several hundred); only a name space such as std::
# is cut.
MAX_COMPLETIONS = 5000


def describe_completion(signature):
    """A completion's signature as a reader would write it: "sum(int dim) -> Series" (clang marks the result type
    [#...#] and each parameter <#...#>)."""
    if not signature:
        return ""
    result = re.search(r"\[#(.*?)#\]", signature)
    text = re.sub(r"\[#.*?#\]", "", signature)
    text = re.sub(r"<#(.*?)#>", r"\1", text)
    text = re.sub(r"\{#(.*?)#\}", r"\1", text)
    return text + (" -> " + result.group(1) if result else "")


SCRATCH_PREFIXES = ("pluss_complete_", "pluss_cells_")


def scratch_folder(prefix):
    """A temporary folder that is deleted when the kernel exits. Its name carries the kernel's process id, so a kernel
    that was stopped without exiting (killed) leaves one that the next kernel recognises and deletes."""
    folder = tempfile.mkdtemp(prefix="%s%d_" % (prefix, os.getpid()))
    atexit.register(shutil.rmtree, folder, True)
    return folder


def sweep_scratch_folders():
    """Deletes the scratch folders of kernels that are no longer running."""
    root = tempfile.gettempdir()
    try:
        names = os.listdir(root)
    except OSError:
        return
    for name in names:
        prefix = next((p for p in SCRATCH_PREFIXES if name.startswith(p)), None)
        owner = name[len(prefix):].split("_", 1)[0] if prefix else ""
        if not owner.isdigit() or int(owner) == os.getpid():
            continue
        try:
            os.kill(int(owner), 0)
            continue  # still running
        except ProcessLookupError:
            shutil.rmtree(os.path.join(root, name), ignore_errors=True)
        except OSError:
            continue  # running as someone else


class ClangCompleter:
    """Member and name completion from the compiler itself, which knows what `s1.` offers because it has parsed the
    type of `s1`. It runs clang in code-completion mode over the prelude, the cells that ran, and the current cell up
    to the cursor, so a name an earlier cell declared is known. The prelude is compiled once into a precompiled header,
    which keeps a request to a fraction of a second."""

    def __init__(self, clang, flags, prelude):
        self.clang = clang
        # Top-level statements (a loop outside a function), as the engine accepts them; the precompiled prelude is built
        # with the same option, since a precompiled header must match the language options of what includes it.
        self.flags = list(flags) + ["-Xclang", "-fincremental-extensions"]
        self.prelude = prelude
        # This session's scratch files (a few small sources), gone when the kernel exits.
        self.folder = scratch_folder("pluss_complete_")
        # The precompiled headers are kept beside the kernel's library and named by what went into them, so a kernel
        # started again (or a second notebook on the same kernel) finds them built. A reinstall changes the library, and
        # with it every name; only the newest few are kept.
        library = os.environ.get("PLUSS_LIBRARY", "")
        self.cache = self.folder
        stamp = ""
        if library:
            try:
                self.cache = os.path.join(os.path.dirname(library), "completion")
                os.makedirs(self.cache, exist_ok=True)
                stamp = "%s|%s" % (library, os.path.getmtime(library))
            except OSError:
                self.cache = self.folder
        self._stamp = "%s|%s|%s|" % (clang, " ".join(self.flags), stamp)
        self._lock = threading.Lock()
        self._prepared = False
        # The library headers the cells that ran included (`#include <...>` lines), compiled into the precompiled header
        # with the prelude, so a request never parses them again: they are most of what a request would read.
        self.hoisted = []
        self.header = self._write_header([])

    KEPT_HEADERS = 4

    def _write_header(self, includes):
        """The header file for the prelude and these included headers, named by its content: one that exists already is
        used as it is (its precompiled header may be built). Each content has its own file, so a request reading the
        current one is never disturbed while the next one is built."""
        text = self.prelude.rstrip("\n") + "\n" + "".join(line + "\n" for line in includes)
        key = hashlib.sha1((self._stamp + text).encode("utf-8")).hexdigest()[:16]
        header = os.path.join(self.cache, "prelude_%s.h" % key)
        if not os.path.exists(header):
            staged = "%s.%d.tmp" % (header, os.getpid())
            with open(staged, "w") as handle:
                handle.write(text)
            os.replace(staged, header)
        return header

    def _compile_header(self, header):
        """Compiles a header into a precompiled one beside it (clang finds header.pch for `-include header`), unless it
        was built before. Only the newest few are kept."""
        built = header + ".pch"
        if os.path.exists(built):
            try:
                os.utime(built)  # used now: the newest are the ones kept
            except OSError:
                pass
            return True
        staged = "%s.%d.tmp" % (built, os.getpid())
        try:
            # -fpch-instantiate-templates: the templates the header's own code uses are instantiated once, while it is
            # compiled, instead of again at the end of every check (that took 0.9 s of each cell's 1 s).
            done = subprocess.run([self.clang, *self.flags, "-w", "-fpch-instantiate-templates", "-x", "c++-header", header, "-o", staged],
                                  capture_output=True, timeout=600)
            if done.returncode != 0:
                return False
            os.replace(staged, built)
        except (OSError, subprocess.TimeoutExpired):
            return False
        finally:
            if os.path.exists(staged):
                os.remove(staged)
        self._prune()
        return True

    def _prune(self):
        """Deletes all but the newest few precompiled headers of the cache (and their header files)."""
        if self.cache == self.folder:
            return
        try:
            built = sorted((os.path.join(self.cache, name) for name in os.listdir(self.cache) if name.endswith(".h.pch")),
                           key=os.path.getmtime, reverse=True)
            for old in built[self.KEPT_HEADERS:]:
                for path in (old, old[:-len(".pch")]):
                    if os.path.exists(path) and path != self.header:
                        os.remove(path)
        except OSError:
            pass

    def prepare(self):
        """Compiles the prelude into a precompiled header. Without it a request still works, only slower."""
        with self._lock:
            if self._prepared:
                return
            self._prepared = True
            self._compile_header(self.header)

    def hoist(self, ran_text):
        """After a cell ran: the library headers it included that the precompiled header lacks are added to it, in the
        background. Until the new one is ready, requests use the current one and read those lines as text, as before."""
        includes = [line.strip() for line in ran_text.split("\n") if LIBRARY_INCLUDE.match(line)]
        new = [line for line in dict.fromkeys(includes) if line not in self.hoisted]
        if not new:
            return
        wanted = self.hoisted + new

        def build():
            self.prepare()
            header = self._write_header(wanted)
            if self._compile_header(header):  # a header that does not compile alone stays where it was: in the text
                with self._lock:
                    if len(wanted) > len(self.hoisted):
                        self.header, self.hoisted = header, wanted

        threading.Thread(target=build, daemon=True).start()

    def reset(self):
        """A new engine has included nothing yet: back to the prelude alone."""
        with self._lock:
            self.hoisted = []
            self.header = self._write_header([])
            self._prepared = False

    def _earlier_text(self, pieces, hoisted):
        """The cells that ran, as one text, without the include lines the precompiled header already holds."""
        if hoisted:
            pieces = ["\n".join(line for line in piece.split("\n") if line.strip() not in hoisted) for piece in pieces]
        return "".join(piece.rstrip("\n") + "\n" for piece in pieces)

    def _current(self):
        """The header to include and what it holds, read together."""
        with self._lock:
            return self.header, set(self.hoisted)

    def check(self, earlier, text, timeout=120, extra=()):
        """The compile errors of a cell's text after the text of the cells that ran, as the engine would report them
        (the cell's file is named "cell"), or "" when it compiles. Nothing runs. A cell that does not compile is never
        sent to the engine, which a failed cell can leave unable to link anything more."""
        self.prepare()
        header, hoisted = self._current()
        ran = os.path.join(self.folder, "ran.cpp")
        cell = os.path.join(self.folder, "checked_cell.cpp")
        unit = os.path.join(self.folder, "check.cpp")
        with open(ran, "w") as handle:
            handle.write(self._earlier_text(earlier, hoisted))
        with open(cell, "w") as handle:
            handle.write(text.rstrip("\n") + "\n")
        with open(unit, "w") as handle:
            handle.write('#include "%s"\n#include "%s"\n' % (ran, cell))
        # No error limit: a cell run again defines all its names again, and every one must be seen to be renamed.
        command = [self.clang, *self.flags, "-w", "-fsyntax-only", "-ferror-limit=0", *extra, "-include", header, unit]
        started = time.time()
        try:
            done = subprocess.run(command, capture_output=True, text=True, timeout=timeout)
        except (OSError, subprocess.TimeoutExpired):
            return ""  # the check could not be made: the engine is asked, as before
        PlussKernel._log("check-time", "%.0f ms: %s" % ((time.time() - started) * 1000, " ".join(shlex.quote(c) for c in command)))
        if "error:" not in done.stderr:
            return ""
        return done.stderr.replace(cell, "cell").replace(unit, "cell")

    def complete(self, history, code, cursor_pos, timeout=60, extra=()):
        """(start, matches, details) for the cursor in `code`, or None when the compiler could not be asked."""
        start = cursor_pos
        while start > 0 and (code[start - 1].isalnum() or code[start - 1] == "_"):
            start -= 1
        self.prepare()
        header, hoisted = self._current()
        earlier = self._earlier_text(history, hoisted)
        # The cell being typed is a function body: at file scope `s1.` is not an expression, so the compiler would
        # offer declarations. What the earlier cells declared stays at file scope, as it is in the engine.
        opening = "void pluss_cell_being_typed() {\n"
        text = earlier + opening + code + "\n}\n"
        before = earlier.count("\n") + opening.count("\n") + code[:cursor_pos].count("\n") + 1
        column = len(code[:cursor_pos].split("\n")[-1].encode("utf-8")) + 1
        source = os.path.join(self.folder, "cell.cpp")
        with open(source, "w") as handle:
            handle.write(text)
        command = [self.clang, *self.flags, "-w", "-fsyntax-only", *extra, "-include", header, "-Xclang",
                   "-code-completion-at=%s:%d:%d" % (source, before, column), source]
        try:
            done = subprocess.run(command, capture_output=True, text=True, timeout=timeout)
        except (OSError, subprocess.TimeoutExpired):
            return None
        found = {}
        for line in done.stdout.split("\n"):
            match = COMPLETION.match(line)
            if match is None:
                continue
            name = match.group("name")
            if name == "Pattern" or not IDENTIFIER.match(name):
                continue
            found.setdefault(name, describe_completion(match.group("signature")))
        prefix = code[start:cursor_pos]
        if not prefix.startswith("_"):
            # A library's own helpers (_conj, _fw_primal) are noise in a list; they are offered once an underscore is typed.
            found = {name: detail for name, detail in found.items() if not name.startswith("_")}
        names = sorted(found)[:MAX_COMPLETIONS]
        return start, names, {name: found[name] for name in names}


class PlussKernel(Kernel):
    implementation = "pluss"
    implementation_version = "0.0.1"
    # The language as editors name it ("cpp" is VS Code's id for C++, which it gives new cells and asks for completions
    # under); the same value install_kernel.py writes, so the kernel and its registration never disagree.
    language = "cpp"
    language_version = "20"
    language_info = {
        "name": "cpp",
        "mimetype": "text/x-c++src",
        "file_extension": ".cpp",
        "codemirror_mode": "text/x-c++src",
    }
    banner = "PlussII C++ kernel (clang-repl)"

    def __init__(self, **kwargs):
        super().__init__(**kwargs)
        # The engine inherits these: tables and plots go back to the notebook instead of opening a window,
        # and doc() finds the documentation that came with the download.
        os.environ["PLUSS_NOTEBOOK"] = "1"
        include = os.environ.get("PLUSS_INCLUDE", "")
        if include and not os.environ.get("PLUSS_PREFIX"):
            os.environ["PLUSS_PREFIX"] = os.path.dirname(include.rstrip("/"))
        self._words = None
        self._doc_lib = None    # the documentation lookup in the shared library (False when it cannot be loaded)
        self._last_completion = None
        threading.Thread(target=sweep_scratch_folders, daemon=True).start()
        self._completer = self._make_completer()
        self._out = queue.Queue()
        self._err = queue.Queue()
        self._proc = None
        # The engine takes several seconds to read the PlussII headers. Start it in the background so
        # the notebook is usable at once: by the time the first cell is written it is usually ready.
        self._ready = threading.Event()
        self._start_failure = None
        threading.Thread(target=self._start_in_background, daemon=True).start()

    def _start_in_background(self):
        try:
            self._start_engine()
        except Exception as error:  # reported by the first cell that needs the engine
            self._start_failure = error
        finally:
            self._ready.set()

    # ---- the engine -----------------------------------------------------------------------------

    def _command(self):
        # The PlussII engine when the install could build it (a cell that throws does not end it), clang-repl otherwise.
        repl = os.environ.get("PLUSS_ENGINE") or os.environ.get("PLUSS_CLANG_REPL", "clang-repl")
        cmd = [repl, "-Xcc", "-std=c++20"]
        sysroot = os.environ.get("PLUSS_SYSROOT")
        if sysroot:
            cmd += ["-Xcc", "-isysroot", "-Xcc", sysroot, "-Xcc", "-nostdinc++", "-Xcc", "-isystem", "-Xcc", sysroot + "/usr/include/c++/v1"]
        include = os.environ.get("PLUSS_INCLUDE")
        if include:
            cmd += ["-Xcc", "-I" + include]
        for folder in user_include_dirs():  # the notebook's own headers
            cmd += ["-Xcc", "-I" + folder]
        if sys.platform.startswith("linux") and platform.machine() in ("aarch64", "arm64"):
            # Atomics become calls to libgcc helpers (__aarch64_ldadd4_*) that the engine's JIT cannot link.
            cmd += ["-Xcc", "-mno-outline-atomics"]
        for flag in SURFACE_DEFINES + shlex.split(os.environ.get("PLUSS_EXTRA_FLAGS", "")):
            cmd += ["-Xcc", flag]
        return cmd

    @staticmethod
    def _make_completer():
        """The compiler-backed completer, or None when there is no clang to ask (completion then offers the words typed
        so far). The compiler is clang-repl's own folder's clang++, or the one on the PATH."""
        explicit = os.environ.get("PLUSS_CLANG")
        repl = os.environ.get("PLUSS_CLANG_REPL", "")
        candidates = [explicit] if explicit else []
        if repl:
            candidates.append(os.path.join(os.path.dirname(repl), "clang++"))
        candidates.append(shutil.which("clang++"))
        clang = next((c for c in candidates if c and os.path.exists(c)), None)
        if clang is None:
            return None
        flags = ["-std=c++20"]
        sysroot = os.environ.get("PLUSS_SYSROOT")
        if sysroot:
            flags += ["-isysroot", sysroot, "-nostdinc++", "-isystem", sysroot + "/usr/include/c++/v1"]
        include = os.environ.get("PLUSS_INCLUDE")
        if include:
            flags += ["-I", include]
        flags += SURFACE_DEFINES + shlex.split(os.environ.get("PLUSS_EXTRA_FLAGS", ""))
        return ClangCompleter(clang, flags, PRELUDE)

    # ---- the user's own headers and their implementations ---------------------------------------

    def _user_flags(self):
        return include_flags(user_include_dirs())

    @staticmethod
    def _read(path):
        try:
            with open(path, encoding="utf-8", errors="replace") as handle:
                return handle.read()
        except OSError:
            return ""

    def _own_header(self, path):
        """Whether a header is the user's own, not one of PlussII's."""
        include = os.environ.get("PLUSS_INCLUDE", "")
        return not include or not os.path.realpath(path).startswith(os.path.realpath(include) + os.sep)

    def _implementation_of(self, header, dirs):
        """The file that implements a header: beside it with the same name (bs.h, bs.cpp), or in the project's src/ folder
        at the path the header has under include/ (include/stochastic_vol/bs.h, src/stochastic_vol/bs.cpp), with the leading
        folders dropped as projects do (include/banking/io/data_loader.h, src/io/data_loader.cpp or src/data_loader.cpp),
        or, failing those, the only file of that name anywhere under src/."""
        stem = os.path.splitext(header)[0]
        candidates = [stem + suffix for suffix in IMPLEMENTATION_SUFFIXES]
        sources = []
        for folder in dirs:
            # Compared as written, not with symlinks resolved: a header reached through a linked include folder still sits under it.
            real = os.path.normpath(os.path.abspath(folder))
            if os.path.commonpath([real, os.path.normpath(os.path.abspath(header))]) != real:
                continue
            parts = os.path.splitext(os.path.relpath(header, folder))[0].split(os.sep)
            root = os.path.dirname(folder) if os.path.basename(folder) == "include" else folder
            sources.append(os.path.join(root, "src"))
            for drop in range(len(parts)):
                for suffix in IMPLEMENTATION_SUFFIXES:
                    candidates.append(os.path.join(root, "src", *parts[drop:]) + suffix)
        found = next((c for c in candidates if os.path.isfile(c)), None)
        if found:
            return found
        name = os.path.splitext(os.path.basename(header))[0]
        for source in sources:
            matches = [os.path.join(where, f) for where, _, files in os.walk(source) for f in files
                       if os.path.splitext(f)[0] == name and f.endswith(IMPLEMENTATION_SUFFIXES)]
            if len(matches) == 1:
                return matches[0]
        return None

    def _plain_flags(self):
        """The completer's compiler flags without its top-level-statements mode (-fincremental-extensions): the flags for
        compiling a file as a program, or asking which files it includes. In that mode a preprocess-only run never ends."""
        flags = list(self._completer.flags)
        return [f for i, f in enumerate(flags) if f != "-fincremental-extensions" and not (f == "-Xclang" and flags[i + 1:i + 2] == ["-fincremental-extensions"])]

    def _dependencies(self, source, dirs, as_text=False):
        """The files `source` includes, as the compiler lists them (clang -MM): its own include rules decide, not a
        search of the text, so conditionals, search order, guards and macros apply. `source` is a file, or text."""
        folder = self._completer.folder
        path = source
        if as_text:
            path = os.path.join(folder, "probe.cpp")
            with open(path, "w") as handle:
                handle.write(source + "\n")
        command = [self._completer.clang, *self._plain_flags(), *include_flags(dirs), "-w", "-MM", "-MT", "x", "-x", "c++", path]
        try:
            done = subprocess.run(command, capture_output=True, text=True, timeout=120)
        except (OSError, subprocess.TimeoutExpired):
            return []
        if done.returncode != 0:
            return []  # a missing header is the cell's own error to report when it compiles
        text = done.stdout.replace("\\\n", " ")
        names = [t.replace("\\ ", " ") for t in re.findall(r"(?:\\ |[^\s])+", text.split(":", 1)[-1])]
        return [os.path.abspath(n) for n in names if os.path.abspath(n) != os.path.abspath(path)]

    def _own_code_of(self, code, dirs):
        """(headers, implementation files) of the user's own code that `code` includes: what the compiler says the cell
        includes (after the macros and conditionals of the cells before it), then, for each header, the file that
        implements it, and what that file includes in turn."""
        probe = "\n".join(directives_of(text) for text in getattr(self, "_ran", [])) + "\n" + directives_of(code)
        pending = self._dependencies(probe, dirs, as_text=True)
        headers, implementations, seen = [], [], set()
        while pending:
            path = pending.pop()
            if path in seen or not os.path.isfile(path) or not self._own_header(path):
                continue
            seen.add(path)
            if path.endswith(IMPLEMENTATION_SUFFIXES):
                implementations.append(path)
                pending += self._dependencies(path, dirs)
                continue
            headers.append(path)
            implementation = self._implementation_of(path, dirs)
            if implementation:
                pending.append(implementation)
        return headers, implementations

    def _header_additions(self, old, new):
        """The code a header gained, as pieces to run (each inside the namespaces it sits in), or a reason it cannot be
        applied. A running session cannot redefine what it has (a class, a function's signature or body, a default
        argument), so a change that touches lines the session already has is not applied: C++ has no way to."""
        before = [(i, l.strip()) for i, l in enumerate(uncommented_lines(old)) if l.strip()]
        after_lines = uncommented_lines(new)
        after = [(i, l.strip()) for i, l in enumerate(after_lines) if l.strip()]
        raw = new.split("\n")
        pieces = []
        import difflib
        for tag, i1, i2, j1, j2 in difflib.SequenceMatcher(None, [t for _, t in before], [t for _, t in after], autojunk=False).get_opcodes():
            if tag == "equal":
                continue
            if tag != "insert":
                return None, "it changes lines that were already there"
            first, last = after[j1][0], after[j2 - 1][0]
            names = enclosing_namespaces(after_lines, first)
            text = "\n".join(raw[first:last + 1])
            if names is None:
                return None, "the lines are added inside a class, a function or an anonymous namespace"
            if not balanced(text):
                return None, "the added lines do not close their braces"
            wrapped = "".join("namespace %s {\n" % n for n in names) + text + "\n" + "}\n" * len(names)
            pieces.append(wrapped)
        return pieces, ""

    def _apply_header_changes(self):
        """A script is compiled again from its files each time; a running session has already read a header. So a header of
        the user's own that changed since it was included is brought up to date before the cell: what it gained is run
        (a new declaration or function), a change that is only comments or spacing needs nothing, and a change to lines
        the session already has cannot be applied, which is said at once. Returns an error report or ""."""
        for header, included in [(h, t) for h, t in self._user_headers.items() if self._read(h) != t]:
            current = self._read(header)
            pieces, why = self._header_additions(included, current)
            name = os.path.basename(header)
            if pieces is None:
                self._user_headers[header] = current  # said once; the session goes on with the header it has
                return ("error: %s changed, and %s. A running session cannot redefine what it already has "
                        "(a class, a function's signature or body, a default argument). Restart the kernel to use the new "
                        "header; an edited implementation file (.cpp) does not need a restart.\n" % (name, why))
            saved, waiting = self._cell_info, self._pending_headers
            self._reincluding, self._pending_headers = True, []
            try:
                for piece in pieces:
                    out, err = self._run_cell(piece)
                    if "error:" in err:
                        return "error: %s changed and what it gained could not be loaded:\n%s" % (name, err)
            finally:
                self._reincluding = False
                self._cell_info, self._pending_headers = saved, waiting
            self._user_headers[header] = current
        return ""

    def _build_user_library(self, implementation, headers, dirs):
        """Compiles one implementation file into a shared library kept beside the kernel's own, named by its content, so
        the same code is built once. (path, "") when it built, ("", the compiler's report) when it did not."""
        flags = self._plain_flags() + include_flags(dirs) + ["-fPIC", "-shared", "-O1", "-w"]
        if sys.platform == "darwin":
            flags += ["-Wl,-undefined,dynamic_lookup"]  # PlussII's own symbols come from the engine's loaded library
        digest = hashlib.sha1("|".join([self._read(implementation)] + [self._read(h) for h in sorted(headers)] + flags).encode("utf-8")).hexdigest()[:16]
        library = os.environ.get("PLUSS_LIBRARY", "")
        folder = os.path.join(os.path.dirname(library), "user") if library else scratch_folder("pluss_user_")
        os.makedirs(folder, exist_ok=True)
        output = os.path.join(folder, "%s_%s%s" % (os.path.splitext(os.path.basename(implementation))[0], digest, ".dylib" if sys.platform == "darwin" else ".so"))
        if not os.path.exists(output):
            staged = "%s.%d.tmp" % (output, os.getpid())
            done = subprocess.run([self._completer.clang, *flags, implementation, "-o", staged], capture_output=True, text=True, timeout=600)
            if done.returncode != 0:
                if os.path.exists(staged):
                    os.remove(staged)
                return "", done.stderr.strip()
            os.replace(staged, output)
            old = sorted((os.path.join(folder, n) for n in os.listdir(folder) if n.endswith((".dylib", ".so"))), key=os.path.getmtime, reverse=True)
            for stale in old[24:]:
                os.remove(stale)
        return output, digest

    def _load_user_code(self, code):
        """Keeps the user's own code in the engine as a script's build would have it: for `#include "stochastic_vol/bs.h"`
        the implementation (src/bs.cpp) is compiled into a library and loaded, so the functions the header declares exist;
        and before every later cell the implementation files are looked at again, so an edit to bs.cpp is built and loaded
        before the cell runs, the way running a script again builds it. Returns (an error report or "", a note or "")."""
        if self._completer is None or getattr(self, "_reincluding", False):
            return "", ""
        dirs = user_include_dirs()
        self._pending_headers = []
        if QUOTED_INCLUDE.search(code):
            headers, implementations = self._own_code_of(code, dirs)
            self._pending_headers = headers  # included into the engine once the cell has run
            for implementation in implementations:
                self._user_units[implementation] = headers
        failure = self._apply_header_changes() if self._user_headers else ""
        if failure:
            return failure, ""
        if not self._user_units:
            return "", ""
        # An engine of ours takes a library in place of the one loaded before; clang-repl cannot, so a changed
        # implementation waits for a restart.
        replaceable = bool(os.environ.get("PLUSS_ENGINE"))
        notes = []
        for implementation, headers in list(self._user_units.items()):
            library, detail = self._build_user_library(implementation, headers, dirs)
            name = os.path.basename(implementation)
            if not library:
                return "error: %s, the implementation of your header, could not be built:\n%s\n" % (name, detail), ""
            previous = self._user_libs.get(implementation)
            if previous == library:
                continue
            if previous is not None and not replaceable:
                notes.append("%s changed after it was loaded. Restart the kernel to use the new version." % name)
                continue
            self._user_libs[implementation] = library
            key = hashlib.sha1(implementation.encode("utf-8")).hexdigest()[:12]
            self._send(("%%userlib %s %s\n" % (key, library)) if replaceable else ("%lib " + library + "\n"))
        return "", "\n".join(notes) + ("\n" if notes else "")

    def _start_engine(self):
        self._user_libs = {}  # implementation file -> the library built from it and loaded into this engine
        self._user_units = {}  # implementation file -> the headers its build depends on, for every one this session found
        self._user_headers = {}  # header file -> its text when it was included into this engine
        # A new engine has new queues, so output of one that stopped can never reach the next.
        self._out = queue.Queue()
        self._err = queue.Queue()
        self._versions = {}  # name -> how many times a cell has redefined it
        self._types = set()  # types defined so far
        self._macros = {}    # name -> the name its latest definition has
        self._ran = []       # the text of each cell the engine ran, as sent: what a new cell is checked against
        self._proc = subprocess.Popen(
            self._command(), stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, bufsize=0
        )
        for stream, target, name in ((self._proc.stdout, self._out, "stdout"), (self._proc.stderr, self._err, "stderr")):
            threading.Thread(target=self._pump, args=(stream, target, name), daemon=True).start()
        if getattr(self, "_cells", None):
            shutil.rmtree(self._cells, ignore_errors=True)  # the files the stopped engine read
        self._cells = scratch_folder("pluss_cells_")
        self._count = 0
        # %lib is a command of its own; everything else goes in as a file.
        self._send("%lib " + os.environ["PLUSS_LIBRARY"] + "\n")
        self._run_text(PRELUDE)
        if self._completer is not None:
            self._completer.reset()
            # Compile the prelude into a precompiled header in the background, so the first completion is not slow.
            threading.Thread(target=self._completer.prepare, daemon=True).start()

    @staticmethod
    def _log(kind, text):
        """With PLUSS_NOTEBOOK_LOG set to a file, everything the kernel sends to the engine and gets back is written
        there (the smoke test prints it when a check fails), so a platform that misbehaves can be read, not guessed."""
        path = os.environ.get("PLUSS_NOTEBOOK_LOG")
        if not path:
            return
        with open(path, "a", errors="replace") as handle:
            handle.write("[%.3f] %s %r\n" % (time.time(), kind, text if isinstance(text, str) else text.decode(errors="replace")))

    @staticmethod
    def _pump(stream, target, name="engine"):
        while True:
            chunk = stream.read1(65536) if hasattr(stream, "read1") else stream.read(65536)
            if not chunk:
                PlussKernel._log(name + " ended", "")
                target.put(None)
                return
            PlussKernel._log(name, chunk)
            target.put(chunk)

    def _send(self, line):
        self._log("sent", line)
        self._proc.stdin.write(line.encode())
        self._proc.stdin.flush()

    def _run_text(self, text):
        """Run a cell in the engine and collect what it printed until both end markers arrive.

        clang-repl reads one line at a time, so a cell is written to a file and brought in with a
        single #include line: that keeps its lines together, and what it declares stays defined
        for the cells after it."""
        self._count += 1
        path = os.path.join(self._cells, "cell_%d.cpp" % self._count)
        with open(path, "w") as handle:
            handle.write(text.rstrip("\n") + "\n")
        marker = 'std::cout << "\\x1e<<pluss-end>>" << std::endl; std::cerr << "\\x1e<<pluss-end>>" << std::endl;\n'
        self._cell_in_flight = True  # until both end markers have been read
        self._send('#include "%s"\n' % path + marker)
        self._last_path = path
        # Both outputs are read together, so a broken engine is seen as soon as it says so instead of after a marker
        # that will never come.
        sources = (self._out, self._err)
        buffers = [b"", b""]
        done = [False, False]
        while not all(done):
            for i, source in enumerate(sources):
                if done[i]:
                    continue
                try:
                    chunk = source.get(timeout=0.05)
                except queue.Empty:
                    continue
                if chunk is None:
                    raise EngineStopped(buffers[1].decode(errors="replace").replace(self._last_path, "cell"))
                buffers[i] += chunk
                if END.encode() in buffers[i]:
                    buffers[i] = buffers[i].split(END.encode())[0]
                    done[i] = True
            said = buffers[1].decode(errors="replace")
            if any(sign in said for sign in ENGINE_BROKEN):
                before = min(said.find(sign) for sign in ENGINE_BROKEN if sign in said)
                # The report comes in pieces: take what follows the first words, so the names it could not find are in it.
                while True:
                    try:
                        more = self._err.get(timeout=0.3)
                    except queue.Empty:
                        break
                    if more is None:
                        break
                    buffers[1] += more
                said = buffers[1].decode(errors="replace")
                raise EngineBroken(said[:before].replace(self._last_path, "cell"), said)
        self._cell_in_flight = False
        return buffers[0].decode(errors="replace"), buffers[1].decode(errors="replace").replace(self._last_path, "cell")

    # ---- cells ----------------------------------------------------------------------------------

    @staticmethod
    def _last_statement_start(line):
        """Where the last statement of a line begins: just after its last semicolon outside strings, brackets and braces."""
        depth, i, start, n = 0, 0, 0, len(line)
        while i < n:
            c = line[i]
            if line.startswith("//", i):
                break
            if number_end(line, i) is not None:
                i = number_end(line, i)
                continue
            if c in "\"'":
                j = i + 1
                while j < n and line[j] != c:
                    j += 2 if line[j] == "\\" else 1
                i = j
            elif c in "([{":
                depth += 1
            elif c in ")]}":
                depth -= 1
            elif c == ";" and depth == 0:
                start = i + 1
            i += 1
        return start

    @staticmethod
    def _split_last_expression(code):
        """(everything before it, the expression) when the last statement of the cell is a bare expression, such as `df`
        on its own line or the `df` of `auto df = load(); df`; None when the cell ends with a declaration or a statement."""
        lines = code.rstrip().split("\n")
        line = lines[-1]
        if line.strip().startswith(("#", "%", "//")):
            return None
        start = PlussKernel._last_statement_start(line)
        head, last = line[:start], line[start:].strip()
        if not last or last[-1] in ";{}":
            return None
        if code.count("{") != code.count("}") or code.count("(") != code.count(")"):
            return None
        return "\n".join(lines[:-1] + [head]) if head else "\n".join(lines[:-1]), last

    @staticmethod
    def _show_last_expression(code):
        """A cell whose last statement is a bare expression shows it, as a notebook does: `df` on its own line, or
        `auto df = load(); df` on one line."""
        split = PlussKernel._split_last_expression(code)
        if split is None:
            return code
        before, last = split
        lines = code.rstrip().split("\n")
        head = lines[-1][:PlussKernel._last_statement_start(lines[-1])]
        lines[-1] = head + " " + SHOW_CALL + last + SHOW_END if head else SHOW_CALL + last + SHOW_END
        return "\n".join(lines)

    @staticmethod
    def _declarations_of(code):
        """The cell as the completer reads it: without a final bare expression, which only shows a value, declares
        nothing, and without a semicolon would run into the next cell's first line."""
        split = PlussKernel._split_last_expression(code)
        return code if split is None else split[0]

    @staticmethod
    def _user_traceback(text):
        """An error's traceback without the frames of the engine itself (its own program, clang's interpreter and the
        compiled cells it cannot name), which say nothing about the user's code."""
        lines = text.split("\n")
        kept, skip_source = [], False
        for line in lines:
            frame = re.match(r'\s*File "([^"]*)"', line)
            if frame:
                skip_source = frame.group(1) in ("pluss-engine", "<unknown>") or frame.group(1).startswith("libclang-cpp")
                if skip_source:
                    continue
            elif skip_source and line.startswith("    "):
                continue
            else:
                skip_source = False
            if "frames without a line were built without debug information" in line:
                continue
            kept.append(line)
        return "\n".join(kept)

    def _fail(self, silent, ename, evalue, text):
        """Report a failed cell the way a notebook expects: an error message on the output channel (so the cell is
        marked failed and Run All stops) and an error reply. The text is the traceback shown under the cell."""
        if not silent:
            self.send_response(self.iopub_socket, "error", {"ename": ename, "evalue": evalue, "traceback": [text]})
        return {"status": "error", "ename": ename, "evalue": evalue, "traceback": [text]}

    def _guarded(self, code, force_macros=None):
        """The cell as it is sent: a cell with #include lines runs with the renaming macros off, so a header never
        sees them, and the macros of every redefined name are in force again after it."""
        macros = self._macros if force_macros is None else force_macros
        text = code
        if "#include" in code and macros:
            text = "".join("#undef %s\n" % base for base in macros) + text
        if macros:
            text = text.rstrip("\n") + "\n" + "".join("#undef %s\n#define %s %s\n" % (b, b, m) for b, m in macros.items())
        return text

    def _tidy(self, text):
        """What the user reads: the renaming suffix removed and the include chain of the compiler's report dropped."""
        lines = [l for l in text.split("\n") if not l.startswith("In file included from") and not l.startswith("<<< inputs >>>")
                 and "included multiple times" not in l]
        return VERSION.sub(r"\1", "\n".join(lines))

    def _run_cell(self, code):
        """Run a cell. A name the cell declares again is bound to a new definition, as running a cell again
        rebinds a name in a notebook: the old definition keeps its place for the code compiled against it."""
        text = code if getattr(self, "_reincluding", False) else self._show_last_expression(code)
        self._cell_info = (code, text, 0)  # what an error report is about, until the run below says more
        failure, note = self._load_user_code(code)
        if failure:
            return "", failure
        macros = dict(self._macros)
        # The engine cannot recover from a type defined twice, so a type that already exists is renamed up front.
        for base in TYPE_DEFINITION.findall(text):
            if base in self._types:
                version = self._versions.get(base, 1) + 1
                self._versions[base] = version
                new = "%s__v%d" % (base, version)
                macros[base] = new
                text = rename_identifier(text, base, new)
        source = text
        out, err = "", ""
        renamed = set()  # every name renamed for this run: each round renames at least one more, so the loop ends
        while True:
            guarded = self._guarded(source, macros)
            # The cell is compiled against the cells that ran before the engine sees it: a cell with an error is reported
            # without touching the engine (whose state a failed cell can break). A name defined again (a cell run
            # again) is renamed and checked again; only code that compiles goes to the engine.
            problems = (self._completer.check(self._ran, guarded, extra=self._user_flags())
                        if self._completer is not None else "")
            names = {VERSION.sub(r"\1", name) for name in REDEFINED.findall(problems)}
            self._log("check", "names=%r problems=%r source=%r" % (sorted(names), problems[:600], source[:300]))
            others = [line for line in problems.split("\n") if "error:" in line and not REDEFINED.search(line)]
            # An error beside a name that is defined again may only be a result of it (a variable of the old type the cell
            # defines again is still the old one until it is renamed), so a name not renamed yet is renamed before the rest is reported.
            if others and not (names - renamed):
                out, err = "", problems
                break
            if not names:
                self._inflight = guarded  # what the engine is running, should the user stop it
                out, err = self._run_text(guarded)
                names = {VERSION.sub(r"\1", name) for name in REDEFINED.findall(err)}
                if not names:
                    if "error:" not in err:
                        self._ran.append(guarded)
                        if self._completer is not None:
                            self._completer.hoist(guarded)
                    break
            if names <= renamed:
                # Renaming made no progress: say so, rather than run nothing in silence.
                out, err = "", problems or err or "error: the names this cell defines again could not be renamed\n"
                break
            renamed |= names
            for base in names:
                version = self._versions.get(base, 1) + 1
                self._versions[base] = version
                new = "%s__v%d" % (base, version)
                macros[base] = new
                source = rename_identifier(source, base, new)
        self._cell_info = (code, source, len(macros) if "#include" in code and macros else 0)
        if "error:" not in err:
            self._macros = macros
            self._types.update(VERSION.sub(r"\1", name) for name in TYPE_DEFINITION.findall(text))
        if "error:" not in err:
            for header in getattr(self, "_pending_headers", []):
                self._user_headers[header] = self._read(header)
            self._pending_headers = []
        if note and "error:" not in err:
            err = note + err  # said under the cell, as a message
        return out, err

    def do_execute(self, code, silent, store_history=True, user_expressions=None, allow_stdin=False):
        self._ready.wait()
        if self._start_failure is not None:
            message = "the C++ engine did not start: %s" % self._start_failure
            return {"status": "error", "ename": "EngineError", "evalue": message, "traceback": [message]}
        self._remember_words(code)
        try:
            out, err = self._run_cell(code)
        except KeyboardInterrupt:
            return self._interrupted(silent)
        except EngineBroken as broken:
            # The cell's error left the engine unable to link anything more: show the error, and start it afresh.
            self._restart_engine()
            note = ("The C++ engine could not go on after this error and has been restarted, so the variables and functions "
                    "from earlier cells are gone: fix the cell and run the earlier cells again.")
            missing = missing_symbols(broken.detail)
            if missing:
                note = missing + "\n\n" + note
            report = "\n".join(line for line in self._tidy(broken.report).split("\n")
                               if line.strip() != "error: Parsing failed." and not re.match(r"^\d+ errors? generated", line.strip()))
            shown = ""
            if "error:" in report:
                code_sent, source_sent, undef = getattr(self, "_cell_info", (code, code, 0))
                report, shown = format_compile_error(report, code_sent, source_sent, undef, self.execution_count)
            text = (report.rstrip() + "\n\n" if shown else "") + note
            return self._fail(silent, "CompileError" if shown else "EngineRestarted", shown or note, text)
        except EngineStopped as stopped:
            self._restart_engine()
            # An error the cell threw and did not catch: show it as the error it is.
            thrown = re.search(r"\x1e<<pluss-uncaught>>(.*?)\x1e<<pluss-uncaught-end>>", stopped.report, re.S)
            if thrown:
                text = (self._user_traceback(thrown.group(1)).rstrip() + "\n\nThe error was not caught in the cell, which ends the C++ engine: it has been "
                        "restarted, so the variables and functions from earlier cells are gone: run them again.")
                first = thrown.group(1).strip().split("\n")[-1] if thrown.group(1).strip() else "an error was thrown"
                return self._fail(silent, "UncaughtError", first, text)
            message = ("The C++ engine stopped while running this cell (a crash in the code, such as using a null pointer, ends it). "
                       "It has been restarted, so the variables and functions from earlier cells are gone: run them again.")
            return self._fail(silent, "EngineRestarted", message, message)
        except BrokenPipeError:
            self._restart_engine()
            message = ("The C++ engine stopped while running this cell (a crash in the code, such as using a null pointer, ends it). "
                       "It has been restarted, so the variables and functions from earlier cells are gone: run them again.")
            return self._fail(silent, "EngineRestarted", message, message)
        out, err = self._tidy(out), self._tidy(err)
        thrown = re.search(r"\x1e<<pluss-uncaught>>(.*?)\x1e<<pluss-uncaught-end>>\n?", err, re.S)
        if thrown:
            # The engine reported an error the cell threw and carried on: everything earlier cells made is still there.
            err = err[:thrown.start()] + err[thrown.end():]
            if not silent:
                self._publish(out)
            message = self._user_traceback(thrown.group(1))
            first = message.strip().split("\n")[-1] if message.strip() else "an error was thrown"
            return self._fail(silent, "UncaughtError", first, message.rstrip())
        failed = "error:" in err
        first_error = next((line for line in err.split("\n") if "error:" in line), err.strip().split("\n")[0] if err.strip() else "")
        if failed:
            # The report is about the text that was sent; say it about the user's own code instead.
            report = "\n".join(l for l in err.split("\n") if l.strip() != "error: Parsing failed." and not re.match(r"^\d+ errors? generated", l.strip()))
            code_sent, source_sent, undef = getattr(self, "_cell_info", (code, code, 0))
            err, shown = format_compile_error(report, code_sent, source_sent, undef, self.execution_count)
            first_error = shown or first_error
        if not silent:
            self._publish(out)
            if err.strip() and not failed:
                self.send_response(self.iopub_socket, "stream", {"name": "stderr", "text": err})
        if failed:
            return self._fail(silent, "CompileError", first_error, err)
        return {"status": "ok", "execution_count": self.execution_count, "payload": [], "user_expressions": {}}

    def _collect_until_end(self, timeout):
        """What the engine printed, until both of its streams have sent their end marker: (out, err), or None when it did not
        come within `timeout` seconds or the engine ended."""
        buffers, done = [b"", b""], [False, False]
        deadline = time.time() + timeout
        while not all(done) and time.time() < deadline:
            for i, source in enumerate((self._out, self._err)):
                if done[i]:
                    continue
                try:
                    chunk = source.get(timeout=0.05)
                except queue.Empty:
                    continue
                if chunk is None:
                    return None
                buffers[i] += chunk
                if END.encode() in buffers[i]:
                    buffers[i] = buffers[i].split(END.encode())[0]
                    done[i] = True
        if not all(done):
            return None
        self._cell_in_flight = False
        return buffers[0].decode(errors="replace"), buffers[1].decode(errors="replace")

    def _interrupted(self, silent):
        """The user stopped the cell. The engine is asked to stop it (SIGINT: it jumps out of the cell and carries on), so what
        earlier cells made is still there; only when it does not answer is it restarted, as it always was."""
        if not getattr(self, "_cell_in_flight", False) and self._proc and self._proc.poll() is None:
            # The cell had already finished when Stop arrived: nothing to stop, and nothing is lost.
            message = "Interrupted. The cell had already finished; the variables and functions from earlier cells are kept."
            return self._fail(silent, "KeyboardInterrupt", message, message)
        stopped = None
        try:
            if self._proc and self._proc.poll() is None:
                os.kill(self._proc.pid, signal.SIGINT)
                stopped = self._collect_until_end(10)
        except (OSError, KeyboardInterrupt):
            stopped = None
        if stopped is not None:
            # The engine answered: it stopped the cell, or the cell had just finished. Either way it is whole and keeps its variables.
            out, err = stopped
            if not silent and out.strip():
                self._publish(out)
            inflight = getattr(self, "_inflight", None)
            if inflight and "error:" not in err:
                self._ran.append(inflight)  # what it declared before it stopped is in the engine: later cells are checked against it
            message = ("Interrupted. The cell stopped; the variables and functions from earlier cells are kept." if "pluss-interrupted" in err
                       else "Interrupted. The cell had already finished; the variables and functions from earlier cells are kept.")
            return self._fail(silent, "KeyboardInterrupt", message, message)
        self._restart_engine()
        message = ("Interrupted. The cell was inside a library call that did not return in time, so the C++ engine was restarted and the variables "
                   "and functions from earlier cells are gone: run them again.")
        return self._fail(silent, "KeyboardInterrupt", message, message)

    def _restart_engine(self):
        try:
            if self._proc and self._proc.poll() is None:
                self._proc.kill()
        finally:
            self._ready.clear()
            try:
                self._start_engine()
                self._start_failure = None
            except Exception as error:
                self._start_failure = error
            finally:
                self._ready.set()

    def _publish(self, out):
        """Plain text becomes a stream; each marker becomes a display message."""
        pattern = re.compile(re.escape(MIME) + r"(\S+) (\d+)>>\n")
        at = 0
        while True:
            found = pattern.search(out, at)
            if not found:
                break
            text = out[at:found.start()]
            if text:
                self.send_response(self.iopub_socket, "stream", {"name": "stdout", "text": text})
            size = int(found.group(2))
            start = found.end()
            # The size is in bytes; the text came through as characters. Encode what is left once and cut it at the size
            # (the marker's size is the byte length of whole characters), then count the characters that took.
            body = out[start:].encode()[:size].decode(errors="replace")
            used = len(body)
            self.send_response(self.iopub_socket, "display_data", {"data": {found.group(1): body}, "metadata": {}})
            at = start + used
        rest = out[at:]
        if rest:
            self.send_response(self.iopub_socket, "stream", {"name": "stdout", "text": rest})

    # ---- completion and help ----------------------------------------------------------------------

    KEYWORDS = ("auto", "bool", "break", "case", "catch", "char", "class", "const", "constexpr", "continue", "double", "else",
                "enum", "false", "float", "for", "if", "include", "int", "long", "namespace", "nullptr", "return", "short",
                "size_t", "static", "std", "string", "struct", "switch", "template", "this", "throw", "true", "try",
                "typename", "using", "vector", "void", "while", "pluss")

    def _remember_words(self, code):
        if self._words is None:
            self._words = set(self.KEYWORDS)
        self._words.update(re.findall(r"[A-Za-z_]\w{2,}", code))
        threading.Thread(target=self._scan_headers, daemon=True).start()

    def _scan_headers(self):
        """The names in the PlussII headers, read once, so completion also offers what the library provides."""
        if getattr(self, "_scanned", False):
            return
        self._scanned = True
        root = os.path.join(os.environ.get("PLUSS_INCLUDE", ""), "pluss")
        found = set()
        for folder, _, files in os.walk(root):
            for name in files:
                if name.endswith((".h", ".hpp")):
                    try:
                        with open(os.path.join(folder, name), errors="ignore") as handle:
                            found.update(re.findall(r"\b[a-z][a-z0-9_]{3,}(?=\()", handle.read()))
                    except OSError:
                        pass
        if self._words is None:
            self._words = set(self.KEYWORDS)
        self._words.update(found)

    def do_complete(self, code, cursor_pos):
        """Names for the cursor. The compiler answers when it can (what `s1.` offers, what follows `pluss::`); otherwise
        the words typed so far in this notebook are offered."""
        # With PLUSS_NOTEBOOK_LOG set this shows whether the editor asks the kernel for completions at all.
        self._log("complete", code[:cursor_pos])
        if self._completer is not None:
            try:
                # What the engine ran, as it ran it: a cell run again was renamed, and the macros that follow it point
                # each name at its latest definition, so the compiler sees one `x` however often the cell ran.
                answer = self._completer.complete(getattr(self, "_ran", []), code, cursor_pos, extra=self._user_flags())
            except Exception:
                answer = None
            if answer is not None:
                start, names, details = answer
                context = code[:start]
                # In a member list the compiler also offers the class's own name (Series, shown as "Series::"): it says
                # which class the members belong to, which the hover needs, and is no use to type, so it is not offered.
                member_class = None
                if context.rstrip().endswith((".", "->")):
                    member_class = next((name for name in names if details.get(name) == name + "::"), None)
                    names = [name for name in names if name != member_class]
                self._last_completion = {"context": context, "names": names, "details": details, "member_class": member_class,
                                         "code": code, "start": start}
                kinds = [{"text": name, "type": "function" if "(" in details[name] else "property",
                          "signature": details[name]} for name in names]
                return {"status": "ok", "matches": names, "cursor_start": start, "cursor_end": cursor_pos,
                        "metadata": {"_jupyter_types_experimental": kinds}}
        start = cursor_pos
        while start > 0 and (code[start - 1].isalnum() or code[start - 1] == "_"):
            start -= 1
        prefix = code[start:cursor_pos]
        words = self._words or set(self.KEYWORDS)
        matches = sorted(w for w in words if w.startswith(prefix) and w != prefix) if prefix else []
        return {"status": "ok", "matches": matches[:200], "cursor_start": start, "cursor_end": cursor_pos, "metadata": {}}

    def _doc_library(self):
        """The shared library's documentation lookup, loaded once; None when it cannot be (an older library)."""
        if self._doc_lib is None:
            try:
                lib = ctypes.CDLL(os.environ["PLUSS_LIBRARY"])
                lib.pluss_tils_doc_brief.restype = ctypes.c_void_p
                lib.pluss_tils_doc_brief.argtypes = [ctypes.c_char_p, ctypes.c_char_p]
                lib.pluss_tils_free.argtypes = [ctypes.c_void_p]
                self._doc_lib = lib
            except (OSError, AttributeError, KeyError):
                self._doc_lib = False
        return self._doc_lib or None

    def _brief(self, name):
        """A few lines about `name` from the documentation (signature, what it does, address), or ''."""
        lib = self._doc_library()
        if lib is None or not name:
            return ""
        raw = lib.pluss_tils_doc_brief(name.encode("utf-8"), os.environ.get("PLUSS_PREFIX", "").encode("utf-8"))
        if not raw:
            return ""
        try:
            return ctypes.string_at(raw).decode("utf-8", "replace")
        finally:
            lib.pluss_tils_free(raw)

    @staticmethod
    def _type_name(type_text):
        """"const pluss::Series &" -> "Series": the name a documentation page is called by."""
        text = re.sub(r"<.*>", "", type_text).replace("const", "").replace("&", "").replace("*", "").strip()
        return text.split("::")[-1].strip()

    def _inspect_target(self, code, cursor_pos):
        """(name to look up, line to show with it, show that line even when a page is found) for the cursor.

        An editor asking about a suggestion in the list sends text that ends with the suggestion's name (VS Code sends
        the first characters of the cell and the name, which is only right on a one-line cell), so the name is matched
        against the list this kernel just offered, which also says what it belongs to."""
        before = code[:cursor_pos]
        last = getattr(self, "_last_completion", None)
        if last:
            # Either the whole word before the cursor is a suggestion (a client that sends the text as it is), or the
            # text is exactly what VS Code sends for one: the cell's first characters, as many as the suggestion's
            # column, then the suggestion. A name that merely ends like a suggestion (no_such_name_anywhere and
            # "where") is neither.
            column = last["start"] - (last["code"].rfind("\n", 0, last["start"]) + 1)
            garbled = last["code"][:column]
            word_start = len(before)
            while word_start > 0 and (before[word_start - 1].isalnum() or before[word_start - 1] == "_"):
                word_start -= 1
            word = before[word_start:]
            fits = [name for name in last["names"] if word == name or before == garbled + name]
            if fits:
                name = max(fits, key=len)
                detail = last["details"].get(name, "")
                if last["member_class"]:
                    return last["member_class"] + "::" + name, last["member_class"] + "::" + detail, False
                qualifier = re.search(r"((?:[A-Za-z_]\w*::)+)$", last["context"])
                if qualifier:
                    return qualifier.group(1) + name, qualifier.group(1) + detail, False
                if " -> " in detail and "(" not in detail:  # a variable: its type, then what the type is
                    kind = detail.split(" -> ", 1)[1]
                    return self._type_name(kind), "%s: %s" % (name, kind), True
                return name, detail, False
        end = cursor_pos
        while end < len(code) and (code[end].isalnum() or code[end] in "_:"):
            end += 1
        start = cursor_pos
        while start > 0 and (code[start - 1].isalnum() or code[start - 1] in "_:"):
            start -= 1
        return code[start:end].strip(":"), "", False

    def do_inspect(self, code, cursor_pos, detail_level=0, omit_sections=()):
        """The hover for a suggestion or for the name under the cursor, from the documentation that came with the
        download. It does not run anything in the notebook's session."""
        name, line, always = self._inspect_target(code, cursor_pos)
        # Pages are called by the name a reader uses (Series, not pluss::Series): the last part is tried after the whole.
        text = self._brief(name) or (self._brief(name.split("::")[-1]) if "::" in name else "")
        if always and line:
            text = line + ("\n\n" + text if text else "")
        elif not text:
            text = line
        if not text:
            return {"status": "ok", "found": False, "data": {}, "metadata": {}}
        return {"status": "ok", "found": True, "data": {"text/plain": text}, "metadata": {}}

    def do_shutdown(self, restart):
        if self._proc and self._proc.poll() is None:
            self._proc.terminate()
        return {"status": "ok", "restart": restart}


if __name__ == "__main__":
    from ipykernel.kernelapp import IPKernelApp

    IPKernelApp.launch_instance(kernel_class=PlussKernel)
