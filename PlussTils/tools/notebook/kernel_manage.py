"""List, rename and remove the PlussII notebook kernels.

    pluss kernel list
    pluss kernel rename old new
    pluss kernel remove name [name ...]
    pluss kernel clean [--yes]
    pluss kernel purge [--yes]

Several PlussII kernels can be installed side by side, each under its own name (see `pluss kernel install name`).
`list` shows each one's name and the path of the download it runs, marking a kernel that cannot start; `rename` gives
a kernel another name without building anything again; `remove` unregisters one and deletes the shared library it was
given, and touches nothing else (not the download, not the notebooks). `clean` removes what is left behind: kernels whose
download or library is gone, and library folders no kernel uses. `purge` removes every PlussII kernel. `clean` and
`purge` list what they would remove and ask first (--yes answers for you).
"""
import argparse
import json
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import install_kernel as installer  # noqa: E402


def need_jupyter():
    try:
        import jupyter_client  # noqa: F401
    except ImportError:
        sys.exit("Jupyter's Python packages are not installed for %s: run  %s -m pip install ipykernel jupyter_client"
                 % (sys.executable, sys.executable))


def list_kernels():
    kernels = installer.pluss_kernels()
    if not kernels:
        print("No PlussII kernel is installed. Run  pluss kernel install  (add a name to choose one: pluss kernel install my_env).")
        return 0
    print_kernels(kernels)
    return 0


def missing_part(spec):
    """What a kernel needs and no longer has ("" when it has everything): the download it runs, or its shared library."""
    download = installer.download_of(spec)
    if not download or not os.path.isdir(os.path.join(download, "include", "pluss")):
        return "missing"
    library = (spec.env or {}).get("PLUSS_LIBRARY", "")
    if library and not os.path.exists(library):
        return "library missing"
    return ""


def print_kernels(kernels):
    """Each kernel's name and the path of the download it runs, marked when the kernel cannot start."""
    rows = [("name", "path")]
    for name, spec in kernels:
        path = installer.download_of(spec) or "(unknown)"
        missing = missing_part(spec)
        rows.append((name, path + ("   (%s)" % missing if missing else "")))
    width = max(len(row[0]) for row in rows)
    for row in rows:
        print("  %-*s   %s" % (width, row[0], row[1]))


def confirm(question, command):
    """Whether the person at the terminal answers yes to `question`; no one to ask is a no."""
    if not sys.stdin.isatty():
        print("Nothing was removed: there is no one to ask. Run  %s --yes  to remove them without asking." % command)
        return False
    try:
        answer = input(question + " This cannot be undone. [y/N] ")
    except (EOFError, KeyboardInterrupt):  # Ctrl+D or Ctrl+C at the question: a no
        print()
        answer = ""
    if answer.strip().lower() not in ("y", "yes"):
        print("Nothing was removed.")
        return False
    return True


def kernels_folder():
    """The folder that holds one library folder per kernel."""
    return os.path.dirname(os.path.dirname(installer.kernel_library("pluss")))


def remove_kernel(name):
    name = name.lower()
    kernels = dict(installer.pluss_kernels())
    if name not in kernels:
        known = ", ".join(sorted(kernels)) or "none"
        print("No PlussII kernel is called '%s' (installed: %s)." % (name, known))
        return 1
    from jupyter_client.kernelspec import KernelSpecManager
    library = (kernels[name].env or {}).get("PLUSS_LIBRARY", "")
    KernelSpecManager().remove_kernel_spec(name)
    print("removed the kernel '%s'" % name)
    # Only the folder this installer made for the kernel's library goes; a library anywhere else was not ours to make.
    own_folder = os.path.dirname(installer.kernel_library(name))
    if library and os.path.dirname(library) == own_folder and os.path.isdir(own_folder):
        shutil.rmtree(own_folder)
        print("deleted its shared library (%s)" % own_folder)
    return 0


def kernel_names(words):
    """The names as typed: separated by spaces, or written as {a,b,c} (the shell usually spreads that into a b c itself;
    quoted, it arrives as one word and is split here)."""
    names = []
    for word in words:
        names += [part.strip() for part in word.strip().strip("{}").split(",") if part.strip()]
    return [name.lower() for name in dict.fromkeys(names)]


def remove_kernels(names):
    """Removes each kernel named. Every name is checked first: one that is not installed removes nothing at all."""
    kernels = dict(installer.pluss_kernels())
    unknown = [name for name in names if name not in kernels]
    if unknown:
        known = ", ".join(sorted(kernels)) or "none"
        which = "No PlussII kernel is called '%s'" % unknown[0] if len(unknown) == 1 else \
            "No PlussII kernels are called %s" % ", ".join("'%s'" % name for name in unknown)
        print("%s (installed: %s). Nothing was removed." % (which, known))
        return 1
    failed = 0
    for name in names:
        failed += remove_kernel(name) != 0
    return 1 if failed else 0


def purge_kernels(yes):
    kernels = installer.pluss_kernels()
    if not kernels:
        print("No PlussII kernel is installed: nothing to remove.")
        return 0
    print("These PlussII kernels will be removed:")
    print_kernels(kernels)
    if len(kernels) == 1:
        question = "Are you sure you want to remove the kernel '%s'?" % kernels[0][0]
    else:
        question = "Are you sure you want to remove all %d kernels?" % len(kernels)
    if not yes and not confirm(question, "pluss kernel purge"):
        return 0 if sys.stdin.isatty() else 1
    failed = 0
    for name, _ in kernels:
        failed += remove_kernel(name) != 0
    return 1 if failed else 0


