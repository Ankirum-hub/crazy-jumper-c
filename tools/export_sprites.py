#!/usr/bin/env python3
"""Export the web game's drawings as PNG sprites for the C version.

Usage: python3 tools/export_sprites.py <web src dir> <assets dir> [group ...]

The web game draws everything with Canvas 2D code (art.js, game.js...). This
tool assembles that code like the web build does, adds tools/sprite_jobs.js
inside the same scope, opens it in headless Chrome and runs the drawing
functions on blank canvases at 2x scale. Each sprite is trimmed to its
visible pixels and saved as assets/sprites/<group>/<name>.png; the logical
position of its top-left corner (its origin) goes into
assets/sprites/<group>/sprites.txt, one line per sprite:  <name> <ox> <oy>
(in logical pixels, relative to the point the C code draws it at).

Needs: pip install playwright, and Google Chrome (or set CHROME=path).
"""
import asyncio, base64, os, sys

from playwright.async_api import async_playwright

HERE = os.path.dirname(os.path.abspath(__file__))
FILES = ['levels.js', 'core.js', 'art.js', 'desert.js', 'sea.js', 'ship.js', 'tomb.js', 'temple.js', 'chase.js',
         'light.js', 'hdr.js', 'world2.js', 'oil.js', 'well.js', 'riddle.js', 'game.js']


def page_html(src, jobs_file='sprite_jobs.js'):
    """The web game in one page, with a jobs script appended inside its scope."""
    read = lambda n: open(os.path.join(src, n), encoding='utf-8').read()
    jobs = open(os.path.join(HERE, jobs_file), encoding='utf-8').read()
    script = '(() => {\n"use strict";\n' + '\n'.join(read(n) for n in FILES) + '\n' + jobs + '\n})();'
    return (read('template.html').replace('/*FONTS*/', read('fonts.css')).replace('/*STYLE*/', read('style.css'))
            .replace('/*FAVICON*/', read('favicon.txt').strip()).replace('/*SCRIPT*/', script))


async def main():
    src, assets, groups = sys.argv[1], sys.argv[2], sys.argv[3:]
    html_path = '/tmp/cj_sprite_export.html'
    with open(html_path, 'w', encoding='utf-8') as f:
        f.write(page_html(src))
    async with async_playwright() as p:
        browser = await p.chromium.launch(executable_path=os.environ.get('CHROME', '/usr/bin/google-chrome'),
                                          args=['--no-sandbox'])
        page = await browser.new_page()
        errors = []
        page.on('pageerror', lambda e: errors.append(str(e)))
        await page.goto('file://' + html_path)
        await page.wait_for_function('window.__sprites !== undefined')
        names = await page.evaluate('(groups) => window.__sprites.list(groups)', groups)
        manifests = {}
        for group, name in names:
            r = await page.evaluate('([g, n]) => window.__sprites.render(g, n)', [group, name])
            if not r:
                print('empty sprite', group, name)
                continue
            d = os.path.join(assets, 'sprites', group)
            os.makedirs(d, exist_ok=True)
            with open(os.path.join(d, name + '.png'), 'wb') as f:
                f.write(base64.b64decode(r['png'].split(',', 1)[1]))
            manifests.setdefault(group, []).append(f"{name} {r['ox']:g} {r['oy']:g}")
        for group, lines in manifests.items():
            with open(os.path.join(assets, 'sprites', group, 'sprites.txt'), 'w') as f:
                f.write('# <name> <origin x> <origin y>: logical position of the image\'s top-left corner (images are 2x)\n')
                f.write('\n'.join(lines) + '\n')
            print(group, len(lines), 'sprites')
        if errors:
            print('page errors:', *errors[:5], sep='\n  ')
        await browser.close()


if __name__ == '__main__':
    asyncio.run(main())
