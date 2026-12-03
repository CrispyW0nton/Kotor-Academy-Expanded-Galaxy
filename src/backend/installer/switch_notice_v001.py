"""What the player sees between two games: a small status window, a plain message when the second game cannot start,
and the second game's window brought to the front. Nothing here can stop a start: every failure is ignored."""
import ctypes as C
from ctypes import wintypes as W
import os
import queue
import sys
import threading
import time

NAMES = {"k1": "KOTOR I", "k2": "KOTOR II"}
# (text found in the technical reason, what the player is told)
PLAIN = (
    ("Switch stopped: crash", "The first game closed with an error, so the switch was stopped."),
    ("Switch stopped: unclean", "The first game closed with an error, so the switch was stopped."),
    ("Switch stopped: request-age", "The first game took too long to close, so the switch was stopped."),
    ("Switch stopped:", "The switch was stopped. Start the other game from the launcher."),
    ("signed update check", "Play KOTOR II once from the launcher first, so the update can finish."),
    ("6 GiB", "Not enough free memory to switch. Close other programs so about 6 GB is free, then try again."),
    ("switch limit", "The games have been switched many times in a row. Quit and start again from the launcher."),
    ("running game/runtime", "Another game is still running. Close it, then try again."),
    ("did not come from", "This game was not started by the Kotor Academy launcher."),
    ("come from the running game", "This game was not started by the Kotor Academy launcher."),
    ("malformed", "The switch request was not understood. Quit and use the launcher."),
    ("session still holds", "A previous session of that game is still closing. Try again in a minute."),
    ("owns Jedi Academy", "Jedi Academy is still closing. Try again in a minute."),
    ("Jedi Academy", "Jedi Academy did not start. Quit and use the launcher."),
    ("Workshop", "Remove Steam Workshop mods for that game, then try again."),
    ("catalog", "{other} needs a repair: run Kotor Academy Setup and choose Repair."),
    ("Setup must", "{other} needs a repair: run Kotor Academy Setup and choose Repair."),
    ("Setup file", "{other} needs a repair: run Kotor Academy Setup and choose Repair."),
    ("idle map", "{other} needs a repair: run Kotor Academy Setup and choose Repair."),
    ("patch configuration", "{other} needs a repair: run Kotor Academy Setup and choose Repair."),
    ("patch loader", "{other} did not open properly. Start it from the launcher."),
)
FALLBACK = "{other} cannot be started right now. Quit and use the launcher."


def plain(reason, target):
    other = NAMES.get(target, "The other game")
    for mark, text in PLAIN:
        if mark.casefold() in str(reason).casefold():
            return text.format(other=other)
    return FALLBACK.format(other=other)


BLACK, GOLD, CRIMSON, INK = 0x100D0C, 0x3C8AB8, 0x12167A, 0xDDE9EE  # 0x00BBGGRR, as in the launcher and Setup
WIDE, LOGO_H = 560, 128
PROC = C.WINFUNCTYPE(C.c_ssize_t, W.HWND, W.UINT, W.WPARAM, W.LPARAM)


class CLASSW(C.Structure):
    _fields_ = [("style", W.UINT), ("proc", PROC), ("a", C.c_int), ("b", C.c_int), ("instance", W.HINSTANCE), ("icon", W.HICON),
                ("cursor", W.HANDLE), ("brush", W.HBRUSH), ("menu", W.LPCWSTR), ("name", W.LPCWSTR)]


class PAINT(C.Structure):
    _fields_ = [("dc", W.HDC), ("erase", W.BOOL), ("rect", W.RECT), ("restore", W.BOOL), ("update", W.BOOL), ("more", W.BYTE * 32)]


class BITMAP(C.Structure):
    _fields_ = [("type", W.LONG), ("wide", W.LONG), ("high", W.LONG), ("row", W.LONG), ("planes", W.WORD), ("bits", W.WORD), ("data", W.LPVOID)]


