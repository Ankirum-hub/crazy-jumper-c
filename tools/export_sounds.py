#!/usr/bin/env python3
"""Record the web game's synthesised sounds as WAV files.

Usage: python3 tools/export_sounds.py <web src dir> <assets dir> [name ...]

Each sound of SFX.play (game.js) is rendered alone in Chrome headless with an
OfflineAudioContext (tools/sound_jobs.js), trimmed of its silent tail,
normalised and saved as assets/sfx/<name>.wav (mono, 16-bit, 44.1 kHz).
assets/sfx/sfx.txt lists each sound with the gain that undoes the
normalisation:  <name> <gain>
With no names, the world 1 set below is recorded.
"""
import asyncio, os, struct, sys
from playwright.async_api import async_playwright
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from export_sprites import page_html  # noqa: E402

WORLD1 = ['jump', 'land', 'crack', 'crumble', 'rollturn', 'bonk', 'die', 'exit', 'click', 'lever', 'grind', 'stomp', 'fail', 'win', 'crown', 'kiss',
          'squish', 'boing', 'nuke', 'bones', 'sizzle', 'melt', 'blub', 'growl', 'thrust', 'ignite', 'burn', 'poof',
          'valve', 'gurgle', 'burst', 'pour', 'chain', 'thud', 'clunk', 'stakes', 'grab', 'whistle', 'fizz', 'creak',
          'free', 'soul', 'gulp', 'evil', 'scream', 'miss', 'swoosh', 'stab', 'shing', 'pop', 'hmph', 'screech', 'flap',
          'bite', 'slurp', 'shrivel', 'crunch', 'burp', 'suitup', 'splat', 'sob', 'alarm', 'tok', 'chomp']
RATE = 44100


def write_wav(path, samples):
    data = struct.pack('<%dh' % len(samples), *(max(-32767, min(32767, int(round(v * 32767)))) for v in samples))
    with open(path, 'wb') as f:
        f.write(b'RIFF' + struct.pack('<I', 36 + len(data)) + b'WAVEfmt ' +
                struct.pack('<IHHIIHH', 16, 1, 1, RATE, RATE * 2, 2, 16) + b'data' + struct.pack('<I', len(data)) + data)


async def main():
    src, assets, names = sys.argv[1], sys.argv[2], sys.argv[3:] or WORLD1
    html_path = '/tmp/cj_sound_export.html'
    with open(html_path, 'w', encoding='utf-8') as f:
        f.write(page_html(src, 'sound_jobs.js'))
    out = os.path.join(assets, 'sfx')
    os.makedirs(out, exist_ok=True)
    manifest = {}
    mpath = os.path.join(out, 'sfx.txt')
    if os.path.exists(mpath):
        for line in open(mpath):
            if line.strip() and not line.startswith('#'):
                n, g = line.split()
                manifest[n] = g
    async with async_playwright() as p:
        browser = await p.chromium.launch(executable_path=os.environ.get('CHROME', '/usr/bin/google-chrome'),
                                          args=['--no-sandbox', '--autoplay-policy=no-user-gesture-required'])
        page = await browser.new_page()
        errors = []
        page.on('pageerror', lambda e: errors.append(str(e)))
        await page.goto('file://' + html_path)
        await page.wait_for_function('window.__sounds !== undefined')
        for name in names:
            s = await page.evaluate('([n, d]) => window.__sounds.render(n, d)', [name, 11 if name == 'alarm' else 6])
            end = len(s)
            while end > 0 and abs(s[end - 1]) < 1e-4:
                end -= 1
            s = s[:end + int(RATE * 0.01)]
            peak = max((abs(v) for v in s), default=0)
            if peak <= 0:
                print('silent sound', name)
                continue
            k = 0.98 / peak
            write_wav(os.path.join(out, name + '.wav'), [v * k for v in s])
            manifest[name] = '%.5f' % (1 / k)
            print(name, '%.2f s' % (len(s) / RATE), 'peak %.3f' % peak)
        if errors:
            print('page errors:', *errors[:5], sep='\n  ')
        await browser.close()
    with open(mpath, 'w') as f:
        f.write('# <name> <gain>: the recording was normalised; play it at this gain for the web game\'s level\n')
        f.write(''.join('%s %s\n' % (n, manifest[n]) for n in sorted(manifest)))


if __name__ == '__main__':
    asyncio.run(main())
