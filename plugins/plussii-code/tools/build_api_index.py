"""Build docs-api-index.json: every documented PlussII function, method and type with its exact signatures.

    python3 build_api_index.py --root <PlussDev checkout> [--manifest docs-manifest.json] [--out docs-api-index.json]

The website publishes docs-manifest.json (one entry per page: slug, source, title, space). This reads the Markdown source
of each page and keeps the pages that state a signature, so an assistant can confirm that a call exists, with which
parameters, before it writes code, instead of reading whole pages to find out. Each entry:

    {"name": "Catalog::head", "slug": "mic/api/catalog/head", "space": "mic",
     "signatures": ["Catalog Catalog::head(std::int64_t n = 5) const"], "summary": "Keeps the first n rows of every stream ..."}

The slugs are the manifest's, so an entry leads straight to read_doc and to https://plussible.org/docs/<slug>. Publish the
file beside docs-manifest.json; its "revision" is the docs revision it was built from (docs-source-revision.txt).
"""
import argparse
import json
import os
import re
import sys
import urllib.request

PUBLISHED = "https://plussible.org/"
CODE_BLOCK = re.compile(r"```(?:cpp|c\+\+)?\n(.*?)```", re.S)


def read_published(name):
    with urllib.request.urlopen(PUBLISHED + name, timeout=60) as response:
        return response.read().decode("utf-8")


def section(text, heading):
    """The text under a `## heading`, up to the next heading of the same level."""
    match = re.search(r"^## " + re.escape(heading) + r"\s*$(.*?)(?=^## |\Z)", text, re.S | re.M)
    return match.group(1) if match else ""


def signatures_of(text):
    """The lines of the code blocks under ## Signature (or ## Signatures), one declaration each."""
    found = []
    for heading in ("Signature", "Signatures"):
        for block in CODE_BLOCK.findall(section(text, heading)):
            declaration = ""
            for line in block.splitlines():
                line = re.sub(r"\s*//.*$", "", line).strip()
                if not line:
                    continue
                declaration = (declaration + " " + line).strip()
                # A declaration ends at the end of its parameter list (or at a ; / { for a type); a template<...> line
                # belongs to the declaration under it.
                if (declaration.count("(") <= declaration.count(")") and not declaration.endswith((",", "("))
                        and not re.fullmatch(r"template\s*<.*>", declaration)):
                    found.append(declaration.rstrip(";"))
                    declaration = ""
            if declaration:
                found.append(declaration.rstrip(";"))
    return found


def first_prose(body):
    """The first paragraph of text in `body`: not a heading, a code block, a table, a list of links or a comment."""
    for paragraph in re.sub(r"```.*?```", "", body, flags=re.S).split("\n\n"):
        paragraph = paragraph.strip()
        if not paragraph or paragraph.startswith(("#", "<!--", "|", "[Back", "- [", "*", ">")):
            continue
        return paragraph
    return ""


def summary_of(text):
    """What the page says the thing does, in its first paragraph, as plain text."""
    paragraph = ""
    for heading in ("What It Does", "What It Builds", "What It Tells You", "What It Returns", "Overview"):
        paragraph = first_prose(section(text, heading))
        if paragraph:
            break
    if not paragraph:  # a page whose description stands under its title, before the first section
        paragraph = first_prose(text.split("\n## ", 1)[0].split("\n", 1)[-1])
    if not paragraph:  # or in the first section after the signature, whatever it is called
        match = re.search(r"^## Signatures?\s*$.*?(?=^## )(.*)", text, re.S | re.M)
        rest = match.group(1) if match else ""
        for heading, body in re.findall(r"^## (.+?)\s*$(.*?)(?=^## |\Z)", rest, re.S | re.M):
            if heading not in ("Parameters", "Returns", "Examples", "Errors", "Notes", "See Also", "Changelog"):
                paragraph = first_prose(body)
                if paragraph:
                    break
    plain = re.sub(r"`([^`]*)`", r"\1", paragraph)
    plain = re.sub(r"\*\*([^*]*)\*\*", r"\1", plain)
    plain = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", plain)
    return " ".join(plain.split())


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--root", required=True, help="the PlussDev checkout the docs sources are in")
    parser.add_argument("--manifest", default=None, help="docs-manifest.json (default: the published one)")
    parser.add_argument("--revision", default=None, help="the docs revision (default: the published one)")
    parser.add_argument("--out", default="docs-api-index.json")
    args = parser.parse_args()
    manifest = json.load(open(args.manifest)) if args.manifest else json.loads(read_published("docs-manifest.json"))
    revision = args.revision or (read_published("docs-source-revision.txt").strip() if not args.manifest else "local")
    entries, missing = [], 0
    for page in manifest:
        path = os.path.join(args.root, page["source"])
        if not os.path.exists(path):
            missing += 1
            continue
        text = open(path, encoding="utf-8").read()
        signatures = signatures_of(text)
        if not signatures:
            continue
        entries.append({"name": page["title"], "slug": page["slug"], "space": page["space"],
                        "signatures": signatures, "summary": summary_of(text)})
    with open(args.out, "w", encoding="utf-8") as handle:
        json.dump({"revision": revision, "entries": entries}, handle, ensure_ascii=False, separators=(",", ":"))
    print("%d of %d pages state a signature; wrote %s (%d KB)%s" % (
        len(entries), len(manifest), args.out, os.path.getsize(args.out) // 1024,
        "; %d sources not found under --root" % missing if missing else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
