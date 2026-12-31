"""Dolby Vision Profile 7 in differently cut files (issue 118): plays short clips
with other containers (also a UHD Blu-ray folder), tracks and offsets, cut from
two-layer films without encoding. The enhancement layer must stay on and nothing may be dropped.
Transport streams name their layers only with a disc's PIDs; others must just play.

  test_layer_times.py [--folder TESTFILES] [--dll FrankyRenderer.ax] [--only TEXT]
Needs ffmpeg and the films below; a missing film is skipped.
"""
import argparse
import concurrent.futures
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

import bluray_folder

TESTS = pathlib.Path(__file__).resolve().parent
FOLDER = TESTS.parents[2] / 'Testdateien für Renderer'
FILMS = {
    'FEL 1 track': ('Nuremberg-FEL-AC3-Test-05m.mkv', 1, 'FEL'),
    'FEL 2 tracks': ('FEL-Frau-Zusatzfilter-Test.mkv', 2, 'FEL'),
    'MEL 1 track': ('Nuremberg-MEL-AC3-Test (aus FEL).mkv', 1, 'MEL'),
}
SOUND = 'Nuremberg-FEL-AC3-Test-05m.mkv'
SECONDS = 14
# Name: seconds the picture starts after the sound (None: no sound), start of the file.
TIMES = {
    'together': (0, 0),
    'sound 4.8 ms early': (0.0048, 0),
    'sound 30 ms early': (0.030, 0),
    'sound 1 picture early': (1001 / 24000, 0),
    'sound 250 ms early': (0.250, 0),
    'sound 100 ms late': (-0.100, 0),
    'no sound': (None, 0),
    'starts at 5 s': (0.020, 5),
}
# Seconds by which the picture and the second layer of two tracks start late.
APART = {'picture 5 ms after layer': (0.005, 0), 'layer 5 ms after picture': (0, 0.005)}
CONTAINERS = {
    'mkv': [],
    'mp4': ['-strict', 'unofficial', '-tag:v', 'hvc1'],
    'ts': ['-f', 'mpegts'],
    'm2ts': ['-f', 'mpegts', '-mpegts_m2ts_mode', '1'],
    # A title of one clip and one of two.
    'disc': ['-f', 'mpegts', '-mpegts_m2ts_mode', '1'],
    'disc 2': ['-f', 'mpegts', '-mpegts_m2ts_mode', '1'],
}


