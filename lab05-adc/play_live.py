"""Play the board's ADC samples through the computer's speakers.

    python play_live.py --port COM3
    python play_live.py --port /dev/cu.usbmodem11303 --rate 8000 --baud 115200

The board sends one byte for each sample (0 to 254) and a marker byte
0xFF after every 63 samples. This program finds the markers, counts the
samples between two of them, and fills a gap with copies of the last
sample, so a lost byte does not shift the timing. It removes the DC
level of the input, so the generator's offset is not heard.

With --text (the tuner demo), a byte 0xFE after a marker starts a line of
text, ended by a newline; the program prints each line. The demo keeps
each sample below 0xFE. Do not use --text with a stream of Lab 5 Part A,
where a sample can be 0xFE.

Needs Python 3 with pyserial and sounddevice:
    python -m pip install pyserial sounddevice
Press Ctrl+C to stop.
"""
import argparse
import array
import collections
import threading
import time

import serial
import sounddevice

FRAME_SAMPLES = 63          # samples between two markers
SYNC = 0xFF                 # the marker byte
TEXT = 0xFE                 # with --text: starts a line of text
OUT_RATE = 48000            # sample rate of the sound card


class Stream:
    """Samples from the serial port, ready for the sound card."""

    def __init__(self, rate, text=False):
        self.rate = rate
        self.text = text            # 0xFE starts a line of text
        self.in_text = False        # inside a line of text
        self.line = bytearray()     # the line being received
        self.lines = collections.deque()  # complete lines, to print
        self.queue = collections.deque()
        self.lock = threading.Lock()
        self.synced = False         # a marker has been seen
        self.count = 0              # samples since the last marker
        self.last = 0.0             # last sample, for filling gaps
        self.mean = 127.0           # DC level, followed slowly
        self.received = 0
        self.filled = 0             # samples added for lost bytes
        self.dropped = 0            # samples dropped: too much delay
        self.empty = 0              # sound card asked, nothing there
        self.step = rate / OUT_RATE  # board samples per output sample
        self.phase = 1.0            # 1.0: take the next board sample
        self.hold = 0               # the board sample now playing

    def add(self, x):
        self.mean += (x - self.mean) / 1024.0        # DC level
        y = max(-32767, min(32767, int((x - self.mean) * 256)))
        self.last = y
        self.queue.append(y)

    def feed(self, data):
        with self.lock:
            for b in data:
                if self.in_text:                     # a line of text
                    if b == 0x0A:
                        self.lines.append(self.line.decode('ascii', 'replace'))
                        self.line = bytearray()
                        self.in_text = False
                    else:
                        self.line.append(b)
                    continue
                if self.text and b == TEXT:
                    self.in_text = True
                    continue
                if b == SYNC:
                    if self.synced and self.count < FRAME_SAMPLES:
                        missing = FRAME_SAMPLES - self.count
                        for _ in range(missing):     # bytes were lost
                            self.queue.append(self.last)
                        self.filled += missing
                    self.synced = True
                    self.count = 0
                elif self.synced:                    # skip text at start
                    self.add(b)
                    self.count += 1
                    self.received += 1
            excess = len(self.queue) - self.rate // 2    # over 0.5 s late
            if excess > 0:
                for _ in range(excess):
                    self.queue.popleft()
                self.dropped += excess

    def take(self, n):
        """n output samples: each board sample is held until the next
        one is due, as a converter with a sample-and-hold output does."""
        out = array.array('h', bytes(2 * n))
        with self.lock:
            for i in range(n):
                self.phase += self.step
                if self.phase >= 1.0:
                    self.phase -= 1.0
                    if self.queue:
                        self.hold = self.queue.popleft()
                    else:
                        self.hold = 0
                        self.empty += 1
                out[i] = self.hold
        return out.tobytes()


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--port', required=True, help='serial port of the board')
    ap.add_argument('--rate', type=int, default=8000,
                    help='sample rate of the board (default 8000)')
    ap.add_argument('--baud', type=int, default=115200,
                    help='baud rate of LPUART1 (default 115200)')
    ap.add_argument('--text', action='store_true',
                    help='print the text lines of the tuner demo')
    a = ap.parse_args()

    stream = Stream(a.rate, a.text)
    port = serial.Serial(a.port, a.baud, timeout=0.05)
    port.reset_input_buffer()

    stop = threading.Event()

    def read_loop():
        while not stop.is_set():
            stream.feed(port.read(4096))

    reader = threading.Thread(target=read_loop, daemon=True)
    reader.start()
    while len(stream.queue) < a.rate // 10:          # 0.1 s in reserve
        time.sleep(0.01)

    def play(outdata, frames, time_info, status):
        outdata[:] = stream.take(frames)

    print(f'Playing {a.port} at {a.rate} samples/s, {a.baud} baud. '
          'Ctrl+C stops.')
    with sounddevice.RawOutputStream(samplerate=OUT_RATE, channels=1,
                                     dtype='int16', callback=play):
        try:
            ticks = 0
            while True:
                time.sleep(0.1)
                ticks += 1
                while stream.lines:                  # --text: the tuner
                    print(stream.lines.popleft())
                if ticks % (50 if a.text else 10) == 0:
                    print(f'received {stream.received}, '
                          f'filled {stream.filled}, '
                          f'dropped {stream.dropped}, empty {stream.empty}')
        except KeyboardInterrupt:
            pass
    stop.set()
    reader.join()               # the last read ends within 0.05 s
    port.close()


if __name__ == '__main__':
    main()
