"""Run current native checks with disposable renderer settings."""

import argparse
import ctypes
import os
import pathlib
import struct
import subprocess
import sys
import uuid
import winreg

ROOT = pathlib.Path(__file__).resolve().parents[1]
TESTS = {
    'sdr-present': 'test_sdr_present', 'gamma-present': 'test_gamma_present', 'media-format': 'test_media_format', 'shortcuts': 'test_shortcuts', 'sdr-target': 'test_sdr_target',
    'tonal': 'test_tonal', 'color-mapping': 'test_color_mapping', 'track-restart': 'test_track_restart',
    'motion-timing': 'test_motion_timing', 'monitor-change': 'test_monitor_change',
    'statistics': 'test_statistics_bitmap', 'native-hdr': 'test_native_hdr', 'custom-shaders': 'test_custom_shaders', 'diagnostic-report': 'test_diagnostic_report', 'dither-options': 'test_dither_options', 'windows-hdr': 'test_windows_hdr',
    'display-profiles': 'test_display_profiles', 'direct2d-model': 'test_direct2d_model',
    'direct2d-page': 'test_direct2d_page', 'choice-popup': 'test_choice_popup',
    'settings-ini': 'test_settings_ini', 'content-profiles': 'test_content_profiles','rtx-scaling': 'test_rtx_scaling',
    'registration': 'test_registration', 'display-modes': 'test_display_modes', 'fp16-present': 'test_fp16_present', 'output-consistency': 'test_output_consistency', 'input-consistency': 'test_input_consistency', 'hdr-rolloff': 'test_hdr_rolloff', 'hdr-display-peak': 'test_hdr_display_peak', 'translation': 'test_translation', 'quality-presets': 'test_quality_presets', 'user-shaders': 'test_user_shaders', 'quality-benchmark': 'test_quality_benchmark', 'rtx-motion': 'test_rtx_motion', 'resize-shaders': 'test_resize_shaders', 'topdown-request': 'test_topdown_request',
}
# These tests exercise the live-preview session (Cancel restores the opening
# state), which PLACEBO_RENDERER_TEST_DEFER_APPLY deliberately switches off.
LIVE_APPLY = {'test_display_profiles', 'test_direct2d_page'}
FILTER_FLAGS = (
    'flush-race', 'gpu', 'nv12', 'p016', 'srv', 'interlaced', 'bff', 'weave',
    'eos', 'yadif', 'force-bff', 'motion', 'sharpen', 'measure', 'startup',
    'mpcbe-owner', 'rtx', 'rtx-hdr', 'focus', 'mixed-weave', 'mixed-order', 'field-duration', 'frame-step', 'sparse',
    'hiccup', 'small-queues', 'queue-change',
)


def remove_test_settings(path):
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, path, 0, winreg.KEY_ALL_ACCESS) as key:
            while winreg.QueryInfoKey(key)[0]:
                remove_test_settings(path + '\\' + winreg.EnumKey(key, 0))
        winreg.DeleteKey(winreg.HKEY_CURRENT_USER, path)
    except FileNotFoundError:
        pass


def main():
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
    parser.add_argument('--crop', action='store_true',
                        help='with --play: black bars on and cropped (in the disposable test settings only)')
    parser.add_argument('--sanitize', action='store_true',
                        help='use the AddressSanitizer builds in build/asan (Tools/run_sanitized_checks.py)')
    for flag in FILTER_FLAGS:
        parser.add_argument('--' + flag, action='store_true')
    options = parser.parse_args()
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
    elif options.crop:
        parser.error('--crop goes with --play.')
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
    if options.test in LIVE_APPLY:
        env.pop('PLACEBO_RENDERER_TEST_DEFER_APPLY', None)
    else:
        env['PLACEBO_RENDERER_TEST_DEFER_APPLY'] = '1'
    try:
        with winreg.CreateKey(winreg.HKEY_CURRENT_USER, key) as settings:
            winreg.SetValueEx(settings, 'AutoHDR', 0, winreg.REG_DWORD, 0)
            if options.crop:
                # BlackBarSettings: enabled, crop, keepSubtitles, zoom, threshold, delay, stableZoom.
                winreg.SetValueEx(settings, 'BlackBarsV1', 0, winreg.REG_BINARY,
                                  struct.pack('<iiiiffi', 1, 1, 1, 0, 2.0, 2.0, 0))
        process = subprocess.Popen(
            [str(executable)] + forwarded, env=env,
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
        )
        print('Native test PID', process.pid, flush=True)
        timed_out = False
        try:
            timeout = 6 if options.flush_race else 90 if options.test == 'test_quality_benchmark' else 60 if options.hiccup else 35
            if playing:
                timeout = 60 + options.seconds * (len(options.at.split(',')) if options.at else 3)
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


if __name__ == '__main__':
    sys.exit(main())