def cut(folder, target, film, tracks, container, delay, start, apart=(0, 0)):
    """One clip; the packets are copied, only their times and the container change."""
    video, sound = max(delay or 0, 0), max(-(delay or 0), 0)
    command = ['ffmpeg', '-v', 'error', '-y', '-nostdin',
               '-itsoffset', f'{video:.6f}', '-t', str(SECONDS), '-i', str(folder / film)]
    if delay is not None:
        command += ['-itsoffset', f'{sound:.6f}', '-t', str(SECONDS), '-i', str(folder / SOUND)]
    if any(apart):
        # Both tracks from inputs of their own, each with its offset.
        command = ['ffmpeg', '-v', 'error', '-y', '-nostdin']
        for late in apart:
            command += ['-itsoffset', str(late), '-t', str(SECONDS), '-i', str(folder / film)]
        command += ['-t', str(SECONDS), '-i', str(folder / SOUND), '-map', '0:v:0', '-map', '1:v:1', '-map', '2:a:0']
    else:
        for track in range(tracks):
            command += ['-map', f'0:v:{track}']
        command += ['-map', '1:a:0'] if delay is not None else []
    command += ['-c', 'copy', '-output_ts_offset', str(start)] + CONTAINERS[container]
    if CONTAINERS[container][-2:] == ['-mpegts_m2ts_mode', '1']:
        # The PIDs of a disc: base layer, enhancement layer, sound.
        for index, pid in enumerate([0x1011, 0x1015][:tracks] + [0x1100]):
            command += ['-streamid', f'{index}:{pid}'] if index < tracks + (delay is not None) else []
    done = subprocess.run(command + [str(target)], capture_output=True, text=True, errors='replace')
    return done.stderr.strip().splitlines()[-1] if done.returncode else ''


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--folder', type=pathlib.Path, default=FOLDER)
    parser.add_argument('--dll')
    parser.add_argument('--only', default='', help='only cases whose name contains this')
    parser.add_argument('--jobs', type=int, default=4)
    options = parser.parse_args()
    cases = []
    for name, (film, tracks, layer) in FILMS.items():
        for container in CONTAINERS:
            for times, (delay, start) in TIMES.items():
                case = f'{name}, {container}, {times}'
                # libbluray needs the two tracks a disc has.
                if (options.only in case and (options.folder / film).is_file() and
                        (tracks == 2 or not container.startswith('disc'))):
                    cases.append((case, film, tracks, layer, container, delay, start, (0, 0)))
            # On a disc both layers have the same times.
            for times, apart in APART.items() if tracks == 2 and not container.startswith('disc') else ():
                case = f'{name}, {container}, {times}'
                if options.only in case and (options.folder / film).is_file():
                    cases.append((case, film, tracks, layer, container, 0, 0, apart))
    if not cases:
        print('No test film found: skipped')
        return 0
    slots = list(range(max(1, min(options.jobs, 4))))

    def play(case):
        name, film, tracks, layer, container, delay, start, apart = case
        slot = slots.pop()
        try:
            disc = container.startswith('disc')
            clip = pathlib.Path(work) / f'clip{slot}.{"m2ts" if disc else container}'
            problem = cut(options.folder, clip, film, tracks, container, delay, start, apart)
            if problem:
                return name, 'SKIP', 'cannot be written: ' + problem
            if disc:
                clips = [clip]
                if container == 'disc 2':
                    clips.append(shutil.copy(clip, clip.with_name(f'second{slot}.m2ts')))
                clip = bluray_folder.write(pathlib.Path(work) / f'disc{slot}', clips)
            command = [sys.executable, str(TESTS / 'run_tests.py'), '--play', str(clip), '--at', '0,50',
                       '--seconds', '1.2', '--slot', str(slot)] + (['--dll', options.dll] if options.dll else [])
            log = clip.with_suffix('.log')
            log.unlink(missing_ok=True)
            done = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                  env=dict(os.environ, FEL_SUPPLEMENT_LOG=str(log)))
            faults = [line.split(' ', 1)[1] for line in log.read_text(errors='replace').splitlines()
                      if '80004005' in line and 'cancelled' not in line] if log.is_file() else []
        finally:
            slots.append(slot)
        lines = done.stdout.decode(errors='replace').splitlines()
        signalled = container in ('mkv', 'mp4') or (container != 'ts' and tracks == 2)
        state = [line for line in lines if line.startswith('Dolby Vision:')]
        drops = [line for line in lines if line.startswith('Drops:')]
        failed = [line for line in lines if line.startswith(('FAIL', 'TIMEOUT'))]
        layered = len(state) == 2 and all(f'{layer} processing active' in line for line in state)
        good = (not failed and (layered or not signalled) and len(drops) == 2 and
                all(line.startswith('Drops: 0 dropped') for line in drops))
        return name, 'PASS' if good else 'FAIL', '' if good else ' | '.join(failed + faults + state + drops)[:300]

    counts = {'PASS': 0, 'FAIL': 0, 'SKIP': 0}
    with tempfile.TemporaryDirectory(prefix='franky-layers-') as work, \
            concurrent.futures.ThreadPoolExecutor(len(slots)) as pool:
        for name, verdict, detail in pool.map(play, cases):
            counts[verdict] += 1
            print(f'  {verdict:5}{name:50}{detail}', flush=True)
    print(f'{counts["PASS"]} passed, {counts["FAIL"]} failed, {counts["SKIP"]} skipped')
    return 1 if counts['FAIL'] else 0


if __name__ == '__main__':
    sys.exit(main())
