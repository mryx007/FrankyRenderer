"""Run current native checks with disposable renderer settings."""

import argparse
import concurrent.futures
import ctypes
import json
import os
import pathlib
import shutil
import struct
import subprocess
import sys
import tempfile
import uuid
import winreg

import report_replay

ROOT = pathlib.Path(__file__).resolve().parents[1]
TESTS = {
    'image-analysis': 'test_image_analysis',
    'sdr-present': 'test_sdr_present', 'gamma-present': 'test_gamma_present', 'media-format': 'test_media_format', 'shortcuts': 'test_shortcuts', 'sdr-target': 'test_sdr_target', 'light-levels': 'test_light_levels',
    'tonal': 'test_tonal', 'color-mapping': 'test_color_mapping', 'track-restart': 'test_track_restart',
    'motion-timing': 'test_motion_timing', 'monitor-change': 'test_monitor_change',
    'statistics': 'test_statistics_bitmap', 'native-hdr': 'test_native_hdr', 'custom-shaders': 'test_custom_shaders', 'diagnostic-report': 'test_diagnostic_report', 'dither-options': 'test_dither_options', 'windows-hdr': 'test_windows_hdr',
    'display-profiles': 'test_display_profiles', 'direct2d-model': 'test_direct2d_model',
    'direct2d-page': 'test_direct2d_page', 'choice-popup': 'test_choice_popup', 'menu-keys': 'test_menu_keys',
    'settings-ini': 'test_settings_ini', 'content-profiles': 'test_content_profiles','rtx-scaling': 'test_rtx_scaling',
    'registration': 'test_registration', 'display-modes': 'test_display_modes', 'fp16-present': 'test_fp16_present', 'output-consistency': 'test_output_consistency', 'input-consistency': 'test_input_consistency', 'hdr-rolloff': 'test_hdr_rolloff', 'hdr-display-peak': 'test_hdr_display_peak', 'translation': 'test_translation', 'quality-presets': 'test_quality_presets', 'user-shaders': 'test_user_shaders', 'quality-benchmark': 'test_quality_benchmark', 'rtx-motion': 'test_rtx_motion', 'resize-shaders': 'test_resize_shaders', 'topdown-request': 'test_topdown_request',
}
# These tests exercise the live-preview session (Cancel restores the opening
# state), which PLACEBO_RENDERER_TEST_DEFER_APPLY deliberately switches off.
LIVE_APPLY = {'test_display_profiles', 'test_direct2d_page'}
# These tests need Windows HDR on, or in both states. The runner switches it
# and puts it back; --keep-switches leaves the computer alone.
HDR_STATES = {
    'test_light_levels': ('off', 'on'), 'test_output_consistency': ('off', 'on'),
    'test_input_consistency': ('off', 'on'), 'test_fp16_present': ('off', 'on'),
    'test_hdr_display_peak': ('on',),
}
# The same for RTX Super Resolution in the NVIDIA app; test_filter with --rtx.
RTX_TESTS = {'test_input_consistency', 'test_rtx_scaling', 'test_rtx_motion'}
FILTER_FLAGS = (
    'flush-race', 'gpu', 'nv12', 'p016', 'srv', 'interlaced', 'bff', 'weave',
    'eos', 'yadif', 'force-bff', 'motion', 'sharpen', 'measure', 'startup',
    'mpcbe-owner', 'rtx', 'rtx-hdr', 'focus', 'mixed-weave', 'mixed-order', 'field-duration', 'frame-step', 'sparse',
    'hiccup', 'small-queues', 'queue-change', 'profile-key', 'control', 'hdr-source', 'still', 'dvd',
)


def remove_test_settings(path):
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, path, 0, winreg.KEY_ALL_ACCESS) as key:
            while winreg.QueryInfoKey(key)[0]:
                remove_test_settings(path + '\\' + winreg.EnumKey(key, 0))
        winreg.DeleteKey(winreg.HKEY_CURRENT_USER, path)
    except FileNotFoundError:
        pass


