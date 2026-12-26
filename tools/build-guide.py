#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Print the canonical Markdown guide with markdown-it-py and Chromium."""

from html import escape
from pathlib import Path
import re
import subprocess
import tempfile
import xml.etree.ElementTree as ET

from markdown_it import MarkdownIt


ROOT = Path(__file__).resolve().parents[1]
DOCS = ROOT / "docs"
BUILD = ROOT / "build"
PDF = BUILD / "developer-guide.pdf"
EDITION = "AGONVEC 0.1.11"


def render():
    md = MarkdownIt().enable("table")
    pages = (DOCS / "developer-guide.md").read_text(encoding="utf-8").split("<!-- page -->")
    contents, sheets = [], []
    chapter = "Architecture & Developer Guide"
    for number, page in enumerate(pages, 1):
        heading = re.search(r"^## (.+)$", page, re.M)
        if heading:
            chapter = escape(heading[1])
            contents.append(f'<a href="#p{number}">{chapter}<b>{number:02}</b></a>')
        tokens = md.parse(page)
        for token in tokens:
            for child in token.children or []:
                if child.type == "image":
                    path = child.attrGet("src")
                    if not (DOCS / path).is_file():
                        raise FileNotFoundError(path)
                    child.attrSet("src", "../docs/" + path)
                if child.type == "link_open":
                    href = child.attrGet("href")
                    if not href.startswith("https://"):
                        # Local paths belong to the Markdown, never to PDF annotations.
                        if not (DOCS / href.split("#")[0]).exists():
                            raise FileNotFoundError(href)
                        del child.attrs["href"]
        body = md.renderer.render(tokens, md.options, {})
        sheets.append(f"""<section id="p{number}">
            <header><strong>AGONVEC</strong> {chapter}</header>
            <main>{body}</main>
            <footer>{EDITION} &nbsp; / &nbsp; DEVELOPER GUIDE
                <b>{number:02} &nbsp; / &nbsp; {len(pages)}</b></footer>
            </section>""")
    toc = "<nav><h3>Contents</h3>" + "".join(contents) + "</nav>"
    sheets[0] = sheets[0].replace("</main>", toc + "</main>")
    css = (ROOT / "tools" / "guide.css").read_text(encoding="utf-8")
    return ('<!doctype html><html lang="en"><meta charset="utf-8">'
            '<title>AGONVEC Architecture &amp; Developer Guide</title>'
            f'<style>{css}</style><body>{"".join(sheets)}</body></html>')


def normalize_pdf(data):
    # Keep every replacement the same length so cross-reference offsets stay valid.
    head, sep, body = data.partition(b"endobj")
    head = re.sub(rb"/(?:Creation|Mod)Date \(D:[^)]*\)", lambda m: b" " * len(m[0]), head)
    # Skia assigns variable DOM IDs to tagged table headers. Rename definitions
    # and references together, preserving the sorted order in the PDF ID tree.
    node = re.compile(rb"\(node\d{8}\)")
    ids = sorted(set(node.findall(body)))
    names = {key: b"(node%08d)" % i for i, key in enumerate(ids)}
    return head + sep + node.sub(lambda m: names[m[0]], body)


def check_layout(data, expected):
    """Catch content crossing the print margins or colliding with a footer."""
    xml = subprocess.check_output(["pdftotext", "-bbox", "-", "-"], input=data)
    pages = ET.fromstring(xml).findall(".//{*}page")
    if len(pages) != expected:
        raise SystemExit(f"Expected {expected} sheets, got {len(pages)} PDF pages")
    for number, page in enumerate(pages, 1):
        words = page.findall(".//{*}word")
        # A4 coordinates in points. Reserve the bottom 56 pt for the footer.
        footer = " ".join(w.text for w in words if float(w.get("yMax")) > 786)
        if footer != f"{EDITION} / DEVELOPER GUIDE {number:02} / {expected}":
            raise SystemExit(f"Check footer clearance on page {number}")
        if any(float(w.get("xMin")) < 49 or float(w.get("xMax")) > 546 for w in words):
            raise SystemExit(f"Check horizontal overflow on page {number}")


def main():
    BUILD.mkdir(exist_ok=True)
    html = BUILD / "developer-guide.html"
    markup = render()
    html.write_text(markup, encoding="utf-8")
    with tempfile.TemporaryDirectory(dir=BUILD) as profile:
        output = Path(profile) / PDF.name
        subprocess.run(["chromium", "--headless", "--disable-gpu",
                        "--disable-background-networking", "--no-pdf-header-footer",
                        f"--user-data-dir={profile}", f"--print-to-pdf={output}",
                        html.as_uri()], check=True)
        data = normalize_pdf(output.read_bytes())
    if b"file:///" in data:
        raise SystemExit("Local file link in PDF")
    check_layout(data, markup.count("<section "))
    PDF.write_bytes(data)
    print(PDF.relative_to(ROOT), f"({len(data):,} bytes)")


if __name__ == "__main__":
    main()
