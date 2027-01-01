#!/usr/bin/env python3
"""Reads what bench.cpp writes. run.sh calls it.

names <game or driver file>...     the games meant, one on each line
locate <bench> <results>           turns the addresses of crashes into functions and lines
builds <folder>                    compares the big-endian build's results with the little-endian one's
changes <folder> <folder>          compares the big-endian build's results with an earlier run's
pictures <folder> <folder>         puts both builds' pictures side by side, little-endian on the left
"""
import collections
import pathlib
import re
import struct
import subprocess
import sys
import zlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
DRIVERS = ROOT / 'src/burn/drv'
TOOLS = {'big': 'powerpc-linux-gnu-', 'little': ''}
SAMPLE_FRAMES = 20


def driver_files():
    """The driver file of each game."""
    files = {}
    for path in sorted(DRIVERS.rglob('*.cpp')):
        text = path.read_text(errors='replace')
        for name in re.findall(r'struct\s+BurnDriver\w*\s+\w+\s*=\s*\{\s*"([^"]+)"', text):
            files[name] = path.relative_to(DRIVERS).as_posix()
    return files


def names(wanted):
    files = driver_files()
    found = []
    for name in wanted:
        if name.endswith('.cpp'):
            games = [game for game, path in files.items() if path.split('/')[-1] == name.split('/')[-1]]
        else:
            games = [name] if name in files else []
        if not games:
            sys.exit(f'{name}: no such game or driver file')
        found += games
    print('\n'.join(dict.fromkeys(found)))


def load(path):
    games = {}
    for line in path.read_text(errors='replace').splitlines():
        name, *fields = line.split()
        game = dict(field.split('=', 1) for field in fields)
        game['image'] = [sample for sample in game.get('image', '').split(',') if sample]
        games[name] = game
    return games


def locate(bench, path):
    prefix = TOOLS[pathlib.Path(bench).parent.name]
    path = pathlib.Path(path)
    text = path.read_text(errors='replace')
    traces = re.findall(r' trace=([0-9a-f,]+)', text)
    addresses = sorted({address for trace in traces for address in trace.split(',')})
    if not addresses:
        return
    output = subprocess.run([prefix + 'addr2line', '-f', '-C', '-e', bench, *addresses], capture_output=True, text=True,
                            check=True).stdout.splitlines()
    places = {}
    for address, function, line in zip(addresses, output[::2], output[1::2]):
        function = function.split('(')[0].replace(' ', '')
        places[address] = f"{function}@{line.split('/')[-1].split(' ')[0]}"
    path.write_text(re.sub(r' trace=([0-9a-f,]+)',
                           lambda m: ' trace=' + ','.join(places[address] for address in m[1].split(',')), text))


def place(game):
    """Where the game stopped: the nearest function of ours, and the system's it called, if any."""
    trace = game['trace'].split(',')
    for i, step in enumerate(trace):
        if re.search(r'@[\w.]+\.(c|cpp|h):\d', step) and '@bench.cpp' not in step and '@memory.cpp' not in step:
            return step if i == 0 else f"{step}, calling {trace[0].split('@')[0]}"
    return 'a function of the system' if 'address' in game and int(game['address'], 16) else 'a jump to NULL'


def problem(game):
    """What went wrong, or None."""
    state = game['state']
    if state == 'ok':
        return None
    if state not in ('crash', 'timeout'):
        return {'no-roms': 'lacks ROMs', 'no-start': "doesn't start"}[state]
    text = f"{state} at {game['stage']}"
    if game['stage'] == 'run':
        text += f", frame {game['frame']}"
    text += f", in {place(game)}"
    if 'block' in game:
        text += f", {game['offset']} into {game['block']} bytes"
    return text


def image_change(one, other):
    """How many samples of the image differ, and the first's frame. None if they're the same."""
    different = [i for i, (a, b) in enumerate(zip(one['image'], other['image'])) if a != b]
    if not different:
        return None
    return len(different), (different[0] + 1) * SAMPLE_FRAMES


def title(text):
    print(f'\n{text}\n{"-" * len(text)}')