class Switches:
    """Tests/switch_helper.cpp: it puts everything back even if this process is killed."""

    def __init__(self):
        program = ROOT / 'build' / 'bin' / 'switch_helper.exe'
        sources = [ROOT / 'Tests' / 'switch_helper.cpp', ROOT / 'Renderer' / 'WindowsHdrSwitch.h']
        if not program.is_file() or program.stat().st_mtime < max(s.stat().st_mtime for s in sources):
            subprocess.run(['cmd', '/c', str(ROOT / 'Tests' / 'build_switch_helper.cmd')], check=True,
                           stdout=subprocess.DEVNULL)
        # Its own group: Ctrl+C here must not stop it before it has restored.
        self.process = subprocess.Popen([str(program)], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True,
                                        creationflags=subprocess.CREATE_NEW_PROCESS_GROUP)
        self.hdr = self.process.stdout.readline().strip()
        self.restored = []

    def ask(self, wish):
        self.process.stdin.write(wish + '\n')
        self.process.stdin.flush()
        return self.process.stdout.readline().strip()

    def rtx_on(self):
        answer = self.ask('rtx on')
        if answer == 'ok':
            self.restored.append('RTX Super Resolution is off again.')
        elif answer == 'failed':
            print('FAIL RTX Super Resolution could not be switched on.', flush=True)
        elif answer != 'already on':
            print('RTX Super Resolution cannot be switched here (NVIDIA app); its cases may be skipped.', flush=True)
        return answer != 'failed'

    def restore(self):
        self.process.stdin.close()
        code = self.process.wait(timeout=30)
        for name, bit in (('RTX Super Resolution', 1), ('Windows HDR', 2)):
            if code & bit:
                print(f'FAIL {name} could not be put back.', flush=True)
        if not code:
            print(*self.restored, sep='\n', flush=True)
        return code == 0


def with_switches(hdr_states, rtx):
    """Runs this command with what the test needs, once per Windows HDR state, the current one first."""
    command = [sys.executable, *sys.argv, '--keep-switches']
    switches = Switches()
    failed = 0
    try:
        if rtx:
            failed |= not switches.rtx_on()
        if hdr_states and switches.hdr not in ('on', 'off'):
            print('This display has no Windows HDR; its cases are skipped.', flush=True)
            hdr_states = ()
        elif hdr_states:
            switches.restored.append(f'Windows HDR is {switches.hdr} again.')
        for state in sorted(hdr_states, key=lambda s: s != switches.hdr) or (None,):
            if state and switches.ask('hdr ' + state) != 'ok':
                print(f'FAIL Windows HDR could not be switched {state}.', flush=True)
                failed = 1
                continue
            if state:
                print(f'=== Windows HDR {state} ===', flush=True)
            failed |= subprocess.call(command)
    finally:
        failed |= not switches.restore()
    return int(failed)


