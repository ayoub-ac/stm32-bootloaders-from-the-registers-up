#!/usr/bin/env python3
"""labs.py - run the book's labs on the NUCLEO-G431RB and check them.

    python3 tools/labs.py            every lab, in book order
    python3 tools/labs.py flashtest  one lab

Run `sh tools/check-all.sh` (or make in each folder) first. A lab
passes when every check holds; the script prints the lines it judged,
which are the book's expected output, and appends them to
research/lab-results.txt. The labs of Chapters 6 to 9 share the
board's state (the bootloader, its log and both slots) and must run
in order; each starts from an erased log and empty slots when it
needs to.
"""
import io
import os
import re
import subprocess
import sys
import time
from contextlib import redirect_stdout

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import blflash  # noqa: E402
import board  # noqa: E402
import cut  # noqa: E402

BOOK = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
CODE = os.path.join(BOOK, 'code')
RESEARCH = os.path.join(BOOK, 'research')
LABS = {}


class Fail(Exception):
    pass


def need(cond, what):
    if not cond:
        raise Fail(what)


def lab(name):
    def wrap(fn):
        LABS[name] = fn
        return fn
    return wrap


def elf(path):
    return os.path.join(CODE, path, 'build', os.path.basename(path) + '.elf')


def img(path, version):
    return os.path.join(CODE, path, 'build', '%s-v%d' %
                        (os.path.basename(path), version))


def make(path, defs='', version=None, clean=False):
    args = ['make', '-s', '-C', os.path.join(CODE, path),
            'PYTHON=' + sys.executable, 'DEFS=' + defs]
    if version is not None:
        args.append('VERSION=%d' % version)
    if defs or clean:
        subprocess.run(['make', '-s', '-C', os.path.join(CODE, path),
                        'clean'], check=True)
    r = subprocess.run(args, capture_output=True, text=True)
    if r.returncode:
        raise Fail('make %s failed:\n%s' % (path, r.stderr[-600:]))


def texts(path, seconds):
    return [t for _, t in board.run(elf(path), seconds)]


def find(lines, prefix):
    for l in lines:
        if l.startswith(prefix):
            return l
    raise Fail('no line starting with %r' % prefix)


def fresh_board():
    """Erase the boot log and both slots; program the bootloader."""
    board.openocd('reset_config srst_only srst_nogate connect_assert_srst',
                  'init', 'reset halt',
                  'flash erase_address 0x08004000 0x1C000', 'shutdown')
    board.flash(elf('boot'))


def session(bl, seconds):
    t0, buf = time.time(), b''
    while time.time() - t0 < seconds:
        buf += bl.ser.read(4096)
    return [l.strip() for l in buf.decode(errors='replace').splitlines()
            if l.strip()]


def install(bl, base, seconds):
    info = bl.enter()
    image = open('%s-%s.img' % (base, 'ab'[info['target']]), 'rb').read()
    version = bl.write_image(image)
    bl.boot()
    return info, version, session(bl, seconds)


# ---- Chapter 1 -------------------------------------------------------

@lab('info')
def info_lab():
    lines = texts('ch01/info', 0.5)
    need('DEV_ID 0x468' in find(lines, 'DEV_ID'), 'device ID 0x468')
    need(find(lines, 'flash size') == 'flash size 128 KB', '128 KB')
    need('RDP 0xaa' in find(lines, '  RDP'), 'RDP level 0')
    need('main flash' in find(lines, 'at address 0'), 'boot from flash')
    a, b = find(lines, 'words at 0x0000'), find(lines, 'words at 0x0800')
    need(a.split(':')[1] == b.split(':')[1], 'address 0 aliases flash')
    need(find(lines, 'ROM bootloader ID').endswith('0xd4'), 'ROM ID 0xD4')
    return lines[1:-1]


# ---- Chapter 2 -------------------------------------------------------

@lab('rombl')
def rombl_lab():
    import rombl
    out = io.StringIO()
    with redirect_stdout(out):
        rombl.main()
    lines = out.getvalue().splitlines()
    need(any('protocol version 3.1' in l for l in lines), 'USART V3.1')
    need(any('product ID 0x0468' in l for l in lines), 'product 0x468')
    need(any('bootloader ID 0xd4' in l for l in lines), 'ID 0xD4')
    need(any('rombl: SYSCLK' in l for l in lines), 'restarted')
    return [l for l in lines if 'Info :' not in l]


# ---- Chapter 3 -------------------------------------------------------

@lab('handover')
def handover_lab():
    out = []
    cases = [('as written', '', '', 0, 1000),
             ('KEEP_SYSTICK', '-DKEEP_SYSTICK', '', None, 1000),
             ('SKIP_VTOR, NO_VTOR', '-DSKIP_VTOR', '-DNO_VTOR', 0, 1000),
             ('SKIP_VTOR, NO_VTOR, TICK_SLOT=1', '-DSKIP_VTOR',
              '-DNO_VTOR -DTICK_SLOT=1', 0, 0)]
    for name, bdefs, adefs, early, per_s in cases:
        make('ch03/boot0', bdefs, clean=True)
        make('ch03/ticker', adefs, 1, clean=True)
        board.openocd(
            'reset_config srst_only srst_nogate connect_assert_srst',
            'init', 'reset halt', 'program {%s} 0x08005000 verify' %
            (img('ch03/ticker', 1) + '-a.img').replace('\\', '/'),
            'shutdown')
        lines = texts('ch03/boot0', 2.5)
        before = int(find([l for l in lines if 'before' in l],
                          'ticker:').split()[1])
        in_1s = int(find([l for l in lines if 'in 1 s' in l],
                         'ticker:').split()[1])
        if early is not None:
            need(before == early, '%s: %d early ticks' % (name, early))
        else:
            need(before > 0, '%s: early ticks arrive' % name)
        need(abs(in_1s - per_s) <= 1, '%s: %d ticks in 1 s' % (name, per_s))
        out.append('-- boot0 %s' % name)
        out += [l for l in lines if l.startswith(('boot0: slot',
                                                  'ticker'))]
    make('ch03/boot0', clean=True)
    make('ch03/ticker', '', 1, clean=True)
    return out


