"""Plain, streaming launcher protocol. No GUI dependency; no silent long phase."""
import contextlib
import threading
import time

from installer.common_v1 import Refused


class Cancelled(Refused):
    pass


class Progress:
    def __init__(self, emit=print, cancelled=lambda: False, interval=1.0):
        self.emit, self.cancelled, self.interval = emit, cancelled, interval
        self.timings = {}
        self.detail = ''
        self._lock = threading.Lock()

    def say(self, line):
        with self._lock:
            self.emit(line)

    def check(self):
        if self.cancelled():
            raise Cancelled('Check cancelled. No player files were changed; the full read remains due.')

    @contextlib.contextmanager
    def phase(self, number, words, usual):
        self.check()
        self.detail = ''
        self.say(f'Step {number} of 8: {words}')
        start, done = time.monotonic(), threading.Event()

        def pulse():
            while not done.wait(self.interval):
                self.say(f'@progress {words}: {time.monotonic()-start:.1f}s elapsed; '
                         f'{self.detail}; usually {usual}')

        thread = threading.Thread(target=pulse, daemon=True)
        thread.start()
        try:
            yield
        finally:
            done.set()
            thread.join()
            self.timings[words] = round(time.monotonic() - start, 6)
