#!/usr/bin/env python3
"""blflash.py - update the NUCLEO-G431RB through the book's bootloader
(code/boot) over the ST-LINK's virtual COM port.

    python3 tools/blflash.py IMAGE          e.g. code/ch06/hello/build/hello-v2
    python3 tools/blflash.py --info

Resets the board and catches the bootloader's 300 ms window, asks
which slot is free, writes the image built for that slot (IMAGE-a.img
or IMAGE-b.img), has the bootloader check it, then lets it boot.

A frame is 0xB1, a command or status byte, a 16-bit length, the data
and a CRC-32 of everything after 0xB1, little-endian throughout. The
host sends one frame and waits for the answer before the next: the
bootloader cannot receive while the flash is busy (Chapter 6).
"""
import os
import sys
import threading
import time
import zlib

import serial

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import board  # noqa: E402

SOF = 0xB1
INFO, ERASE, WRITE, CHECK, BOOT = 1, 2, 3, 4, 5
STATUS = ['ok', 'bad frame', 'bad command', 'bad argument',
          'flash error', 'bad image']
IMAGE = ['ok', 'no image', 'bad header', 'too big',
         'linked for the other slot', 'bad CRC', 'bad vector table']
CHUNK = 256


class Error(Exception):
    pass


def slot_name(n):
    return 'AB'[n] if n in (0, 1) else '-'


class Bootloader:
    def __init__(self, ser):
        self.ser = ser
        self.text = []          # lines the board printed meanwhile
        self._line = b''

    def send(self, cmd, data=b''):
        body = bytes([cmd]) + len(data).to_bytes(2, 'little') + data
        self.ser.write(bytes([SOF]) + body +
                       zlib.crc32(body).to_bytes(4, 'little'))

    def _byte(self, deadline):
        while time.time() < deadline:
            b = self.ser.read(1)
            if b:
                return b[0]
        raise Error('timeout')

    def recv(self, timeout):
        """The next answer frame; text before it goes to self.text."""
        deadline = time.time() + timeout
        while True:
            b = self._byte(deadline)
            if b == SOF:
                break
            if b == 0x0A:
                self.text.append(self._line.decode(errors='replace')
                                 .strip())
                self._line = b''
            elif b != 0x0D:
                self._line += bytes([b])
        head = bytes(self._byte(deadline) for _ in range(3))
        n = int.from_bytes(head[1:3], 'little')
        rest = bytes(self._byte(deadline) for _ in range(n + 4))
        data, crc = rest[:n], int.from_bytes(rest[n:], 'little')
        if zlib.crc32(head + data) != crc:
            raise Error('answer with a bad CRC')
        return head[0], data

    def request(self, cmd, data=b'', timeout=1.0):
        self.send(cmd, data)
        status, answer = self.recv(timeout)
        if status != 0:
            detail = ''
            if status == 4:
                detail = ': FLASH_SR 0x%08x' % int.from_bytes(answer,
                                                              'little')
            if status == 5:
                detail = ': ' + IMAGE[answer[0]]
            raise Error(STATUS[status] + detail)
        return answer

    def enter(self, reset=True, timeout=5.0):
        """Reset the board through NRST and catch the bootloader's
        300 ms window: INFO frames go out every 30 ms from before the
        reset until OpenOCD returns, so one reaches the window; the
        bootloader then stays in update mode. Only answers read after
        the reset count."""
        if reset:
            stop = threading.Event()

            def spam():
                while not stop.is_set():
                    self.send(INFO)
                    time.sleep(0.03)
            t = threading.Thread(target=spam, daemon=True)
            t.start()
            try:
                board.openocd('reset_config srst_only srst_nogate',
                              'init', 'reset run', 'shutdown')
                time.sleep(0.1)
            finally:
                stop.set()
                t.join()
            self.ser.reset_input_buffer()
        deadline = time.time() + timeout
        while time.time() < deadline:
            self.send(INFO)
            try:
                status, data = self.recv(0.1)
            except Error:
                continue
            if status == 0 and len(data) == 20:
                time.sleep(0.1)             # answers to the extra INFOs
                self.ser.reset_input_buffer()
                return self.parse_info(data)
        raise Error('no bootloader window')

    @staticmethod
    def parse_info(d):
        def slot(b):
            return b if b in (0, 1) else None
        return {'active': slot(d[1]), 'pending': slot(d[2]),
                'target': d[3],
                'active_version': int.from_bytes(d[4:8], 'little'),
                'pending_version': int.from_bytes(d[8:12], 'little'),
                'attempts': int.from_bytes(d[12:16], 'little'),
                'slot_size': int.from_bytes(d[16:20], 'little')}

    def info(self):
        return self.parse_info(self.request(INFO))

    def write_image(self, image, stop_after=None):
        """Erase, write and check. A test can pass stop_after: a
        function of the offset that returns True to stop part-way."""
        self.request(ERASE, len(image).to_bytes(4, 'little'), timeout=5)
        for off in range(0, len(image), CHUNK):
            if stop_after is not None and stop_after(off):
                return None
            self.request(WRITE, off.to_bytes(4, 'little') +
                         image[off:off + CHUNK])
        return int.from_bytes(self.request(CHECK, timeout=2), 'little')

    def boot(self):
        self.request(BOOT)


def open_port():
    return serial.Serial(board.port(), 115200, timeout=0.01)


def update(base, log=print):
    """Install base-a.img or base-b.img, whichever fits the free slot,
    and boot it. Returns (info before, version installed)."""
    with open_port() as ser:
        bl = Bootloader(ser)
        info = bl.enter()
        path = '%s-%s.img' % (base, 'ab'[info['target']])
        image = open(path, 'rb').read()
        log('blflash: active %s v%d, writing %s (%d bytes) to slot %s' %
            (slot_name(info['active']), info['active_version'],
             os.path.basename(path), len(image), 'AB'[info['target']]))
        t0 = time.time()
        version = bl.write_image(image)
        log('blflash: checked, version %d, %.1f s' %
            (version, time.time() - t0))
        bl.boot()
        return info, version


def main():
    if sys.argv[1:] == ['--info']:
        with open_port() as ser:
            info = Bootloader(ser).enter()
        print(info)
        return
    update(sys.argv[1])


if __name__ == '__main__':
    main()
