"""Compare FrankyRenderer with MPC Video Renderer and Windows' EVR.

Plays each file with every renderer through the same player steps and reports
where FrankyRenderer alone differs (docs/player-tests.md).

    python src/Tests/compare_renderers.py [FILE ...]   default: player_matrix.json
"""

import argparse
import concurrent.futures
import ctypes
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import uuid
import winreg

import numpy

from run_tests import remove_test_settings

ROOT = Path(__file__).resolve().parents[1]
PROGRAM = ROOT / 'build' / 'bin' / 'test_renderer_comparison.exe'
# Name, renderer, decoding. The references always get software decoding.
RUNS = (('Franky', 'franky', 'none'), ('Franky D3D11', 'franky', 'd3d11'),
        ('MPC VR', 'mpcvr', 'none'), ('EVR', 'evr', 'none'))
MAX_SHIFT = 1.5       # pixels; an upscaled picture: 3/4 of a pixel of the video
NOT_IMPLEMENTED = '80004001'
MAX_BOX = 2           # pixels
MIN_LIKENESS = .6     # correlation of the edges in the picture
MAX_COLOUR = 8        # of 255, average of the picture's blocks


def play(path, renderer, decoding, folder, slot, settle, dll):
    folder.mkdir(parents=True)
    key = r'Software\PlaceboRendererTest_' + uuid.uuid4().hex
    env = dict(os.environ, PLACEBO_RENDERER_TEST_ROOT=key, PLACEBO_RENDERER_TEST_DEFER_APPLY='1')
    command = [str(PROGRAM), str(path), renderer, str(folder), '--hw', decoding, '--slot', str(slot),
               '--settle', str(settle)]
    if renderer == 'franky' and dll:
        command += ['--dll', str(Path(dll).resolve())]
    try:
        with winreg.CreateKey(winreg.HKEY_CURRENT_USER, key) as settings:
            winreg.SetValueEx(settings, 'AutoHDR', 0, winreg.REG_DWORD, 0)
        done = subprocess.run(command, cwd=ROOT, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=150)
        text = done.stdout.decode(errors='replace').strip()
        error = None if done.returncode == 0 else text or f'exit {done.returncode & 0xffffffff:#x}'
    except subprocess.TimeoutExpired:
        error = 'timeout'
    finally:
        remove_test_settings(key)
    result = {'error': error, 'answers': {}, 'pictures': {}, 'times': {}, 'format': None, 'folder': folder}
    report = folder / 'report.txt'
    for line in report.read_text(encoding='utf-8', errors='replace').splitlines() if report.is_file() else ():
        part = line.split('\t')
        if part[0] == 'answer':
            result['answers'][part[1], part[2]] = (part[3], tuple(float(v) for v in part[4].split()))
        elif part[0] == 'picture':
            result['pictures'][part[2]] = folder / f'{part[1]}.bin'
            result['times'][part[2]] = int(part[3])
        elif part[0] == 'format':
            result['format'] = part[1:]
    if (folder / 'still.bin').is_file():
        result['pictures']['still image'] = folder / 'still.bin'
    return result


def load(path):
    data = numpy.fromfile(path, numpy.uint8)
    width, height = data[:8].view(numpy.int32)
    return data[8:].reshape(height, width, 4)[:, :, 2::-1].astype(numpy.float32)


def box(picture):
    """Where the picture is: without the black around it."""
    bright = picture.max(axis=2) > 24
    rows = numpy.flatnonzero(bright.mean(axis=1) > .02)
    columns = numpy.flatnonzero(bright.mean(axis=0) > .02)
    return (columns[0], rows[0], columns[-1] + 1, rows[-1] + 1) if len(rows) and len(columns) else (0, 0, 0, 0)


def edges(picture):
    """Brightness steps, mostly independent of tone mapping and sharpness."""
    grey = numpy.log1p(picture.mean(axis=2))
    dy, dx = numpy.gradient(grey)
    return numpy.minimum(numpy.hypot(dx, dy), .5)


def likeness(a, b):
    a, b = a - a.mean(), b - b.mean()
    size = numpy.sqrt((a * a).sum() * (b * b).sum())
    return float((a * b).sum() / size) if size > 1e-6 else 0.


