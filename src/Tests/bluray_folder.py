"""Writes the folder of a small UHD Blu-ray (BDMV with playlist, clip information
and index) around .m2ts clips whose PIDs are 0x1011, 0x1015 and 0x1100: enough
for libbluray and so for LAV Splitter, not for a disc player.
"""
import json
import pathlib
import struct
import subprocess


def b16(value):
    return struct.pack('>H', value)


def b32(value):
    return struct.pack('>I', value)


def sized(body):
    return b32(len(body)) + body


def video(pid, dynamic_range):
    # HEVC, 2160p at 23.976 fps, BT.2020; dynamic range 1 = HDR10, 2 = Dolby Vision.
    return b16(pid), bytes([0x24, 0x81, dynamic_range << 4 | 2, 0x40, 0])


BASE, LAYER, SOUND = video(0x1011, 1), video(0x1015, 2), (b16(0x1100), b'\x81\x61eng')


def seek_table(keyframes):
    """EP map: for every keyframe (45 kHz time, source packet) a coarse and a fine entry."""
    coarse, fine, last = b'', b'', None
    for index, (time, packet) in enumerate(keyframes):
        part = (time >> 18 & 0x3FFF, packet >> 17)
        if part != last:
            coarse += b32(index << 14 | part[0]) + b32(packet)
            last = part
        fine += b32(1 << 28 | (time >> 8 & 0x7FF) << 17 | packet & 0x1FFFF)
    counts = 1 << 34 | len(coarse) // 8 << 18 | len(fine) // 4
    return (b16(1) + b'\0\1' + BASE[0] + counts.to_bytes(6, 'big') + b32(14) +
            b32(4 + len(coarse)) + coarse + fine)


def clip_information(clip, start, end, keyframes):
    info = b'\0\0\1\1' + b32(0) + b32(8000000) + b32(clip.stat().st_size // 192) + bytes(128)
    info += b16(31) + b'\x80HDMV' + bytes(26)
    sequence = b'\0\1' + b32(0) + b'\1\0' + b16(0x1001) + b32(0) + b32(start) + b32(end)
    program = b'\0\1' + b32(0) + b16(0x100) + b'\3\0'
    for pid, attributes in (BASE, LAYER, SOUND):
        program += pid + bytes([21]) + attributes.ljust(21, b'\0')
    parts = [sized(p) for p in (info, sequence, program, seek_table(keyframes), b'\0\0')]
    places = [40 + sum(len(p) for p in parts[:i]) for i in range(1, 5)]
    return b'HDMV0300' + b''.join(map(b32, places)) + bytes(16) + b''.join(parts)


def playlist(items):
    body = b'\0\0' + b16(len(items)) + b16(0)
    for index, (name, start, end) in enumerate(items):
        streams = b'\0\0' + bytes([1, 1, 0, 0, 0, 0, 0, 1]) + bytes(4)
        for pid, attributes in (BASE, SOUND, LAYER):
            streams += b'\x09\1' + pid + bytes(6) + bytes([len(attributes)]) + attributes
        item = (name.encode() + b'M2TS' + b16(6 if index else 1) + b'\0' + b32(start) + b32(end) +
                bytes(12) + b16(len(streams)) + streams)
        body += b16(len(item)) + item
    application, body = sized(b'\0\1' + bytes(12)), sized(body)
    marks = sized(b16(1) + b'\0\1' + b16(0) + b32(items[0][1]) + b'\xff\xff' + b32(0))
    first = 40 + len(application)
    return b'MPLS0300' + b32(first) + b32(first + len(body)) + bytes(24) + application + body + marks


def write(folder, clips):
    """Moves the clips into folder/BDMV and returns the playlist's path."""
    root = pathlib.Path(folder) / 'BDMV'
    for name in ('PLAYLIST', 'STREAM', 'CLIPINF'):
        (root / name).mkdir(parents=True, exist_ok=True)
    items = []
    for index, clip in enumerate(clips):
        name = f'{index + 1:05d}'
        clip = pathlib.Path(clip).replace(root / 'STREAM' / f'{name}.m2ts')
        found = subprocess.run(['ffprobe', '-v', 'error', '-select_streams', 'v:0', '-show_entries',
                                'packet=pts,pos,flags', '-of', 'json', str(clip)], capture_output=True, check=True)
        packets = [p for p in json.loads(found.stdout)['packets'] if 'pts' in p]
        times = [int(p['pts']) for p in packets]
        start, end = min(times) // 2, (max(times) + 3754) // 2
        keyframes = [(int(p['pts']) // 2, int(p['pos']) // 192) for p in packets if 'K' in p['flags']]
        (root / 'CLIPINF' / f'{name}.clpi').write_bytes(clip_information(clip, start, end, keyframes))
        items.append((name, start, end))
    title = b'\x40' + bytes(11)
    (root / 'index.bdmv').write_bytes(b'INDX0300' + b32(78) + bytes(28) + sized(bytes(34)) +
                                      sized(title * 2 + b16(1) + title))
    (root / 'MovieObject.bdmv').write_bytes(b'MOBJ0300' + bytes(32) + sized(bytes(6)))
    path = root / 'PLAYLIST' / '00001.mpls'
    path.write_bytes(playlist(items))
    return path
