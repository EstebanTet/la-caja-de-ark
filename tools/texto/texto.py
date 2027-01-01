#!/usr/bin/env python3
"""Makes app/src/main/assets/ark/texto-es.bin out of correcciones.txt and your own Spanish ROM.

    python3 tools/texto/texto.py game.sfc [--show]

The game writes its texts with a letter a byte and its commonest words in two, so a text that is one letter longer or
shorter still fills the same place with more words written out, or fewer. Each change of the .bin: where it is in the
ROM (3 bytes), how long (1), the sum of what must be there (2) and what goes in its place."""
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
WIDEST = 18  # letters that fit in a line of the talk
LETTERS = {0x20: ' ', 0x60: '?', 0x61: '(', 0x62: ')', 0x6D: '!', 0x6E: ',', 0x6F: ':', 0x76: "'", 0x7F: '.', 0x7B: '+', 0x7C: '-',
           0x7D: '/', 0x3B: 'á', 0x3C: 'é', 0x3D: 'í', 0x3E: 'ñ', 0x3F: 'ó', 0x5B: 'ú', 0x5C: 'ü', 0x5D: '¿', 0x5E: '¡', 0x74: '"', 0xCF: '|', 0xD5: '^'}  # the last two: another line and another window
LETTERS |= {0x21 + i: chr(65 + i) for i in range(26)} | {0x41 + i: chr(97 + i) for i in range(26)} | {0x63 + i: str(i) for i in range(10)}
CODES = {c: k for k, c in LETTERS.items()}
WORDS = {0xE5: 0x12C5F0, 0xE6: 0x12CFA2}
# Words of the dictionary that no text uses, and what goes in their place: with these the longer ones fit.
SPARE = {(0xE5, 5): ' es', (0xE5, 7): 'del ', (0xE5, 227): 'una', (0xE5, 229): 'ent', (0xE5, 231): 'o s', (0xE5, 235): 'ado', (0xE5, 237): 'que', (0xE5, 238): 'mpue',
         (0xE5, 239): ' de', (0xE6, 251): 'verdad'}
NAMES = (0x038A88, 0x038B47, 0x03E9AA, 0x16DB27, 0x1288BB)  # those of places and things, too short to be found alone


def words(rom):
    out = {}
    for code, table in WORDS.items():
        for k in range(256):
            p = (rom[table + 2 * k] | rom[table + 2 * k + 1] << 8) | (table & 0x3F0000)
            s = ''
            while rom[p] in LETTERS and rom[p] not in (0xCF, 0xD5):
                s += LETTERS[rom[p]]
                p += 1
            out[code, k] = s
    return out


def stretch(rom, at, known):
    """The text from [at], and its pieces: (where, bytes, letters)."""
    pieces = []
    while at < len(rom):
        c = rom[at]
        if c in WORDS and at + 1 < len(rom) and known[c, rom[at + 1]]:
            pieces.append((at, 2, known[c, rom[at + 1]]))
        elif c in LETTERS:
            pieces.append((at, 1, LETTERS[c]))
        else:
            break
        at += pieces[-1][1]
    return pieces


def texts(rom, known):
    at = 0x080000
    while at < 0x180000:
        p = stretch(rom, at, known) if rom[at] != 0x20 else []
        s = ''.join(x[2] for x in p)
        if at in NAMES or len(s) >= 6 and (sum(c.islower() for c in s) > len(s) * .5):
            yield p
        at = max(at + 1, p[-1][0] + p[-1][1] if p else 0)
    for n in NAMES:
        if n < 0x080000: yield stretch(rom, n, known)


def packed(text, size, short):
    """[text] in exactly [size] bytes, or None. [short]: the words that may go in two bytes."""
    best = [{0: b''}] + [{} for _ in text]
    for i in range(len(text)):
        for n, done in best[i].items():
            if n + 1 <= size: best[i + 1].setdefault(n + 1, done + bytes([CODES[text[i]]]))
            if n + 2 > size: continue
            for word, code in short.items():
                if text.startswith(word, i): best[i + len(word)].setdefault(n + 2, done + bytes(code))
    return best[-1].get(size)


def rules():
    for line in (HERE / 'correcciones.txt').read_text(encoding='utf8').split('\n'):
        if not line or line[0] == '#': continue
        old, new = line.split(' > ', 1)
        whole, last = old[0] == '@', old[-1] == '$'
        old = old.lstrip('@').rstrip('$')
        pattern = r'([ |^]+)'.join(re.escape(w) for w in re.split(r'[ |]', old))
        if last: pattern += r'\Z'
        if whole or old[0].isalnum(): pattern = r'(?<!\w)' + pattern
        if whole or old[-1].isalnum(): pattern += r'(?!\w)'
        yield line, re.compile(pattern), new


def put(new, match):
    """[new] with the ends of line of what it takes the place of."""
    gaps = match.groups()
    said = new.split(' ')
    if '|' in new or len(said) == 1: return new
    if len(said) - 1 == len(gaps): return said[0] + ''.join(g + w for g, w in zip(gaps, said[1:]))
    out, breaks = said[0], len(re.findall(r'[|^]', ''.join(gaps)))
    column = len(re.split(r'[|^]', match.string[:match.start()])[-1]) + len(out)
    for w in said[1:]:
        if column + 1 + len(w) > WIDEST and breaks:
            out, column, breaks = out + '|' + w, len(w), breaks - 1
        else:
            out, column = out + ' ' + w, column + 1 + len(w)
    return out