class Panel:
    """A small Kotor Academy window: emblem, rule, text and an optional OK button. Its owner thread runs its messages."""
    count = 0

    def __init__(self, text, button=None, place=(None, None), unseen=False):
        self.value, self.button, self.done = text, button, False
        u, g, k, s = C.WinDLL("user32", use_last_error=True), C.WinDLL("gdi32"), C.WinDLL("kernel32"), C.WinDLL("shell32")
        self.u, self.g = u, g
        for call, result, args in (
                (u.CreateWindowExW, W.HWND, [W.DWORD, W.LPCWSTR, W.LPCWSTR, W.DWORD, C.c_int, C.c_int, C.c_int, C.c_int,
                                             W.HWND, W.HMENU, W.HINSTANCE, W.LPVOID]),
                (u.DefWindowProcW, C.c_ssize_t, [W.HWND, W.UINT, W.WPARAM, W.LPARAM]),
                (u.RegisterClassW, W.ATOM, [C.POINTER(CLASSW)]), (u.UnregisterClassW, W.BOOL, [W.LPCWSTR, W.HINSTANCE]),
                (u.LoadCursorW, W.HANDLE, [W.HINSTANCE, C.c_void_p]), (u.LoadImageW, W.HANDLE, [W.HINSTANCE, W.LPCWSTR, W.UINT, C.c_int, C.c_int, W.UINT]),
                (u.BeginPaint, W.HDC, [W.HWND, C.POINTER(PAINT)]), (u.EndPaint, W.BOOL, [W.HWND, C.POINTER(PAINT)]),
                (u.FillRect, C.c_int, [W.HDC, C.POINTER(W.RECT), W.HBRUSH]), (u.FrameRect, C.c_int, [W.HDC, C.POINTER(W.RECT), W.HBRUSH]),
                (u.DrawTextW, C.c_int, [W.HDC, W.LPCWSTR, C.c_int, C.POINTER(W.RECT), W.UINT]),
                (u.InvalidateRect, W.BOOL, [W.HWND, C.c_void_p, W.BOOL]), (u.UpdateWindow, W.BOOL, [W.HWND]),
                (u.ShowWindow, W.BOOL, [W.HWND, C.c_int]), (u.DestroyWindow, W.BOOL, [W.HWND]), (u.SetForegroundWindow, W.BOOL, [W.HWND]),
                (u.SetLayeredWindowAttributes, W.BOOL, [W.HWND, W.DWORD, W.BYTE, W.DWORD]),
                (g.CreateSolidBrush, W.HBRUSH, [W.DWORD]), (g.CreateFontW, W.HANDLE, [C.c_int] * 5 + [W.DWORD] * 8 + [W.LPCWSTR]),
                (g.CreateCompatibleDC, W.HDC, [W.HDC]), (g.SelectObject, W.HANDLE, [W.HDC, W.HANDLE]), (g.DeleteObject, W.BOOL, [W.HANDLE]),
                (g.DeleteDC, W.BOOL, [W.HDC]), (g.GetObjectW, C.c_int, [W.HANDLE, C.c_int, C.c_void_p]),
                (g.BitBlt, W.BOOL, [W.HDC, C.c_int, C.c_int, C.c_int, C.c_int, W.HDC, C.c_int, C.c_int, W.DWORD]),
                (g.SetTextColor, W.DWORD, [W.HDC, W.DWORD]), (g.SetBkMode, C.c_int, [W.HDC, C.c_int]),
                (k.GetModuleHandleW, W.HINSTANCE, [W.LPCWSTR]), (s.ExtractIconW, W.HICON, [W.HINSTANCE, W.LPCWSTR, W.UINT])):
            call.restype, call.argtypes = result, args
        self.brushes = {c: g.CreateSolidBrush(c) for c in (BLACK, GOLD, CRIMSON)}
        self.font = g.CreateFontW(-19, 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 5, 0, "Segoe UI")
        self.logo = u.LoadImageW(None, os.path.join(os.path.dirname(os.path.abspath(__file__)), "data", "switch_emblem_v001.bmp"), 0, 0, 0, 0x2010)
        self.high = LOGO_H + (64 if button is None else 20 + 25 * (text.count("\n") + 1 + max(0, len(text) - 46) // 52) + 80)
        self.ok = W.RECT((WIDE - 140) // 2, self.high - 56, (WIDE + 140) // 2, self.high - 18)
        x, y = place
        x = (u.GetSystemMetrics(0) - WIDE) // 2 if x is None else x
        y = (u.GetSystemMetrics(1) - self.high) // 2 if y is None else y
        self.instance = k.GetModuleHandleW(None)
        Panel.count += 1
        self.name = "KotorAcademyPanel%d" % Panel.count
        self.proc = PROC(self.handle)
        kind = CLASSW(proc=self.proc, instance=self.instance, cursor=u.LoadCursorW(None, 32512),
                      icon=s.ExtractIconW(self.instance, sys.executable, 0), name=self.name)
        if not u.RegisterClassW(C.byref(kind)):
            raise OSError("window class")
        # the status line never takes the keyboard; the message does, and has its own taskbar button
        style = 0x8 | (0x80 | 0x08000000 if button is None else 0x40000) | (0x80000 | 0x20 if unseen else 0)
        self.hwnd = u.CreateWindowExW(style, self.name, "Kotor Academy", 0x80000000, x, y, WIDE, self.high, None, None, self.instance, None)
        if not self.hwnd:
            raise OSError("window")
        if unseen:
            u.SetLayeredWindowAttributes(self.hwnd, 0, 0, 2)
        u.ShowWindow(self.hwnd, 4 if button is None or unseen else 5)
        if button and not unseen:
            u.SetForegroundWindow(self.hwnd)
        u.UpdateWindow(self.hwnd)

    def handle(self, hwnd, message, first, second):
        try:
            if message == 0xF:
                self.paint(hwnd)
                return 0
            if message == 0x14:
                return 1
            if message == 0x10:
                self.done = True
                return 0
            if self.button:
                if message == 0x100 and first in (0x0D, 0x1B, 0x20):
                    self.done = True
                elif message == 0x202:
                    x, y = C.c_short(second & 0xFFFF).value, C.c_short(second >> 16 & 0xFFFF).value
                    self.done = self.ok.left <= x < self.ok.right and self.ok.top <= y < self.ok.bottom or self.done
        except (OSError, ValueError, C.ArgumentError):
            pass
        return self.u.DefWindowProcW(hwnd, message, first, second)

    def paint(self, hwnd):
        u, g, area = self.u, self.g, PAINT()
        dc = u.BeginPaint(hwnd, C.byref(area))
        full = W.RECT(0, 0, WIDE, self.high)
        u.FillRect(dc, C.byref(full), self.brushes[BLACK])
        if self.logo:
            size = BITMAP()
            g.GetObjectW(self.logo, C.sizeof(size), C.byref(size))
            mem = g.CreateCompatibleDC(dc)
            old = g.SelectObject(mem, self.logo)
            g.BitBlt(dc, (WIDE - size.wide) // 2, 10, size.wide, size.high, mem, 0, 0, 0xCC0020)
            g.SelectObject(mem, old)
            g.DeleteDC(mem)
        u.FillRect(dc, C.byref(W.RECT(24, LOGO_H, WIDE - 24, LOGO_H + 2)), self.brushes[CRIMSON])
        g.SelectObject(dc, self.font)
        g.SetBkMode(dc, 1)
        g.SetTextColor(dc, INK)
        if self.button is None:
            u.DrawTextW(dc, self.value, -1, C.byref(W.RECT(24, LOGO_H + 2, WIDE - 24, self.high - 2)), 0x1 | 0x4 | 0x20)
        else:
            u.DrawTextW(dc, self.value, -1, C.byref(W.RECT(32, LOGO_H + 20, WIDE - 32, self.ok.top - 8)), 0x1 | 0x10)
            u.FrameRect(dc, C.byref(self.ok), self.brushes[GOLD])
            g.SetTextColor(dc, 0x85CEEF)
            u.DrawTextW(dc, self.button, -1, C.byref(self.ok), 0x1 | 0x4 | 0x20)
        u.FrameRect(dc, C.byref(full), self.brushes[GOLD])
        u.EndPaint(hwnd, C.byref(area))

    def text(self, value):
        self.value = value
        self.u.InvalidateRect(self.hwnd, None, False)
        self.u.UpdateWindow(self.hwnd)

    def pump(self):
        message = W.MSG()
        while self.u.PeekMessageW(C.byref(message), None, 0, 0, 1):
            self.u.TranslateMessage(C.byref(message))
            self.u.DispatchMessageW(C.byref(message))

    def close(self):
        self.u.DestroyWindow(self.hwnd)
        self.u.UnregisterClassW(self.name, self.instance)
        for item in (*self.brushes.values(), self.font, self.logo):
            if item:
                self.g.DeleteObject(item)


class Banner:
    """A status line in the middle of the screen. It never takes the keyboard or the mouse focus."""

    def __init__(self, text, x=None, y=None):
        self.items = queue.Queue()
        self.hwnd, self.place = None, (x, y)
        self.ready = threading.Event()
        self.items.put(text)
        self.thread = threading.Thread(target=self.run, name="switch status window", daemon=True)
        try:
            self.thread.start()
            self.ready.wait(2)
        except RuntimeError:
            pass

    def text(self, value):
        self.items.put(value)

    def close(self):
        self.items.put(None)
        if self.thread.is_alive():
            self.thread.join(2)

    def run(self):
        try:
            panel = Panel(self.items.get(), place=self.place)
            self.hwnd = panel.hwnd
            self.ready.set()
            while True:
                panel.pump()
                try:
                    value = self.items.get(timeout=.05)
                except queue.Empty:
                    continue
                if value is None:
                    break
                panel.text(value)
            panel.close()
        except (OSError, ValueError, AttributeError, C.ArgumentError):
            pass
        finally:
            self.hwnd = None
            self.ready.set()


def failure(target, reason):
    """Tell the player why the second game did not start (the launcher window is closed by then)."""
    text = plain(reason, target) + "\n\nYou can start it from the Kotor Academy launcher."
    try:
        panel = Panel(text, "OK")
        while not panel.done:
            panel.pump()
            time.sleep(.02)
        panel.close()
        return
    except (OSError, ValueError, AttributeError, C.ArgumentError):
        pass
    try:
        box = C.WinDLL("user32").MessageBoxW
        box.argtypes = [W.HWND, W.LPCWSTR, W.LPCWSTR, W.UINT]
        box(None, text, "Kotor Academy", 0x30 | 0x10000 | 0x40000)  # only if our own window could not open
    except (OSError, AttributeError):
        print(text, file=sys.stderr, flush=True)


def to_front(hwnd):
    """Bring the started game to the front; Windows may refuse, then its taskbar button flashes instead."""
    try:
        u, k = C.WinDLL("user32"), C.WinDLL("kernel32")
        u.GetForegroundWindow.restype = W.HWND
        for call in (u.SetForegroundWindow, u.BringWindowToTop, u.IsIconic):
            call.argtypes = [W.HWND]
        u.GetWindowThreadProcessId.argtypes = [W.HWND, C.POINTER(W.DWORD)]
        u.AttachThreadInput.argtypes = [W.DWORD, W.DWORD, W.BOOL]
        front = u.GetForegroundWindow()
        if front == hwnd:
            return True
        mine, other = k.GetCurrentThreadId(), u.GetWindowThreadProcessId(front, None) if front else 0
        joined = bool(other and other != mine and u.AttachThreadInput(mine, other, True))
        try:
            u.BringWindowToTop(hwnd)
            u.SetForegroundWindow(hwnd)
        finally:
            if joined:
                u.AttachThreadInput(mine, other, False)
        return u.GetForegroundWindow() == hwnd
    except (OSError, AttributeError, C.ArgumentError):
        return False