# ---- Chapter 4 -------------------------------------------------------

@lab('flashtest')
def flashtest_lab():
    lines = texts('ch04/flashtest', 1.0)
    e = find(lines, 'erase:')
    us = int(e.split()[1])
    need(20000 <= us <= 25000, 'page erase 20 to 25 ms')
    need('errors none, 512 of 512' in e, 'erased to 0xFFFFFFFF')
    need('errors none, 256 of 256' in find(lines, '  errors'),
         'page programmed')
    need('PROGERR' in find(lines, 'program over data'), 'PROGERR')
    need(': none' in find(lines, 'program zeros'), 'zeros allowed')
    need('PGAERR' in find(lines, 'program at addr + 4'), 'PGAERR')
    need('SIZERR' in find(lines, 'byte write'), 'SIZERR')
    need(find(lines, 'program with EOPIE = 0').endswith('EOP = 0'), 'EOP 0')
    need(find(lines, 'program with EOPIE = 1').endswith('EOP = 1'), 'EOP 1')
    polls = re.findall(r'\d+', find(lines, 'BSY polls'))
    need(int(polls[0]) > 100000 and int(polls[1]) < 10, 'flash stalls')
    return lines[1:-1]


# ---- Chapter 5 -------------------------------------------------------

@lab('crc')
def crc_lab():
    lines = texts('ch05/crc', 0.5)
    c = find(lines, '"123456789"')
    need(c.count('0xcbf43926') == 3, 'check value 0xCBF43926')
    need('68 of 68' in find(lines, 'lengths'), 'all lengths agree')
    s = find(lines, 'slot A')
    hw, sw = re.findall(r'0x[0-9a-f]{8}', s)
    need(hw == sw, 'unit and C agree on the slot')
    return lines[1:-1]


# ---- Chapters 6 to 8 -------------------------------------------------

@lab('update')
def update_lab():
    fresh_board()
    for v in (1, 2):
        make('ch06/hello', version=v)
    out = []
    with blflash.open_port() as ser:
        bl = blflash.Bootloader(ser)
        info, version, lines = install(bl, img('ch06/hello', 1), 2.5)
        need(info['active'] is None and info['target'] == 0, 'empty: A')
        need('hello: version 1 in slot A' in lines, 'v1 runs in A')
        need('hello: confirmed' in lines, 'v1 confirms')
        out += ['-- install version 1: active %s, free slot %s' % (
            blflash.slot_name(info['active']), 'AB'[info['target']])]
        out += lines
        t0 = time.time()
        info, version, lines = install(bl, img('ch06/hello', 2), 2.5)
        need(info['active'] == 0 and info['target'] == 1, 'next: B')
        need('hello: version 2 in slot B' in lines, 'v2 runs in B')
        need('hello: confirmed' in lines, 'v2 confirms')
        out += ['-- install version 2: active %s, free slot %s' % (
            blflash.slot_name(info['active']), 'AB'[info['target']])]
        out += lines
    return out


@lab('logtest')
def logtest_lab():
    lines = texts('ch07/logtest', 3.0)
    s = find(lines, '3800 appends')
    need('0 flash errors, 0 read-back mismatches' in s, 'log consistent')
    need('15 compactions' in s, '15 compactions')
    return lines[1:-1]


@lab('rollback')
def rollback_lab():
    fresh_board()
    make('ch06/hello', version=1)
    make('ch08/hang', version=2)
    make('ch08/crash', version=3)
    out = []
    with blflash.open_port() as ser:
        bl = blflash.Bootloader(ser)
        install(bl, img('ch06/hello', 1), 2.0)
        for base, name in ((img('ch08/hang', 2), 'hang'),
                           (img('ch08/crash', 3), 'crash')):
            info, version, lines = install(bl, base, 9.0)
            trials = [l for l in lines if 'starting' in l and 'trial' in l]
            need(len(trials) == 3, '%s: three trials' % name)
            need(sum('reset by the watchdog' in l for l in lines) == 3,
                 '%s: three watchdog resets' % name)
            need(any('rejected' in l for l in lines), '%s: rejected' % name)
            need(any('version 1, confirmed' in l for l in lines),
                 '%s: back to version 1' % name)
            out += ['-- install %s, version %d' % (name, version)]
            out += [l for l in lines if 'alive' not in l]
    return out


# ---- Chapter 9 -------------------------------------------------------

@lab('cut')
def cut_lab():
    for v in range(1, 14):
        make('ch09/big', version=v)
    out = []
    passed, runs = cut.run(12, log=out.append)
    need(passed == runs, 'every interrupted update recovers')
    return out


def main(argv):
    names = argv or list(LABS)
    os.makedirs(RESEARCH, exist_ok=True)
    failed = 0
    with open(os.path.join(RESEARCH, 'lab-results.txt'), 'a',
              encoding='utf-8') as res:
        for name in names:
            t0 = time.time()
            try:
                lines = LABS[name]()
                status = 'PASS'
            except Fail as e:
                lines, status = [str(e)], 'FAIL'
                failed += 1
            print('%s %s (%.0f s)' % (status, name, time.time() - t0))
            for l in lines:
                print('    ' + l)
            res.write('== %s %s %s\n' % (time.strftime('%Y-%m-%d %H:%M'),
                                         status, name))
            res.write(''.join(l + '\n' for l in lines))
    print('%d labs, %d failed' % (len(names), failed))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