def gather(text):
    """The word or two that are left alone in another window go in the one before, if there is room with other lines."""
    if len(text) < 14: return text
    pages = text.split('^')
    n = 1
    while n < len(pages):
        was, left = pages[n - 1].rstrip(' |'), pages[n].strip(' |')
        few = len(re.split(r'[ |]+', left)) <= 2
        if not (few and left and was and '||' not in left and (was[-1] not in '.!?:"' or len(left) <= 12 and left[0].islower())):
            n += 1
            continue
        named = len(was) - len(was.lstrip('|'))  # the line of who speaks
        lines = was[named:].split('|')
        # The first may go on after a name that is not here: it stays as it is.
        kept = [lines.pop(0)] if n == 1 and not named and not (lines[0][:1].isupper() or lines[0][:1] in '¡¿') else []
        rest = re.sub(r'(\w)-\|(?=[a-zñáéíóú])', r'\1', '|'.join(lines + [left]))
        for word in rest.replace('|', ' ').split():
            if len(kept) > (1 if lines != was[named:].split('|') else 0) and len(kept[-1]) + 1 + len(word) <= WIDEST: kept[-1] += ' ' + word
            else: kept.append(word)
        if len(kept) + named > 4:
            ALONE.append((was, left))
            n += 1
            continue
        pages[n - 1] = '|' * named + '|'.join(kept)
        del pages[n]
    return '^'.join(pages)


ALONE, BLANKS = [], []


def padded(text, more):
    """[text] with [more] blanks, where they are not seen: at the ends of the lines that have room, those of its last first."""
    parts = re.split(r'([|^])', text)
    for i in [*range(len(parts) - 3, 0, -2)]:
        n = min(more, WIDEST - 1 - len(parts[i]), 8)
        if n > 0 and parts[i]:
            parts[i] += ' ' * n
            more -= n
    return ''.join(parts) + ' ' * more


def change(rom, at, new):
    if len(new) > 255: return change(rom, at, new[:255]) + change(rom, at + 255, new[255:])
    was = rom[at:at + len(new)]
    return at.to_bytes(3, 'little') + bytes([len(new)]) + (sum(was) & 0xFFFF).to_bytes(2, 'little') + new


def main():
    rom = Path(sys.argv[1]).read_bytes()
    rom = rom[len(rom) % 1024:]
    known = words(rom)
    out, bad = [], 0
    room = {}
    for (code, k), word in SPARE.items():
        table = WORDS[code]
        room[code, k] = ((rom[table + 2 * k] | rom[table + 2 * k + 1] << 8) | (table & 0x3F0000), len(known[code, k]))
        if len(word) > room[code, k][1]: raise SystemExit('no room for ' + word)
    before = dict(known)
    for at, word in SPARE.items():
        if not word: del known[at]; continue
        known[at] = word
        place, size = room[at]
        # A word ends where a code begins: the one that ends it now goes behind the new one.
        new = bytes(CODES[c] for c in word) + rom[place + size:place + size + 1]
        out.append(change(rom, place, new + rom[place + len(new):place + size + 1]))
    short = {}
    for code, w in known.items():
        if len(w) > 2 and '|' not in w: short.setdefault(w, code)
    every = list(rules())
    used = {r[0]: 0 for r in every}
    for pieces in texts(rom, before):
        old = new = ''.join(p[2] for p in pieces)
        for line, pattern, to in every:
            new, n = pattern.subn(lambda m: put(to, m), new)
            used[line] += n
        new = gather(new)
        if new == old: continue
        wide = max(map(len, re.split(r'[|^]', new))) > max(WIDEST, max(map(len, re.split(r'[|^]', old))))
        if wide or max(x.count('|') for x in new.split('^')) > max(3, *(x.count('|') for x in old.split('^'))):
            print('WIDE' if wide else 'TALL', old, '=>', new)
            bad += 1
        # The smallest place around the change where it fits exactly.
        first = next(i for i in range(len(old)) if old[:i + 1] != new[:i + 1]) if not new.startswith(old) else len(old)
        a = 0
        starts = [0]
        for p in pieces: starts.append(starts[-1] + len(p[2]))
        while a + 1 < len(pieces) and starts[a + 1] <= first: a += 1
        tail = 0
        while tail < min(len(old), len(new)) - first and old[-1 - tail] == new[-1 - tail]: tail += 1
        z = len(pieces)
        while z > a + 1 and starts[z - 1] >= len(old) - tail: z -= 1
        # The names and what the things are, in bank D2 and before, are only written with letters.
        some = short if any(p[1] == 2 for p in pieces) or pieces[0][0] >= 0x080000 and pieces[0][0] >> 16 != 0x12 else {}
        done = None
        while True:
            size = sum(p[1] for p in pieces[a:z])
            text = new[starts[a]:len(new) - (len(old) - starts[z])]
            done = packed(text, size, some)
            if done or a == 0 and z == len(pieces): break
            if z < len(pieces): z += 1
            else: a -= 1
        if not done:  # shorter than it can be made: blanks at its end
            for more in range(1, 24):
                done = packed(padded(new, more), size, some)
                if done: break
            if done: BLANKS.append((more, new[-40:]))
        if not done:
            print('LONG', repr(new), size)
            bad += 1
            continue
        at = pieces[a][0]
        out.append(change(rom, at, done))
        if '--show' in sys.argv: print('%06X %s => %s' % (at + 0xC00000, old, new))
    if '--show' in sys.argv:
        for x in ALONE: print('ALONE', *x)
        for x in BLANKS: print('BLANKS', *x)
    for line, n in used.items():
        if not n: print('UNUSED', line)
    (HERE.parents[1] / 'app/src/main/assets/ark/texto-es.bin').write_bytes(b''.join(out))
    print(len(out), 'changes,', sum(map(len, out)), 'bytes,', bad, 'to look at')


main()
