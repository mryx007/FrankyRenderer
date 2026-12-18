"""Send commands to a playing FrankyRenderer (docs/control-channel.md).

  py control_client.py status
  py control_client.py "set Renderer.saturation=1.2" commit
  py control_client.py            (type commands, empty line ends)
"""

import ctypes
import ctypes.wintypes as w
import sys

user32 = ctypes.WinDLL('user32', use_last_error=True)
HWND_MESSAGE = w.HWND(-3)
WM_COPYDATA = 0x004A


class COPYDATASTRUCT(ctypes.Structure):
    _fields_ = [('dwData', ctypes.c_size_t), ('cbData', w.DWORD), ('lpData', ctypes.c_void_p)]


WNDPROC = ctypes.WINFUNCTYPE(ctypes.c_ssize_t, w.HWND, w.UINT, w.WPARAM, w.LPARAM)
user32.DefWindowProcW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]
user32.DefWindowProcW.restype = ctypes.c_ssize_t
user32.SendMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]
user32.SendMessageW.restype = ctypes.c_ssize_t
user32.CreateWindowExW.restype = w.HWND
user32.FindWindowExW.restype = w.HWND
user32.FindWindowExW.argtypes = [w.HWND, w.HWND, w.LPCWSTR, w.LPCWSTR]
user32.GetWindowTextW.argtypes = [w.HWND, w.LPWSTR, ctypes.c_int]
replies = []


@WNDPROC
def window_proc(hwnd, msg, wparam, lparam):
    if msg == WM_COPYDATA:
        data = ctypes.cast(lparam, ctypes.POINTER(COPYDATASTRUCT)).contents
        replies.append(ctypes.string_at(data.lpData, data.cbData).decode('utf-8', 'replace'))
        return 1
    return user32.DefWindowProcW(hwnd, msg, wparam, lparam)


def channels():
    found, window = [], None
    while True:
        window = user32.FindWindowExW(HWND_MESSAGE, window, 'FrankyRendererControl', None)
        if not window:
            return found
        title = ctypes.create_unicode_buffer(32)
        user32.GetWindowTextW(window, title, 32)
        found.append((window, title.value))


def main():
    found = channels()
    if not found:
        sys.exit('No player with FrankyRenderer is running.')
    channel, pid = found[0]
    print(f'Player process {pid}' + (f' (first of {len(found)})' if len(found) > 1 else ''))

    class WNDCLASSW(ctypes.Structure):
        _fields_ = [('style', w.UINT), ('lpfnWndProc', WNDPROC), ('cbClsExtra', ctypes.c_int),
                    ('cbWndExtra', ctypes.c_int), ('hInstance', w.HINSTANCE), ('hIcon', w.HICON),
                    ('hCursor', w.HANDLE), ('hbrBackground', w.HBRUSH), ('lpszMenuName', w.LPCWSTR),
                    ('lpszClassName', w.LPCWSTR)]

    wc = WNDCLASSW(lpfnWndProc=window_proc, lpszClassName='FrankyControlClient')
    user32.RegisterClassW(ctypes.byref(wc))
    client = user32.CreateWindowExW(0, 'FrankyControlClient', '', 0, 0, 0, 0, 0, HWND_MESSAGE, None, None, None)

    def send(command):
        payload = command.encode('utf-8')
        buffer = ctypes.create_string_buffer(payload, len(payload))
        data = COPYDATASTRUCT(1, len(payload), ctypes.cast(buffer, ctypes.c_void_p))
        replies.clear()
        user32.SendMessageW(channel, WM_COPYDATA, client, ctypes.addressof(data))
        print(replies[0] if replies else '(no reply)')

    commands = sys.argv[1:]
    if commands:
        for command in commands:
            print(f'> {command}')
            send(command)
        return
    while command := input('> ').strip():
        send(command)


if __name__ == '__main__':
    main()
