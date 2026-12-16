#!/usr/bin/env python3
"""Build Photeko's built-in help (Help > Contents, F1) from the manuals.

    python3 tools/make-help.py

Reads MANUAL.pt_BR.md and MANUAL.en.md and writes doc/<lang>/html/index.html,
a single offline page with a table of contents and the screenshots from
doc/<lang>/images/.  Needs python3-markdown (only to regenerate the help; the
generated pages are kept in the repository, so building Photeko does not).
"""
import html
import os
import re
import sys

try:
    import markdown
except ImportError:
    sys.exit("python3-markdown is needed: sudo apt install python3-markdown")

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# heading (start of the line) -> figures placed right after it
FIGURES = {
    "pt_BR": {
        "## 1. ": [("welcome.jpg", "A tela inicial: escolha o tipo de vídeo e o formato.")],
        "## 2. ": [("window.jpg", "A janela do Photeko.", [
            "Barra de cima: novo, abrir, salvar, <b>Fotos</b>, <b>Vídeo</b>, <b>Música</b>, <b>Propriedades</b> e as ferramentas dos slides.",
            "Prévia (play), <b>Salvar imagem</b>, <b>Exportar</b> e o menu ☰ com todos os comandos.",
            "Prévia do vídeo. Clique num título ou numa logo para movê-lo ou mudar o tamanho.",
            "Player: início, voltar 5 s, tocar/pausar (Espaço), avançar 5 s e o relógio.",
            "Painel lateral: <b>Mídia</b>, <b>Vídeo</b> (Transição, Movimento, Texto, Efeitos), <b>Áudio</b> e <b>Mensagens</b>.",
            "<b>Miniaturas</b> dos slides ou <b>Linha do tempo</b>.",
        ])],
        "### Mídia do projeto": [("media.png", "A aba Mídia: arraste fotos, vídeos e músicas para a linha do tempo.")],
        "## 4. ": [("transitions.png", "O seletor de transições, com as famílias Modern e Cinematic no topo.")],
        "## 6. ": [("text.jpg", "Um título selecionado: o painel Texto edita o modelo, os textos, as cores e a fonte.")],
        "### Mover e redimensionar": [("drag.jpg", "Arrastando um título na prévia: o contorno azul e os cantos mostram a seleção.")],
        "## 7. ": [("effects.jpg", "A aba Efeitos, com o desfoque do fundo e as logos do projeto.")],
        "## 10. ": [("timeline.jpg", "A linha do tempo: slides (V1), títulos (T1 e T2), som do clipe (A1) e músicas (A2–A4).")],
        "## 12. ": [("export.png", "A janela de exportação, com o resumo do vídeo.")],
    },
    "en": {
        "## 1. ": [("welcome.jpg", "The welcome screen: pick the kind of video and the format.")],
        "## 2. ": [("window.jpg", "The Photeko window.", [
            "Top bar: new, open, save, <b>Add pictures</b>, <b>Add video</b>, <b>Add music</b>, <b>Video properties</b> and the slide tools.",
            "Preview (play), <b>Save image</b>, <b>Export</b> and the ☰ menu with every command.",
            "Video preview. Click a title or a logo to move it or change its size.",
            "Player: start, back 5 s, play/pause (Space), forward 5 s and the clock.",
            "Side panel: <b>Media</b>, <b>Video</b> (Transition, Motion, Text, Effects), <b>Audio</b> and <b>Messages</b>.",
            "Slide <b>Thumbnails</b> or the <b>Timeline</b>.",
        ])],
        "### Project media": [("media.png", "The Media tab: drag photos, videos and music onto the timeline.")],
        "## 4. ": [("transitions.png", "The transition picker, with the Modern and Cinematic families at the top.")],
        "## 6. ": [("text.jpg", "A selected title: the Text panel edits the template, the texts, the colours and the font.")],
        "### Move and resize": [("drag.jpg", "Dragging a title in the preview: the blue outline and the corners show the selection.")],
        "## 7. ": [("effects.jpg", "The Effects tab, with background blur and the project's logos.")],
        "## 10. ": [("timeline.jpg", "The timeline: slides (V1), titles (T1 and T2), clip sound (A1) and music (A2–A4).")],
        "## 12. ": [("export.png", "The export window, with the video summary.")],
    },
}

TEXT = {
    "pt_BR": dict(title="Ajuda do Photeko", toc="Conteúdo", other="English", other_href="../en/index.html",
                  foot="Photeko — desenvolvido por Marcelo Pires · baseado no Imagination · GNU GPL"),
    "en": dict(title="Photeko help", toc="Contents", other="Português (Brasil)", other_href="../pt_BR/index.html",
               foot="Photeko — developed by Marcelo Pires · based on Imagination · GNU GPL"),
}