def main():
    # Statistics text has arrows and dots a legacy console code page lacks.
    sys.stdout.reconfigure(errors='replace')
    parser = argparse.ArgumentParser(description=__doc__)
    selected = parser.add_mutually_exclusive_group()
    for flag, name in TESTS.items():
        selected.add_argument('--' + flag, dest='test', action='store_const', const=name)
    parser.set_defaults(test='test_filter')
    parser.add_argument('--package', action='store_true')
    parser.add_argument('--play', metavar='FILE',
                        help='play a real video file (test_file_playback with the pinned LAV Filters)')
    parser.add_argument('--at', help='with --play: places in percent, e.g. 10,50,90')
    parser.add_argument('--seconds', type=float, default=3, help='with --play: seconds at each place')
    parser.add_argument('--hw', choices=('d3d11', 'dxva2', 'none'), help='with --play: LAV hardware decoding')
    parser.add_argument('--pause-redraw', action='store_true',
                        help='with --play: pause and redraw like a player showing its controls (issue 76)')
    parser.add_argument('--frame-modes', action='store_true',
                        help="with --play: MPC-HC's Video Frame settings at every rotation (issue 113)")
    parser.add_argument('--crop', action='store_true',
                        help='with --play: black bars on and cropped (in the disposable test settings only)')
    parser.add_argument('--follow-bars', action='store_true',
                        help='with --play: Follow Changing Black Bars on; plays --seconds and prints every crop change')
    parser.add_argument('--scenarios', action='store_true',
                        help='with --play: player sequences (controls, window, zoom, step, seek, stop), picture checked '
                             'after every step')
    parser.add_argument('--replay', metavar='REPORT',
                        help="with --play: replay the player calls of a diagnostic report's log, with its settings")
    parser.add_argument('--script', metavar='STEPS',
                        help='with --play: player steps from this file (run, pause, seek S, rate R, window X Y W H, wait MS)')
    parser.add_argument('--set', action='append', default=[], metavar='NAME=NUMBER',
                        help='with --play: a number setting in the disposable test settings, e.g. '
                             'StatisticsOverTopBar=1')
    parser.add_argument('--settings', metavar='INI',
                        help="with --play: a copy of this Settings.ini (e.g. the user's own) instead of test settings")
    parser.add_argument('--session', type=int, default=1,
                        help='with --replay: which renderer session of the log, counted from the end')
    parser.add_argument('--dll', metavar='AX',
                        help='with --play: this FrankyRenderer.ax instead of build/bin (an older build, a release)')
    parser.add_argument('--between', metavar='DLL',
                        help='with --play: a subtitle filter DLL (DirectVobSub, VSFilterMod, XySubFilter) as in the '
                             "report's graph, unregistered; also checks the picture is not upside down")
    parser.add_argument('--soak', type=int, metavar='ROUNDS',
                        help='with --play: open, play and close ROUNDS times in one process (as PotPlayer does) and '
                             'check memory, handles, threads and render time do not grow')
    parser.add_argument('--also', action='append', default=[], metavar='FILE',
                        help='with --soak: more files, opened in turn')
    parser.add_argument('--warp', action='store_true',
                        help='with --play: render on the Windows software adapter (WARP), a second driver')
    parser.add_argument('--player-matrix', action='store_true',
                        help='--scenarios over every file in Tests/player_matrix.json, side by side')
    parser.add_argument('--jobs', type=int, default=4, help='with --player-matrix: runs at the same time')
    parser.add_argument('--slot', type=int, help=argparse.SUPPRESS)
    parser.add_argument('--sanitize', action='store_true',
                        help='use the AddressSanitizer builds in build/asan (Tools/run_sanitized_checks.py)')
    parser.add_argument('--keep-switches', action='store_true',
                        help='never switch Windows HDR or RTX Super Resolution for a test')
    for flag in FILTER_FLAGS:
        parser.add_argument('--' + flag, action='store_true')
    options = parser.parse_args()
    if options.player_matrix:
        return player_matrix(options)
    if not options.keep_switches and not options.play and not options.sanitize:
        hdr_states = ('on',) if options.rtx_hdr else HDR_STATES.get(options.test, ())
        rtx = options.rtx or options.test in RTX_TESTS
        if hdr_states or rtx:
            return with_switches(hdr_states, rtx)
    forwarded = ['--' + flag for flag in FILTER_FLAGS if getattr(options, flag.replace('-', '_'))]
    playing = []
    if options.play:
        if options.test != 'test_filter' or forwarded or options.package:
            parser.error('--play is a test of its own.')
        options.test = 'test_file_playback'
        playing = [options.play, '--seconds', str(options.seconds)]
        playing += ['--at', options.at] if options.at else []
        playing += ['--hw', options.hw] if options.hw else []
        playing += ['--pause-redraw'] if options.pause_redraw else []
        playing += ['--frame-modes'] if options.frame_modes else []
        playing += ['--scenarios'] if options.scenarios else []
        playing += ['--follow-bars'] if options.follow_bars else []
        playing += ['--script', str(pathlib.Path(options.script).resolve())] if options.script else []
        playing += ['--slot', str(options.slot)] if options.slot is not None else []
        playing += ['--soak', str(options.soak)] if options.soak else []
        for extra in options.also:
            playing += ['--also', str(pathlib.Path(extra).resolve())]
        playing += ['--between', str(pathlib.Path(options.between).resolve())] if options.between else []
        playing += ['--dll', str(pathlib.Path(options.dll).resolve())] if options.dll else []
        if options.warp and not options.hw:
            # LAV's D3D11 textures belong to the GPU, not to WARP.
            playing += ['--hw', 'none']
    elif options.crop or options.scenarios or options.replay or options.warp or options.dll or options.between:
        parser.error('--crop, --scenarios, --replay, --dll, --between and --warp go with --play.')
    replay_settings = None
    report_settings = None
    if options.replay:
        report = pathlib.Path(options.replay).read_text(encoding='utf-8-sig', errors='replace')
        log, settings = report_replay.split_report(report)
        steps, notes = report_replay.steps_from_log(log, options.session)
        print('Replay of', options.replay)
        for note in notes:
            print('  ' + note)
        if not steps:
            return 1
        decoding = report_replay.decoding(report)
        if decoding and not options.hw and not options.warp:
            print('  LAV decoding as in the report:', decoding)
            playing += ['--hw', decoding]
        folder = pathlib.Path(tempfile.mkdtemp(prefix='franky-replay-'))
        (folder / 'steps.txt').write_text('\n'.join(steps) + '\n', encoding='utf-8')
        playing += ['--script', str(folder / 'steps.txt')]
        if settings.strip():
            # The report holds the settings backup format; report_settings.exe
            # turns it into the renderer's Settings.ini once the test root exists.
            report_settings = folder / 'Report settings.ini'
            report_settings.write_text(report_replay.test_settings(settings), encoding='utf-8')
            replay_settings = folder / 'Settings.ini'
            print('  Settings from the report (display switches off):', replay_settings)
        print('  Steps:', folder / 'steps.txt', flush=True)
    if options.settings:
        given = pathlib.Path(options.settings).read_text(encoding='utf-8-sig')
        if 'DisplayProfilesVersion=' in given and '[Settings\\Displays\\' not in given:
            # A display without its own section starts with the defaults.
            parser.error('--settings: the [Settings\\Displays\\...] sections are missing; use the complete file.')
        folder = pathlib.Path(tempfile.mkdtemp(prefix='franky-settings-'))
        replay_settings = folder / 'Settings.ini'
        shutil.copyfile(options.settings, replay_settings)
        report_settings = None
        print('  Settings copied from', options.settings, flush=True)
    reference = None
    if options.between:
        # The same first picture without the filter: which way up it belongs.
        folder = pathlib.Path(tempfile.mkdtemp(prefix='franky-between-'))
        if not options.scenarios and not options.replay:
            (folder / 'steps.txt').write_text('pause\nwait 500\nrun\nwait 2500\n', encoding='utf-8')
            playing += ['--script', str(folder / 'steps.txt')]
        at = playing.index('--between')
        reference = playing[:at] + playing[at + 2:] + ['--still-out', str(folder / 'plain.bin'), '--still-only']
        playing += ['--still-in', str(folder / 'plain.bin')]
    if options.test != 'test_filter' and (forwarded or options.package):
        parser.error('Playback and --package options require the default test_filter target.')
    executable = ROOT / 'build' / 'bin' / (options.test + '.exe')
    if options.test == 'test_track_restart':
        executable = ROOT / 'build' / 'track-restart' / 'test_track_restart.exe'
    if options.sanitize and options.test not in ('test_filter', 'test_file_playback'):
        executable = ROOT / 'build' / 'asan' / 'bin' / (options.test + '.exe')
    if not executable.is_file():
        parser.error(f'Build {options.test}.exe before running it.')
    if options.package:
        forwarded += ['--dll', str(ROOT.parent / 'dist' / 'FrankyRenderer.ax')]
    if options.sanitize and options.test in ('test_filter', 'test_file_playback'):
        forwarded += ['--dll', str(ROOT / 'build' / 'asan' / 'bin' / 'FrankyRenderer.ax')]
    forwarded += playing
    if options.sanitize and not (ROOT / 'build' / 'asan' / 'bin' / 'FrankyRenderer.ax').is_file():
        parser.error('Build the AddressSanitizer files first (Tools/run_sanitized_checks.py).')
    ctypes.windll.kernel32.SetErrorMode(0x8003)
    key = r'Software\PlaceboRendererTest_' + uuid.uuid4().hex
    env = os.environ.copy()
    env['PLACEBO_RENDERER_TEST_ROOT'] = key
    if replay_settings:
        env['PLACEBO_RENDERER_TEST_INI'] = str(replay_settings)
    if options.warp:
        env['PLACEBO_RENDERER_TEST_ADAPTER'] = 'warp'
    if options.test in LIVE_APPLY:
        env.pop('PLACEBO_RENDERER_TEST_DEFER_APPLY', None)
    else:
        env['PLACEBO_RENDERER_TEST_DEFER_APPLY'] = '1'
    try:
        with winreg.CreateKey(winreg.HKEY_CURRENT_USER, key) as settings:
            winreg.SetValueEx(settings, 'AutoHDR', 0, winreg.REG_DWORD, 0)
            if options.crop or options.follow_bars:
                # BlackBarSettings: enabled, crop, keepSubtitles, zoom, threshold, delay, stableZoom, dynamic.
                winreg.SetValueEx(settings, 'BlackBarsV1', 0, winreg.REG_BINARY,
                                  struct.pack('<iiiiffii', 1, 1, 1, 0, 2.0, 2.0, 0, options.follow_bars))
            for name, _, number in (item.partition('=') for item in options.set):
                winreg.SetValueEx(settings, name, 0, winreg.REG_DWORD, int(number))
        if replay_settings and report_settings is not None:
            converter = ROOT / 'build' / 'bin' / 'report_settings.exe'
            if not converter.is_file():
                parser.error('Build report_settings.exe first (Tests/build_file_playback_tests.cmd).')
            converted = subprocess.run([str(converter), str(report_settings)], env=env,
                                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=60)
            if converted.returncode or not replay_settings.is_file():
                print(converted.stdout.decode(errors='replace').strip() or 'The report settings were not written.')
                return 1
        if reference is not None:
            plain = subprocess.run([str(executable)] + [a for a in forwarded if a not in playing] + reference,
                                   env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120)
            print('Without the filter:', ' | '.join(line for line in plain.stdout.decode(errors='replace').splitlines()
                                                     if line.startswith(('Still', 'FAIL'))), flush=True)
        process = subprocess.Popen(
            [str(executable)] + forwarded, env=env,
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
        )
        print('Native test PID', process.pid, flush=True)
        timed_out = False
        try:
            timeout = 6 if options.flush_race else 90 if options.test == 'test_quality_benchmark' else 60 if options.hiccup or options.test == 'test_output_consistency' else 35
            if options.test == 'test_resize_shaders':
                # Cold shader compiles (ArtCNN) on the worker, twice.
                timeout = 240
            if playing:
                timeout = 60 + options.seconds * (len(options.at.split(',')) if options.at else 3)
                if options.scenarios:
                    timeout = 120
                if options.replay:
                    timeout = 90 + sum(int(step.split()[1]) / 1000 + .5 if step.startswith('wait') else 1.5
                                       for step in steps)
                if options.soak:
                    timeout = 60 + options.soak * (options.seconds + 3)
                if options.warp:
                    timeout *= 4
            # AddressSanitizer is up to six times slower in pixel loops.
            output = process.communicate(timeout=timeout * 6 if options.sanitize else timeout)[0]
        except subprocess.TimeoutExpired:
            timed_out = True
            process.kill()
            output = process.communicate()[0] + b'\nTIMEOUT: own test child terminated\n'
        text = output.decode(errors='replace') + f'\nEXIT {process.returncode & 0xffffffff:#x}\n'
        print(text, flush=True)
        log = ROOT / 'build/logs' / ('last-' + options.test + '.log')
        log.parent.mkdir(parents=True, exist_ok=True)
        log.write_text(text, encoding='utf-8')
        return 0 if process.returncode == 0 and not timed_out else 1
    finally:
        remove_test_settings(key)


