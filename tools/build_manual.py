#!/usr/bin/env python3
"""Builds docs/manual.html, a single page with all the documentation. Requires pandoc.

The text comes from the Markdown files, and the colors and sprites of the picture from
examples/catch/main.c. usage: build_manual.py [output]"""
import base64, html, importlib.util, json, os, re, subprocess, sys
from pathlib import Path

SDK = Path(__file__).resolve().parent.parent
SECTIONS = [('overview', 'Overview', 'README.md'), ('getting-started', 'Getting started', 'docs/getting-started.md'),
            ('tutorial', 'Tutorial', 'docs/tutorial.md'), ('api', 'API reference', 'docs/api.md'), ('colors', 'Colors', None),
            ('tools', 'Tools', 'docs/tools.md'), ('performance', 'Performance', 'docs/performance.md'),
            ('hardware', 'Hardware', 'docs/hardware.md'), ('protocol', 'Protocol', 'docs/protocol.md'),
            ('contributing', 'Contributing', 'CONTRIBUTING.md'), ('listings', 'Listings', None)]
BY_FILE = {f: i for i, _, f in SECTIONS if f}
LISTINGS = {'examples/hello/main.c': 'listing-hello', 'examples/catch/main.c': 'listing-catch'}

spec = importlib.util.spec_from_file_location('palette', SDK / 'tools/make_palette.py')
palette = importlib.util.module_from_spec(spec)
sys.dont_write_bytecode = True
spec.loader.exec_module(palette)
css = lambda c: '#%02x%02x%02x' % palette.rgb(c)


def fix_links(body, section, source):
    """Links between documents become links inside the page. Links to other files of the SDK
    cannot work here, so only their text stays."""
    folder = (SDK / source).parent

    def link(m):
        url, text = html.unescape(m[1]), m[2]
        if url.startswith('http'):
            return m[0]
        path, _, anchor = url.partition('#')
        file = os.path.relpath((folder / path).resolve(), SDK) if path else source
        if file in LISTINGS:
            return f'<a href="#{LISTINGS[file]}">{text}</a>'
        if file in BY_FILE:
            target = BY_FILE[file] + (f'-{anchor}' if anchor else '')
            return f'<a href="#{target}">{text}</a>'
        return text
    return re.sub(r'<a\s+href="([^"]*)"[^>]*>(.*?)</a>', link, body, flags=re.S)


def boxes(body):
    def box(m):
        long = ' long' if m[1].count('\n') > 3 else ''
        return f'<div class="box{long}"><pre><code>{m[1]}</code></pre><button type="button">Copy</button></div>'
    return re.sub(r'<pre[^>]*><code[^>]*>(.*?)</code></pre>', box, body, flags=re.S)


def label_cells(m):
    """On a phone the rows are stacked: cells carry the header of their column."""
    heads = [re.sub('<.*?>', '', h).strip() for h in re.findall(r'<th[^>]*>(.*?)</th>', m[0], re.S)]
    if len(heads) < 3:
        return m[0]

    def row(r):
        n = iter(range(len(heads)))

        def cell(c):
            i = next(n)
            return f'<td data-l="{heads[i]}">' if i and heads[i] else c[0]
        return re.sub(r'<td[^>]*>', cell, r[0])
    return re.sub(r'<tr[^>]*>.*?</tr>', row, m[0], flags=re.S)


DEMO = ('accelerando', 'ACCELERANDO', 'Ten effects and a synthesizer, computed live on the Pico', 'https://youtu.be/wjYhWneF7H0')
GAMES = [('rough_tide', 'Rough Tide', 'A 3D fighting game with eight fighters and one button', 'https://youtu.be/XJDuIPFzxPw'),
         ('pridegrave', 'Pridegrave', 'A third-person hack and slash in a gothic city', 'https://youtu.be/Hsa_EI3XFKc')]


def figure(image, name, text, video=None):
    data = base64.b64encode((SDK / f'docs/img/{image}.png').read_bytes()).decode()
    img = f'<img alt="Screenshot of {name}" width="640" height="448" src="data:image/png;base64,{data}">'
    if video:
        img = f'<a href="{video}">{img}</a>'
        text += f'. <a href="{video}">Watch the video</a>'
    return f'<figure>{img}<figcaption><strong>{name}</strong>. {text}</figcaption></figure>'