def summary(label, games):
    counts = collections.Counter(game['state'] for game in games.values())
    print(f'{label}: {len(games)} games, ' + ', '.join(f'{counts[state]} {state}' for state in sorted(counts)))


def builds(folder):
    folder = pathlib.Path(folder)
    big, little = load(folder / 'big.txt'), load(folder / 'little.txt')
    files = driver_files()
    summary('Big-endian', big)
    summary('Little-endian', little)
    lost = sorted(big.keys() ^ little.keys())
    if lost:
        print('No result from one of the builds: ' + ', '.join(lost))

    title('Games that stop')
    for name in sorted(big.keys() & little.keys()):
        one, other = problem(big[name]), problem(little[name])
        if not (one or other) or one == other == 'lacks ROMs':
            continue
        note = '' if big[name]['working'] == '1' else ' (marked as not working)'
        if one == other:
            print(f'{name}{note}: {one}, in both builds')
        else:
            print(f"{name}{note}: big-endian {one or 'ok'}; little-endian {other or 'ok'}")

    groups = collections.defaultdict(list)
    totals = collections.Counter()
    compared = 0
    for name in sorted(big.keys() & little.keys()):
        file = files.get(name, '?')
        totals[file] += 1
        if problem(big[name]) or problem(little[name]):
            continue
        compared += 1
        change = image_change(big[name], little[name])
        if change:
            groups[file].append((name, *change, len(big[name]['image'])))
    title('Images that differ between the builds')
    print(f'{sum(map(len, groups.values()))} of {compared} games. First frame seen to differ, and how many samples do.')
    for file in sorted(groups, key=lambda file: (-len(groups[file]), file)):
        print(f'\n{file}: {len(groups[file])} of {totals[file]}')
        for name, count, first, samples in groups[file]:
            colors = f"{big[name]['colors']} and {little[name]['colors']}"
            print(f'  {name}: frame {first}, {count} of {samples}, colors {colors}')


def changes(before, after):
    old, new = (load(pathlib.Path(folder) / 'big.txt') for folder in (before, after))
    title('Changes from the earlier run, big-endian')
    both = sorted(old.keys() & new.keys())
    print(f'{len(both)} games in both runs.')
    counts = collections.Counter()
    for name in both:
        was, now = problem(old[name]), problem(new[name])
        found = []
        if was != now:
            found.append(f"{was or 'ok'}, now {now or 'ok'}")
        change = image_change(old[name], new[name])
        if change:
            found.append(f'image from frame {change[1]}, {change[0]} samples')
        if old[name].get('sound') != new[name].get('sound') and not (was or now):
            found.append('sound')
        if len(old[name]['image']) != len(new[name]['image']) and not (was or now):
            found.append('a run of another length')
        if found:
            counts['changed'] += 1
            print(f"{name}: {'; '.join(found)}")
    print(f"{counts['changed']} changed.")


def read_ppm(path):
    header, pixels = path.read_bytes().split(b'\n', 1)
    _, width, height, _ = header.split()
    return int(width), int(height), pixels


def write_png(path, width, height, rows):
    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    path.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0))
                     + chunk(b'IDAT', zlib.compress(b''.join(b'\0' + row for row in rows))) + chunk(b'IEND', b''))


def pictures(source, target):
    source, target = pathlib.Path(source), pathlib.Path(target)
    target.mkdir(parents=True, exist_ok=True)
    gap = 8
    for path in sorted((source / 'little').glob('*.ppm')):
        other = source / 'big' / path.name
        if not other.exists():
            continue
        width, height, left = read_ppm(path)
        _, _, right = read_ppm(other)
        size = width * 3
        rows = [left[y * size:(y + 1) * size] + b'\x60' * (gap * 3) + right[y * size:(y + 1) * size]
                for y in range(height)]
        write_png(target / f'{path.stem}.png', 2 * width + gap, height, rows)


if __name__ == '__main__':
    command, *arguments = sys.argv[1:]
    if command == 'names':
        names(arguments)
    else:
        {'locate': locate, 'builds': builds, 'changes': changes, 'pictures': pictures}[command](*arguments)