CSS = """
:root{--accent:#d62882;--ink:#1d1f26;--soft:#5b6070;--line:#e3e5ec;--bg:#f7f7fa;--card:#fff}
*{box-sizing:border-box}
body{margin:0;font:16px/1.6 "Inter","Cantarell","Noto Sans","DejaVu Sans",sans-serif;color:var(--ink);background:var(--bg)}
header{background:linear-gradient(120deg,#2b1640,#6a1f6e 60%,#d62882);color:#fff;padding:28px 32px}
header h1{margin:0;font-size:30px;letter-spacing:.2px}
header p{margin:6px 0 0;opacity:.85}
header a{color:#fff}
.wrap{display:flex;max-width:1280px;margin:0 auto}
nav{position:sticky;top:0;align-self:flex-start;width:270px;flex:none;max-height:100vh;overflow:auto;padding:24px 18px;font-size:14.5px}
nav h2{font-size:12px;text-transform:uppercase;letter-spacing:1px;color:var(--soft);margin:0 0 10px}
nav ul{list-style:none;margin:0;padding:0}
nav li{margin:2px 0}
nav li li{margin-left:12px;font-size:13.5px}
nav a{display:block;padding:4px 8px;border-radius:6px;color:var(--ink);text-decoration:none}
nav a:hover{background:#ece6f2}
main{flex:1;min-width:0;padding:24px 36px 60px;background:var(--card);border-left:1px solid var(--line)}
main h1{display:none}
h2{font-size:24px;margin:40px 0 10px;padding-top:12px;border-top:1px solid var(--line)}
h3{font-size:18.5px;margin:28px 0 8px}
a{color:#a3186a}
code{background:#f1eef5;border-radius:4px;padding:1px 5px;font-size:.92em}
table{border-collapse:collapse;margin:14px 0;width:100%;font-size:15px}
th,td{border:1px solid var(--line);padding:7px 10px;text-align:left;vertical-align:top}
th{background:#f3f0f7}
figure{margin:18px 0 24px;padding:12px;background:var(--bg);border:1px solid var(--line);border-radius:12px}
figure img{display:block;max-width:100%;height:auto;margin:0 auto;border-radius:6px;box-shadow:0 4px 18px rgba(30,20,50,.18)}
figcaption{margin-top:10px;color:var(--soft);font-size:14.5px;text-align:center}
ol.legend{margin:12px 6px 0;padding:0;list-style:none;counter-reset:n;font-size:15px}
ol.legend li{counter-increment:n;position:relative;padding:4px 0 4px 38px}
ol.legend li::before{content:counter(n);position:absolute;left:0;top:3px;width:26px;height:26px;border-radius:50%;
  background:var(--accent);color:#fff;font-weight:700;font-size:14px;display:flex;align-items:center;justify-content:center}
footer{color:var(--soft);font-size:13.5px;text-align:center;padding:24px}
@media (max-width:900px){.wrap{display:block}nav{position:static;width:auto;max-height:none}main{padding:18px}}
"""


def figure_html(spec):
    img, caption = spec[0], spec[1]
    out = ['<figure>', f'<img src="images/{img}" alt="{html.escape(caption)}" loading="lazy">',
           f'<figcaption>{html.escape(caption)}</figcaption>']
    if len(spec) > 2:
        out.append('<ol class="legend">' + "".join(f"<li>{t}</li>" for t in spec[2]) + "</ol>")
    out.append('</figure>')
    return "\n".join(out)


def build(lang):
    src = os.path.join(ROOT, f"MANUAL.{lang}.md")
    lines = open(src, encoding="utf-8").read().splitlines()
    figs = FIGURES[lang]
    out, used = [], set()
    for line in lines:
        # sub-items written with 3 spaces ("1. x" / "   - y") need 4 for python-markdown
        if re.match(r"^ {3}- ", line):
            line = " " + line
        out.append(line)
        for key, specs in figs.items():
            if line.startswith(key) and key not in used:
                used.add(key)
                out.append("")
                out.extend(figure_html(s) for s in specs)
                out.append("")
    missing = set(figs) - used
    if missing:
        sys.exit(f"{lang}: headings not found for figures: {sorted(missing)}")
    for key, specs in figs.items():
        for s in specs:
            if not os.path.exists(os.path.join(ROOT, "doc", lang, "images", s[0])):
                sys.exit(f"{lang}: missing image {s[0]}")

    md = markdown.Markdown(extensions=["tables", "toc", "sane_lists"],
                           extension_configs={"toc": {"toc_depth": "2-3"}})
    body = md.convert("\n".join(out))
    t = TEXT[lang]
    title = re.sub(r"<[^>]+>", "", lines[0].lstrip("# ")) if lines else t["title"]
    page = f"""<!DOCTYPE html>
<html lang="{lang.replace('_', '-')}">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{html.escape(t['title'])}</title>
<style>{CSS}</style>
</head>
<body>
<header><h1>{html.escape(title)}</h1>
<p>{html.escape(t['title'])} · <a href="{t['other_href']}">{html.escape(t['other'])}</a></p></header>
<div class="wrap">
<nav><h2>{html.escape(t['toc'])}</h2>{md.toc}</nav>
<main>
{body}
</main>
</div>
<footer>{html.escape(t['foot'])}</footer>
</body>
</html>
"""
    dst = os.path.join(ROOT, "doc", lang, "html", "index.html")
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with open(dst, "w", encoding="utf-8") as f:
        f.write(page)
    print("wrote", os.path.relpath(dst, ROOT))


if __name__ == "__main__":
    for lang in ("pt_BR", "en"):
        build(lang)