def clean_kernels(yes):
    """Remove the kernels that cannot start any more and the library folders no kernel uses."""
    kernels = installer.pluss_kernels()
    broken = [(name, spec) for name, spec in kernels if missing_part(spec)]
    used = {os.path.dirname((spec.env or {}).get("PLUSS_LIBRARY", "")) for _, spec in kernels if not missing_part(spec)}
    folder = kernels_folder()
    broken_names = {name for name, _ in broken}
    left = []
    if os.path.isdir(folder):
        for entry in sorted(os.listdir(folder)):
            path = os.path.join(folder, entry)
            if os.path.isdir(path) and path not in used and entry not in broken_names:
                left.append(path)
    if not broken and not left:
        print("Nothing to clean: every PlussII kernel can start and every library folder belongs to one.")
        return 0
    if broken:
        print("These kernels cannot start, because what they run is gone:")
        print_kernels(broken)
    if left:
        print("These library folders belong to no kernel:")
        for path in left:
            print("  " + path)
    if not yes and not confirm("Remove it?" if len(broken) + len(left) == 1 else "Remove them?", "pluss kernel clean"):
        return 0 if sys.stdin.isatty() else 1
    failed = 0
    for name, _ in broken:
        failed += remove_kernel(name) != 0
    for path in left:
        shutil.rmtree(path)
        print("deleted %s" % path)
    return 1 if failed else 0


def rename_kernel(old, new):
    """Give a kernel another name: its registration and its library folder move, and nothing is built again."""
    old, new = old.lower(), new.lower()
    kernels = dict(installer.pluss_kernels())
    if old not in kernels:
        known = ", ".join(sorted(kernels)) or "none"
        print("No PlussII kernel is called '%s' (installed: %s)." % (old, known))
        return 1
    if not installer.NAME_PATTERN.match(new):
        print("'%s' cannot be a kernel's name: use letters, digits, '.', '_' and '-', starting with a letter or a digit." % new)
        return 1
    from jupyter_client.kernelspec import KernelSpecManager
    manager = KernelSpecManager()
    if new == old:
        print("The kernel is already called '%s'." % new)
        return 0
    if new in manager.find_kernel_specs():
        print("A kernel called '%s' is already installed: remove it first, or choose another name." % new)
        return 1
    spec_dir = kernels[old].resource_dir
    with open(os.path.join(spec_dir, "kernel.json")) as handle:
        spec = json.load(handle)
    old_folder = os.path.dirname(installer.kernel_library(old))
    new_folder = os.path.dirname(installer.kernel_library(new))
    if os.path.exists(new_folder):
        print("%s is in the way: run  pluss kernel clean  to remove library folders no kernel uses." % new_folder)
        return 1
    # The paths in the kernel's settings that point into its own library folder point into the new one.
    env = spec.get("env") or {}
    for key, value in env.items():
        if isinstance(value, str) and (value == old_folder or value.startswith(old_folder + os.sep)):
            env[key] = new_folder + value[len(old_folder):]
    spec["display_name"] = new
    moved = os.path.isdir(old_folder)
    if moved:
        shutil.move(old_folder, new_folder)
    work = tempfile.mkdtemp(prefix="pluss_kernel_")
    try:
        staged = os.path.join(work, new)
        shutil.copytree(spec_dir, staged)
        with open(os.path.join(staged, "kernel.json"), "w") as handle:
            json.dump(spec, handle, indent=2)
        manager.install_kernel_spec(staged, kernel_name=new, user=True)
    except Exception:
        if moved:
            shutil.move(new_folder, old_folder)  # put the library back where the old registration expects it
        raise
    finally:
        shutil.rmtree(work, ignore_errors=True)
    manager.remove_kernel_spec(old)
    print("renamed the kernel '%s' to '%s'" % (old, new))
    print("A notebook that used '%s' asks for its kernel when it is opened again: pick '%s'." % (old, new))
    return 0


def main():
    parser = argparse.ArgumentParser(description="List, rename and remove the PlussII notebook kernels.")
    parser.add_argument("--prefix", default=None, help=argparse.SUPPRESS)  # passed by the pluss command; not needed here
    parser.add_argument("action", choices=["list", "rename", "remove", "clean", "purge"])
    parser.add_argument("names", nargs="*", help="remove: the kernels to remove; rename: the kernel and its new name")
    parser.add_argument("--yes", action="store_true", help="clean or purge without asking")
    args = parser.parse_args()
    names = kernel_names(args.names)
    if args.action in ("list", "purge", "clean") and names:
        parser.error("%s takes no kernel names" % args.action)
    need_jupyter()
    if args.action == "list":
        return list_kernels()
    if args.action == "purge":
        return purge_kernels(args.yes)
    if args.action == "clean":
        return clean_kernels(args.yes)
    if args.action == "rename":
        if len(names) != 2:
            parser.error("rename needs the kernel's name and its new name: pluss kernel rename old new")
        return rename_kernel(*names)
    if not names:
        parser.error("remove needs the kernel's name, or several: pluss kernel remove a b c (see pluss kernel list)")
    return remove_kernels(names)


if __name__ == "__main__":
    sys.exit(main())
