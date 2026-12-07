"""MkDocs hook for the docs site (mkdocs.yml).

The docs link to files outside docs/ (ROADMAP.md, hardware/, source files)
with relative paths that work on GitHub. The site only holds docs/, so this
rewrites each of those links to the file on GitHub.
"""
import os
import re

REPO = "https://github.com/mndxc/neo-81"
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LINK = re.compile(r"(\]\()([^)\s]+)(\))")


def on_page_markdown(markdown, page, config, files):
    page_dir = os.path.dirname(page.file.src_path)

    def fix(m):
        target = m.group(2)
        if re.match(r"^[a-z]+:|^#|^/", target):
            return m.group(0)
        path, _, anchor = target.partition("#")
        inside = os.path.normpath(os.path.join(page_dir, path))
        if not inside.startswith(".."):
            return m.group(0)
        repo_path = os.path.normpath(os.path.join("docs", page_dir, path))
        kind = "tree" if os.path.isdir(os.path.join(ROOT, repo_path)) else "blob"
        url = f"{REPO}/{kind}/main/{repo_path}" + (f"#{anchor}" if anchor else "")
        return m.group(1) + url + m.group(3)

    return LINK.sub(fix, markdown)
