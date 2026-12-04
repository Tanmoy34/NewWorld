"""Convert a Markdown design doc into styled HTML that Word imports cleanly.

Handles the subset used by Doc/*.md: headings, tables, lists, blockquotes,
horizontal rules, inline bold/italic/code and links. Usage:
    python md_to_docx.py <input.md> <output.html>
"""

import html
import re
import sys


def inline(text):
    text = html.escape(text)
    text = re.sub(r"`([^`]+)`", r'<span class="code">\1</span>', text)
    text = re.sub(r"\*\*([^*]+)\*\*", r"<b>\1</b>", text)
    text = re.sub(r"(?<!\*)\*([^*]+)\*(?!\*)", r"<i>\1</i>", text)
    text = re.sub(r"\[([^\]]+)\]\(([^)]+)\)", r'<a href="\2">\1</a>', text)
    return text


def split_row(line):
    return [c.strip() for c in line.strip().strip("|").split("|")]


def convert(md):
    lines = md.split("\n")
    out = []
    i = 0
    list_open = False

    def close_list():
        nonlocal list_open
        if list_open:
            out.append("</ul>")
            list_open = False

    while i < len(lines):
        line = lines[i]
        stripped = line.strip()

        if not stripped:
            close_list()
            i += 1
            continue

        if re.match(r"^(-{3,}|_{3,}|\*{3,})$", stripped):
            close_list()
            out.append('<p class="rule"></p>')
            i += 1
            continue

        heading = re.match(r"^(#{1,6})\s+(.*)$", stripped)
        if heading:
            close_list()
            level = len(heading.group(1))
            out.append(f"<h{level}>{inline(heading.group(2))}</h{level}>")
            i += 1
            continue

        # Table: a pipe row followed by a separator row.
        if stripped.startswith("|") and i + 1 < len(lines) and re.match(
            r"^\|[\s:|-]+\|$", lines[i + 1].strip()
        ):
            close_list()
            header = split_row(stripped)
            i += 2
            rows = []
            while i < len(lines) and lines[i].strip().startswith("|"):
                rows.append(split_row(lines[i].strip()))
                i += 1
            out.append("<table>")
            out.append(
                "<tr>" + "".join(f"<th>{inline(c)}</th>" for c in header) + "</tr>"
            )
            for row in rows:
                out.append(
                    "<tr>" + "".join(f"<td>{inline(c)}</td>" for c in row) + "</tr>"
                )
            out.append("</table>")
            continue

        if stripped.startswith(">"):
            close_list()
            quote = [stripped.lstrip("> ").rstrip()]
            i += 1
            while i < len(lines) and lines[i].strip().startswith(">"):
                quote.append(lines[i].strip().lstrip("> ").rstrip())
                i += 1
            out.append(f'<p class="note">{inline(" ".join(quote))}</p>')
            continue

        bullet = re.match(r"^(\d+\.|[-*+])\s+(.*)$", stripped)
        if bullet:
            if not list_open:
                out.append("<ul>")
                list_open = True
            item = [bullet.group(2)]
            i += 1
            while i < len(lines) and lines[i].startswith("   ") and lines[i].strip():
                item.append(lines[i].strip())
                i += 1
            out.append(f"<li>{inline(' '.join(item))}</li>")
            continue

        close_list()
        para = [stripped]
        i += 1
        while i < len(lines) and lines[i].strip() and not re.match(
            r"^\s*(#{1,6}\s|\||>|-{3,}|\d+\.\s|[-*+]\s)", lines[i]
        ):
            para.append(lines[i].strip())
            i += 1
        out.append(f"<p>{inline(' '.join(para))}</p>")

    close_list()
    return "\n".join(out)


CSS = """
body { font-family: 'Segoe UI', Calibri, sans-serif; font-size: 11pt; color: #1a1a1a; }
h1 { font-size: 26pt; color: #1f3864; border-bottom: 2px solid #1f3864; padding-bottom: 6px; }
h2 { font-size: 17pt; color: #1f3864; margin-top: 22pt; }
h3 { font-size: 13.5pt; color: #2e5496; margin-top: 16pt; }
h4 { font-size: 11.5pt; color: #2e5496; }
p { line-height: 1.35; }
p.rule { border-top: 1px solid #c0c0c0; height: 1px; margin: 14pt 0; }
p.note { border-left: 4px solid #8faadc; background: #eef3fb; padding: 8px 12px; margin: 10pt 0; }
table { border-collapse: collapse; width: 100%; margin: 10pt 0; font-size: 10pt; }
th { background: #1f3864; color: #ffffff; text-align: left; padding: 6px 8px; border: 1px solid #1f3864; }
td { padding: 5px 8px; border: 1px solid #b4c6e7; vertical-align: top; }
tr:nth-child(even) td { background: #f2f6fc; }
li { line-height: 1.35; margin-bottom: 3px; }
.code { font-family: Consolas, monospace; font-size: 9.5pt; background: #f0f0f0; color: #a31515; }
a { color: #2e5496; }
"""

if __name__ == "__main__":
    src, dst = sys.argv[1], sys.argv[2]
    with open(src, "r", encoding="utf-8") as f:
        body = convert(f.read())
    with open(dst, "w", encoding="utf-8") as f:
        f.write(
            "<html><head><meta charset='utf-8'><style>"
            + CSS
            + "</style></head><body>"
            + body
            + "</body></html>"
        )
    print("wrote " + dst)