def blocks(picture, columns=32, rows=18):
    height, width = picture.shape[0] // rows * rows, picture.shape[1] // columns * columns
    return picture[:height, :width].reshape(rows, height // rows, columns, width // columns, -1).mean(axis=(1, 3))


def coarse(grid):
    """Edges averaged over small blocks: one pixel of shift or blur hardly changes them."""
    return blocks(grid[:, :, None], min(160, grid.shape[1]), min(90, grid.shape[0]))[:, :, 0]


def shift(a, b):
    """The largest shift between the same parts of both pictures, in pixels."""
    worst = (0., 0., 0.)
    height, width = a.shape
    for top in (0, height // 2):
        for left in (0, width // 2):
            part = numpy.s_[top:top + height // 2, left:left + width // 2]
            p, q = a[part] - a[part].mean(), b[part] - b[part].mean()
            if p.std() < .01 or q.std() < .01:
                continue
            window = numpy.outer(numpy.hanning(p.shape[0]), numpy.hanning(p.shape[1]))
            cross = numpy.fft.fft2(p * window) * numpy.conj(numpy.fft.fft2(q * window))
            # Between plain and phase correlation: sharp peak, little noise.
            found = numpy.fft.ifft2(cross / numpy.sqrt(numpy.abs(cross) + 1e-9)).real
            y, x = numpy.unravel_index(found.argmax(), found.shape)
            near = found[y, x]
            place = []
            for at, size, line in ((y, found.shape[0], found[:, x]), (x, found.shape[1], found[y])):
                before, after = line[at - 1], line[(at + 1) % size]
                curve = before - 2 * near + after
                place.append((at + size // 2) % size - size // 2 + (.5 * (before - after) / curve if curve else 0))
            distance = float(numpy.hypot(*place))
            down, right = (int(round(v)) for v in place)
            if distance > worst[0] and (down or right):
                # Patterns correlate with themselves: the shift must really make the parts alike.
                high, wide = p.shape
                moved = likeness(p[max(0, down):high + min(0, down), max(0, right):wide + min(0, right)],
                                 q[max(0, -down):high - max(0, down), max(0, -right):wide - max(0, right)])
                if moved < likeness(p, q) + .1:
                    continue
                worst = (distance, float(place[1]), float(place[0]))
    return worst


def differences(one, other, colours, video_height):
    """What differs between two renderers' pictures of one step."""
    a, b = load(one), load(other)
    if a.shape != b.shape:
        return [f'size {a.shape[1]}x{a.shape[0]} instead of {b.shape[1]}x{b.shape[0]}']
    dark_a, dark_b = a.max() < 32, b.max() < 32
    if dark_a or dark_b:
        return [] if dark_a and dark_b else ['black' if dark_a else 'not black']
    found = []
    allowed = max(MAX_SHIFT, .75 * a.shape[0] / video_height)
    edge_a, edge_b = edges(a), edges(b)
    small_a, small_b = coarse(edge_a), coarse(edge_b)
    same = likeness(small_a, small_b)
    for turned, name in ((small_b[::-1], 'upside down'), (small_b[:, ::-1], 'mirrored'),
                         (small_b[::-1, ::-1], 'turned by 180 degrees')):
        if likeness(small_a, turned) > max(same + .2, MIN_LIKENESS):
            found.append(name)
    distance, x, y = shift(edge_a, edge_b)
    box_a, box_b = box(a), box(b)
    if max(abs(p - q) for p, q in zip(box_a, box_b)) > MAX_BOX and (same < .9 or distance > allowed):
        found.append('picture at {},{}-{},{} instead of {},{}-{},{}'.format(*box_a, *box_b))
    if not found and distance > allowed and same > .3:
        found.append(f'shifted by {x:+.1f},{y:+.1f}')
    if not found and same < MIN_LIKENESS:
        found.append(f'another picture (likeness {same:.2f})')
    if not found and colours:
        change = blocks(a) - blocks(b)
        if numpy.abs(change).mean() > MAX_COLOUR:
            found.append('colours differ by {:.0f} (red {:+.0f}, green {:+.0f}, blue {:+.0f})'.format(
                numpy.abs(change).mean(), *change.mean(axis=(0, 1))))
    return found


def shape(answer, name):
    """An aspect ratio is the same as 16:9 or 1920:1080."""
    code, values = answer
    if name == 'GetPreferredAspectRatio' and len(values) == 2 and values[1]:
        return code, (round(values[0] / values[1], 2),)
    return code, values


def say(answer):
    code, values = answer
    return ' '.join(f'{v:g}' for v in values) if values else code


def compare(runs, ignored, pictures=True):
    """Lines for what only FrankyRenderer does, and for what the references disagree on."""
    ours, open_questions = {}, []
    references = {name: runs[name] for name in ('MPC VR', 'EVR') if not runs[name]['error']}
    kind = next((run['format'] for run in runs.values() if run['format']), None)
    height = int(kind[1].split('x')[1]) if kind else 1080
    height = abs(height)
    # FrankyRenderer converts the older primaries of SD video, the others do not.
    colours = bool(kind) and kind[2] not in ('15', '16') and height > 576
    interlaced = bool(kind) and kind[3] == '1'
    # MPC Video Renderer counts in square pixels; EVR and FrankyRenderer in those of the video.
    size = ('paused', 'GetVideoSize')
    own_pixels = 'EVR' in references and references['EVR']['answers'].get(size) == runs['Franky']['answers'].get(size)
    disagree = {}
    if len(references) == 2:
        first, second = references.values()
        for step in first['pictures'].keys() & second['pictures'].keys():
            disagree[step] = differences(first['pictures'][step], second['pictures'][step], colours, height)
    for name in ('Franky', 'Franky D3D11'):
        run = runs[name]
        if run['error']:
            ours[name, 'run'] = run['error']
            continue
        for step, picture in run['pictures'].items() if pictures else ():
            if step == 'still image' and (interlaced or own_pixels and 'MPC VR' in references
                                          and references['MPC VR']['answers'].get(size) != run['answers'].get(size)):
                continue  # only MPC Video Renderer has one, with its own deinterlacing and size
            against = {other: differences(picture, reference['pictures'][step], colours, height)
                       for other, reference in references.items() if step in reference['pictures']}
            if not against or not all(against.values()):
                continue  # it matches one of the references
            text = '; '.join(f'{", ".join(found)} (against {other})' for other, found in against.items())
            if disagree.get(step):
                open_questions.append(f'{name}, {step}: {text}')
            else:
                ours[name, step] = text
        for (when, question), answer in run['answers'].items():
            if question in ignored or (question, when) in ignored or when == 'not connected':
                continue
            others = {other: reference['answers'][when, question] for other, reference in references.items()
                      if reference['answers'].get((when, question), (NOT_IMPLEMENTED,))[0] != NOT_IMPLEMENTED}
            if own_pixels and question in ('GetVideoSize', 'GetSourcePosition', 'GetCurrentImage'):
                continue
            if others and all(shape(answer, question) != shape(o, question) for o in others.values()):
                ours[name, f'{question} ({when})'] = \
                    f'{say(answer)} instead of ' + ', '.join(f'{say(o)} ({other})' for other, o in others.items())
    # The same with both decodings: one line.
    lines = []
    for (name, what), text in ours.items():
        twin = ours.get(('Franky D3D11' if name == 'Franky' else 'Franky', what))
        if twin == text:
            if name == 'Franky':
                lines.append(f'{what}: {text}')
        else:
            lines.append(f'{name}, {what}: {text}')
    for name in ('MPC VR', 'EVR'):
        if runs[name]['error']:
            open_questions.append(f'{name} did not play: {runs[name]["error"]}')
    return lines, open_questions


def main():
    sys.stdout.reconfigure(errors='replace')
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('files', nargs='*')
    parser.add_argument('--dll', metavar='AX', help='this FrankyRenderer.ax instead of build/bin')
    parser.add_argument('--settle', type=int, default=400, help='ms without a change until a picture counts')
    parser.add_argument('--keep', metavar='FOLDER', help='keep the pictures and answers here')
    parser.add_argument('--all', action='store_true', help='also answers known to differ on purpose')
    options = parser.parse_args()
    if not PROGRAM.is_file():
        parser.error('Build test_renderer_comparison.exe first (Tests/build_renderer_comparison_tests.cmd).')
    known = json.loads((ROOT / 'Tests' / 'renderer_differences.json').read_text(encoding='utf-8'))
    ignored = set() if options.all else {
        (entry['answer'], entry['when']) if 'when' in entry else entry['answer'] for entry in known if 'answer' in entry}
    own_colours = set() if options.all else {entry['file'] for entry in known if 'file' in entry}
    if options.files:
        files = [(Path(name).name, Path(name).resolve()) for name in options.files]
    else:
        listing = json.loads((ROOT / 'Tests' / 'player_matrix.json').read_text(encoding='utf-8'))
        base = (ROOT / 'Tests' / listing['folder']).resolve()
        files = [(entry['kind'], base / entry['file']) for entry in listing['files']]
    ctypes.windll.kernel32.SetErrorMode(0x8003)
    folder = Path(options.keep).resolve() if options.keep else Path(tempfile.mkdtemp(prefix='franky-compare-'))
    failed = missing = 0
    for number, (kind, path) in enumerate(files):
        if not path.is_file():
            print(f'MISSING {kind}: {path}', flush=True)
            missing += 1
            continue
        place = folder / f'{number:02}'
        for settle in (options.settle, max(1500, options.settle)):
            shutil.rmtree(place, ignore_errors=True)
            with concurrent.futures.ThreadPoolExecutor(len(RUNS)) as pool:
                started = {name: pool.submit(play, path, renderer, decoding, place / name.replace(' ', '-'), slot,
                                             settle, options.dll)
                           for slot, (name, renderer, decoding) in enumerate(RUNS)}
                runs = {name: run.result() for name, run in started.items()}
            ours, questions = compare(runs, ignored, path.name not in own_colours)
            if not ours:
                break  # a difference counts when it also shows with more time
        video = next((run['format'] for run in runs.values() if run['format']), ['?', '?'])
        print(f'{"DIFFERENT" if ours else "SAME"} {kind} ({video[1]} {video[0]})', flush=True)
        for line in ours:
            print('    ' + line)
        for line in questions:
            print('    references disagree: ' + line)
        sys.stdout.flush()
        failed += bool(ours)
        if not options.keep:
            shutil.rmtree(place, ignore_errors=True)
    print(f'\n{len(files) - failed - missing} of {len(files) - missing} files: no difference of FrankyRenderer alone')
    return 1 if failed or missing == len(files) else 0


if __name__ == '__main__':
    sys.exit(main())