def player_matrix(options):
    """--scenarios for every picture kind in Tests/player_matrix.json, several at a time."""
    listing = json.loads((ROOT / 'Tests' / 'player_matrix.json').read_text(encoding='utf-8'))
    folder = pathlib.Path(os.path.expandvars(listing['folder']))
    if not folder.is_absolute():
        folder = (ROOT / 'Tests' / folder).resolve()
    runs = [(entry, decoding) for entry in listing['files'] for decoding in entry.get('decoding', ['d3d11'])]
    jobs = max(1, min(options.jobs, 4))
    slots = list(range(jobs))

    def play(run):
        entry, decoding = run
        path = folder / entry['file']
        if not path.is_file():
            return entry['kind'], decoding, 'MISSING', str(path), ''
        slot = slots.pop()
        try:
            command = [sys.executable, __file__, '--play', str(path), '--scenarios', '--hw', decoding,
                       '--at', str(entry.get('at', 10)), '--slot', str(slot)]
            command += ['--warp'] if options.warp else []
            command += ['--dll', options.dll] if options.dll else []
            command += ['--crop'] if entry.get('crop') else []
            done = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        finally:
            slots.append(slot)
        text = done.stdout.decode(errors='replace')
        failures = [line for line in text.splitlines() if line.startswith(('FAIL', 'TIMEOUT'))]
        return (entry['kind'], decoding, 'PASS' if done.returncode == 0 else 'FAIL',
                failures[0] if failures else '', text)

    results = []
    with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
        for kind, decoding, verdict, detail, text in pool.map(play, runs):
            if verdict != 'PASS':
                print(f'\n=== {kind}, {decoding} ===\n{text}', flush=True)
            results.append((kind, decoding, verdict, detail))
    print('\nPlayer matrix' + (' (WARP)' if options.warp else ''))
    for kind, decoding, verdict, detail in results:
        print(f'  {verdict:7} {kind:34} {decoding:6} {detail[:110]}')
    failed = [r for r in results if r[2] == 'FAIL']
    print(f'{len(results) - len(failed)} of {len(results)} passed' + ('' if not failed else ', FAIL'))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