def section_html(ident, title, source):
    text = (SDK / source).read_text()
    if ident == 'overview':                                # the page already has its own title and index
        parts = {h: b for h, b in re.findall(r'^## (.*?)\n(.*?)(?=^## |\Z)', text, re.M | re.S)}
        text = '\n'.join(f'## {h}\n{parts[h]}' for h in ('What you get', 'Status', 'Disclaimer', 'License'))
    else:
        text = re.sub(r'\A# .*\n', '', text)
    out = subprocess.run(['pandoc', '-f', 'gfm', '-t', 'html', '--no-highlight', '--wrap=preserve', f'--id-prefix={ident}-',
                          '--shift-heading-level-by=1'], input=text, capture_output=True, text=True, check=True).stdout
    out = boxes(fix_links(out, ident, source))
    out = re.sub(r'<table[^>]*>', '<table class="stack">', out)
    out = re.sub(r'<colgroup>.*?</colgroup>', '', out, flags=re.S)
    out = re.sub(r'<table.*?</table>', label_cells, out, flags=re.S)
    if ident == 'overview':
        shots = [('hello', 'The template for new games'), ('catch', 'The game of the tutorial'), ('sky_clash', 'Polygon fighters for one or two players'),
                 ('video', 'A movie player: 4 grays, 30 pictures per second')]
        games = ('<h3 id="overview-demo">Graphics demo</h3><p>What the hardware can do, in three minutes. The source is in <code>examples/accelerando</code>.</p>'
                 '<div class="shots">' + figure(*DEMO) + '</div>'
                 '<h3 id="overview-games">Games made with the SDK</h3><p>Their source is not in the repository. The videos are on YouTube.</p>'
                 '<div class="shots">' + ''.join(figure(*g) for g in GAMES) + '</div>')
        out = '<div class="shots">' + ''.join(figure(n, n, t) for n, t in shots) + '</div>' + games + out
    return out


COLORS = '''<p>The 128 colors of the GTIA, for <code>gfx_palette</code>, <code>gfx_color</code> and
<code>gfx_split</code>. Rows are hues and columns are brightness. Click one to copy its value. Your TV will
show them a little differently.</p>
<div id="swatches"></div><p id="picked" role="status"></p>'''


def listings():
    out = '<p>The complete source of the two smaller examples. Sky Clash is in <code>examples/sky_clash/main.c</code>.</p>'
    for file, ident in LISTINGS.items():
        code = html.escape((SDK / file).read_text(), quote=False)
        out += (f'<h3 id="{ident}">{file}</h3><details><summary>Show the code</summary><div class="box long"><pre><code>{code}'
                '</code></pre><button type="button">Copy</button></div></details>')
    return out


def picture_data():
    src = (SDK / 'examples/catch/main.c').read_text()
    colors = [int(c, 16) for c in re.search(r'colors\[\] = \{(.*?)\}', src)[1].split(',')]

    def sprite(name):
        m = re.search(rf'GfxSprite {name} = \{{ (\d+), \d+,(.*?), \.tall', src, re.S)
        return {'w': int(m[1]), 'art': ''.join(re.findall(r'"(.*?)"', m[2]))}
    return {'colors': [css(c) for c in colors], 'sky': [css(0x90 + 2 * i) for i in range(6)], 'grass': css(0xC6),
            'apple': sprite('apple'), 'basket': sprite('basket'), 'palette': [css(2 * i) for i in range(128)]}


def main():
    nav, body = '', ''
    for ident, title, source in SECTIONS:
        inner = section_html(ident, title, source) if source else COLORS if ident == 'colors' else listings()
        nav += f'<a href="#{ident}">{title}</a>'
        nav += ''.join(f'<a class="sub" href="#{i}">{re.sub("<.*?>", "", t)}</a>' for i, t in re.findall(r'<h3\s+id="([^"]*)">(.*?)</h3>', inner, re.S))
        body += f'<section id="{ident}"><h2>{title}</h2>\n{inner}</section>\n'
    data = picture_data()
    page = (SDK / 'tools/manual.template.html').read_text()
    for key, value in (('__SKY0__', data['sky'][0]), ('__GRASS__', data['grass']), ('__NAV__', nav), ('__DATA__', json.dumps(data)), ('__MAIN__', body)):
        page = page.replace(key, value)
    ids = re.findall(r'\bid="([^"]+)"', page)
    broken = sorted(set(re.findall(r'href="#([^"]+)"', page)) - set(ids))
    if broken or len(ids) != len(set(ids)):
        sys.exit(f'broken links: {broken}, repeated ids: {sorted({i for i in ids if ids.count(i) > 1})}')
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else SDK / 'docs/manual.html'
    out.write_text(page)
    print(out)


if __name__ == '__main__':
    main()
