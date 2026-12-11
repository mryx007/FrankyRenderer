"""Turn a FrankyRenderer diagnostic report into player steps for test_file_playback.

The [Log] section records what the player called on the renderer (Host ...,
Renderer pause/run/stop, NewSegment). The steps replay those calls in order,
with the same gaps, so a reporter's problem can be seen on any PC before a
cause is named. The [Settings] section becomes the test's Settings.ini.
"""

import re

LINE = re.compile(r'^\d{4}-\d\d-\d\d (\d\d):(\d\d):(\d\d)(?:\.(\d{3}))? PID=(\d+) (.*)$')
# Settings that would change this PC's display: never replayed.
SYSTEM_SWITCHES = ('displayModeSwitch', 'windowsHdrToggle', 'autoHdr')
LONGEST_WAIT_MS = 3000


def split_report(text):
    """The [Log] and [Settings] text of a report (empty when missing)."""
    text = text.replace('\r\n', '\n').lstrip('﻿')
    log_at, settings_at = text.find('\n[Log]\n'), text.find('\n[Settings]\n')
    log = text[log_at + 7:settings_at if settings_at > log_at else len(text)] if log_at >= 0 else ''
    settings = text[settings_at + 12:] if settings_at >= 0 else ''
    return log, settings


def sessions(log):
    """Each renderer's log lines, oldest first: (pid, [(milliseconds, message)])."""
    found, current = [], {}
    for line in log.split('\n'):
        match = LINE.match(line)
        if not match:
            continue
        hours, minutes, seconds, millis, pid, message = match.groups()
        when = ((int(hours) * 60 + int(minutes)) * 60 + int(seconds)) * 1000 + int(millis or 0)
        if message.startswith('Renderer created'):
            current[pid] = (pid, [])
            found.append(current[pid])
        if pid in current:
            current[pid][1].append((when, message))
    return found


def step_for(message):
    """The step for one log message, or None when the player did not call anything."""
    if message.startswith('Host SetWindowPosition'):
        match = re.search(r'(-?\d+),(-?\d+) (-?\d+)x(-?\d+)', message)
        return 'window ' + ' '.join(match.groups()) if match else None
    for kind, step in (('Host destination', 'dest'), ('Host source', 'source')):
        if message.startswith(kind + ' '):
            rest = message[len(kind) + 1:]
            if rest == 'default':
                return step + ' default'
            match = re.fullmatch(r'(-?\d+),(-?\d+),(-?\d+),(-?\d+)', rest)
            return step + ' ' + ' '.join(match.groups()) if match else None
    match = re.fullmatch(r'Host (Visible|WindowState) (-?\d+)', message)
    if match:
        return f'{match.group(1).lower()} {match.group(2)}'
    match = re.fullmatch(r'Host ProcAmp flags=(\d+) brightness=(\S+) contrast=(\S+) hue=(\S+) saturation=(\S+)', message)
    if match:
        return 'procamp ' + ' '.join(match.groups())
    if message == 'Host GetCurrentImage':
        return 'screenshot'
    match = re.fullmatch(r'Host Flt_Set(Bool|Int) (\w+)=(-?\d+)', message)
    if match:
        return f'{match.group(1).lower()} {match.group(2)} {match.group(3)}'
    for state in ('pause', 'run', 'stop'):
        if message.startswith(f'Renderer {state} begin'):
            return state
    match = re.match(r'Frame step requested: (\d+)', message)
    if match:
        return '\n'.join(['step'] * max(1, int(match.group(1))))
    match = re.match(r'NewSegment start=(-?\d+)', message)
    if match:
        return f'seek {int(match.group(1)) / 1e7:.3f}'
    return None


def steps_from_log(log, session=1):
    """Steps for the session'th renderer from the end, and notes for the output."""
    found = sessions(log)
    if not found:
        return [], ['No "Renderer created" line in the log: was Diagnostic Log on?']
    session = max(1, min(session, len(found)))
    pid, lines = found[-session]
    notes = [f'{len(found)} renderer session(s) in the log; replaying number {len(found) - session + 1} (PID {pid}, '
             f'{len(lines)} lines).']
    steps, last, start, skipped = [], None, None, {}
    for when, message in lines:
        step = step_for(message)
        if not step:
            # Player calls the replay cannot repeat (the window it owns, a
            # host shader whose text the log does not hold, questions).
            if message.startswith('Host ') and not message.startswith(('Host Flt_Get', 'Host SetWindowPosition')):
                kind = ' '.join(message.split(' ')[:2])
                skipped[kind] = skipped.get(kind, 0) + 1
            continue
        if step.startswith('seek') and start is None:
            # Where the player started: before everything else.
            start = step
            continue
        if last is not None and when - last >= 50:
            steps.append(f'wait {min(when - last, LONGEST_WAIT_MS)}')
        last = when
        steps.append(f'{step}  # {message[:60]}' if not step.startswith('step') else step)
    if start:
        steps.insert(0, start)
    if skipped:
        notes.append('Not replayed: ' + ', '.join(f'{kind} ({count}x)' for kind, count in sorted(skipped.items())))
    if not any(step.startswith(('run', 'pause')) for step in steps):
        notes.append('The log shows no pause or run: the replay only plays.')
    for message in ('Input type', 'Transfer:', 'Render GPU'):
        line = next((m for _, m in lines if m.startswith(message)), None)
        if line:
            notes.append(line[:160])
    return steps, notes


def test_settings(settings):
    """The report's settings as a Settings.ini, with display switches off."""
    lines = []
    for line in settings.split('\n'):
        key = line.split('=', 1)[0].strip()
        lines.append(f'{key}=0' if key in SYSTEM_SWITCHES else line)
    return '\n'.join(lines)


def decoding(report):
    """LAV hardware decoding as in the report's Ctrl+J Transfer row."""
    match = re.search(r'^Transfer: (.*)$', report, re.MULTILINE)
    if not match:
        return None
    transfer = match.group(1)
    return 'd3d11' if 'D3D11' in transfer else 'dxva2' if 'DXVA2' in transfer else 'none'
