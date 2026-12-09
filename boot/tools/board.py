#!/usr/bin/env python3
"""board.py - run one program on the NUCLEO-G431RB and record what it
prints.

    python3 tools/board.py ELF SECONDS [--type T TEXT]... [--press T]

Programs the board over its ST-LINK with OpenOCD, resets it, and
records every line on the ST-LINK's virtual COM port (115200 8N1),
with the host time in seconds since the program's first line.
--type T TEXT sends TEXT to the console at T seconds; a \\r ends a
line. --press T raises B1's interrupt request at T seconds by writing
EXTI_SWIER1 bit 13 over the debug port, the same request a press
makes. Used by labs.py; also handy on its own.
"""
import os
import shutil
import subprocess
import sys
import threading
import time

import serial
import serial.tools.list_ports

OPENOCD = shutil.which('openocd') or r'C:\msys64\ucrt64\bin\openocd.exe'
BOARD = ['-f', 'board/st_nucleo_g4.cfg']
EXTI_SWIER1 = 0x40010410        # RM0440 §15.5.5: EXTI base + 0x10
B1_LINE = 1 << 13               # PC13 -> EXTI line 13


def port():
    """The ST-LINK's virtual COM port (USB vendor 0x0483, ST)."""
    for p in serial.tools.list_ports.comports():
        if p.vid == 0x0483:
            return p.device
    raise RuntimeError('no ST-LINK virtual COM port: is the board '
                       'connected?')


def openocd(*commands, timeout=30):
    args = [OPENOCD] + BOARD
    for c in commands:
        args += ['-c', c]
    r = subprocess.run(args, capture_output=True, text=True,
                       timeout=timeout)
    if r.returncode != 0:
        raise RuntimeError('openocd failed:\n' + r.stderr[-800:])
    return r.stderr


def flash(elf):
    """Program, verify and reset: the program starts at once. The
    connection is made with NRST held low, so a program that left the
    chip in any state can still be replaced."""
    openocd('reset_config srst_only srst_nogate connect_assert_srst',
            'program {%s} verify reset exit' % elf.replace('\\', '/'))


def press_cmds(times_ms):
    """One OpenOCD session that raises B1's request at each offset."""
    cmds, last = ['init'], 0
    for t in times_ms:
        if t > last:
            cmds.append('sleep %d' % (t - last))
        cmds.append('mww 0x%08x 0x%x' % (EXTI_SWIER1, B1_LINE))
        last = t
    return cmds + ['shutdown']


def run(elf, seconds, typed=(), presses=()):
    """Flash elf, run it for seconds after its first line, and return
    [(t, line)]. typed: [(t, text)]; presses: [(t, [offsets_ms])],
    a list of edges sent in one burst starting at t."""
    lines, buf = [], b''
    first = []
    ser = serial.Serial(port(), 115200, timeout=0.01)
    stop = threading.Event()

    def reader():
        nonlocal buf
        while not stop.is_set():
            data = ser.read(256)
            if not data:
                continue
            now = time.monotonic()
            buf += data
            while b'\n' in buf:
                raw, buf = buf.split(b'\n', 1)
                text = raw.decode('utf-8', 'replace').rstrip('\r')
                if not first:
                    first.append(now)
                lines.append((now - first[0], text))

    # The previous program keeps printing until it is stopped; its last
    # lines would otherwise count as this program's first.
    openocd('init', 'reset halt', 'shutdown')
    time.sleep(0.05)
    ser.reset_input_buffer()
    th = threading.Thread(target=reader, daemon=True)
    th.start()
    try:
        flash(elf)
        start = time.monotonic()
        while not first and time.monotonic() - start < 5:
            time.sleep(0.01)
        if not first:
            raise RuntimeError('the program printed nothing')
        t0 = first[0]
        events = sorted([(t, 'type', x) for t, x in typed]
                        + [(t, 'press', x) for t, x in presses])
        for t, kind, x in events:
            delay = t0 + t - time.monotonic()
            if delay > 0:
                time.sleep(delay)
            if kind == 'type':
                ser.write(x.encode())
            else:
                openocd(*press_cmds(x))
        delay = t0 + seconds - time.monotonic()
        if delay > 0:
            time.sleep(delay)
    finally:
        stop.set()
        th.join()
        ser.close()
    return lines


def main(argv):
    if len(argv) < 3:
        sys.exit(__doc__)
    elf, seconds = argv[1], float(argv[2])
    typed, presses, i = [], [], 3
    while i < len(argv):
        if argv[i] == '--type':
            text = argv[i + 2].replace('\\r', '\r')
            typed.append((float(argv[i + 1]), text))
            i += 3
        elif argv[i] == '--press':
            presses.append((float(argv[i + 1]), [0]))
            i += 2
        else:
            sys.exit('unknown option ' + argv[i])
    for t, text in run(elf, seconds, typed, presses):
        print('%8.3f %s' % (t, text))


if __name__ == '__main__':
    main(sys.argv)
