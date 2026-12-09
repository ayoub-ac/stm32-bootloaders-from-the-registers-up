#!/usr/bin/env python3
"""cut.py - interrupt updates on purpose and check that the board
always comes back with a program that works (Chapter 9).

    python3 tools/cut.py [RUNS]

Erases the boot log and both slots, programs code/boot, then needs
code/ch09/big built for versions 1
to RUNS + 1 (check-all.sh builds them). Each run starts an update of
big to the next version and resets the board, through its NRST pin,
at one of four points:

  erase   while the bootloader erases the free slot
  write   after a random number of 256-byte writes
  check   after the image was checked and logged, before BOOT
  trial   a few milliseconds after the new version started

After the reset the script reads the bootloader's state, lets it
boot, and records which version runs and whether it confirmed. A run
passes when a confirmed version runs afterwards: the old one, or the
new one if its record made it to the log.
"""
import os
import random
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import blflash  # noqa: E402
import board  # noqa: E402

BIG = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..',
                   'code', 'ch09', 'big', 'build', 'big-v%d')
BOOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..',
                    'code', 'boot', 'build', 'boot.elf')
POINTS = ['erase', 'write', 'check', 'trial']


def nrst_reset():
    board.openocd('reset_config srst_only srst_nogate', 'init',
                  'reset run', 'shutdown')


def settle(bl, seconds=1.5):
    """Let the bootloader boot; return (version running, confirmed)."""
    bl.boot()
    t0, buf = time.time(), b''
    while time.time() - t0 < seconds:
        buf += bl.ser.read(4096)
    lines = buf.decode(errors='replace').splitlines()
    running = [l for l in lines if l.startswith('big: version')]
    version = int(running[-1].split()[2]) if running else None
    confirmed = any(l.startswith('big: confirmed') or
                    l.startswith('big: nothing to confirm')
                    for l in lines)
    return version, confirmed, lines


def install(bl, version):
    info = bl.enter()
    image = open(BIG % version + '-%s.img' % 'ab'[info['target']],
                 'rb').read()
    bl.write_image(image)
    return settle(bl)


def one(bl, version, point, rng):
    info = bl.enter()
    image = open(BIG % version + '-%s.img' % 'ab'[info['target']],
                 'rb').read()
    where = point
    if point == 'erase':
        bl.send(blflash.ERASE, len(image).to_bytes(4, 'little'))
        nrst_reset()
    elif point == 'write':
        stop = rng.randrange(0, len(image) // blflash.CHUNK) * blflash.CHUNK
        where = 'write at %d' % stop
        if bl.write_image(image, stop_after=lambda off: off == stop) is None:
            nrst_reset()
    elif point == 'check':
        bl.write_image(image)
        nrst_reset()
    else:
        bl.write_image(image)
        delay = rng.uniform(0.0, 0.02)
        where = 'trial +%.0f ms' % (delay * 1000)
        bl.request(blflash.BOOT)
        time.sleep(delay)
        nrst_reset()
    after = bl.enter()
    running, confirmed, _ = settle(bl)
    return info, where, after, running, confirmed


def run(runs=12, seed=1, log=print):
    rng = random.Random(seed)
    board.openocd('reset_config srst_only srst_nogate connect_assert_srst',
                  'init', 'reset halt',
                  'flash erase_address 0x08004000 0x1C000', 'shutdown')
    board.flash(BOOT)
    passed = 0
    with blflash.open_port() as ser:
        bl = blflash.Bootloader(ser)
        running, confirmed, _ = install(bl, 1)
        log('start: version %s running, confirmed %s' % (running, confirmed))
        log('run cut at        before | after, pending | runs')
        good = running
        for i in range(runs):
            new = i + 2
            point = POINTS[i % len(POINTS)]
            info, where, after, running, confirmed = one(bl, new, point, rng)
            ok = confirmed and running in (good, new)
            passed += ok
            log('%2d %-14s %s v%-3d| %s v%-3d %s | v%-3s %s  %s' % (
                i + 1, where, blflash.slot_name(info['active']),
                info['active_version'], blflash.slot_name(after['active']),
                after['active_version'],
                blflash.slot_name(after['pending']), running,
                'confirmed' if confirmed else 'unconfirmed',
                'ok' if ok else 'FAIL'))
            if ok:
                good = running
    log('%d of %d interrupted updates came back with a confirmed '
        'version' % (passed, runs))
    return passed, runs


if __name__ == '__main__':
    run(int(sys.argv[1]) if len(sys.argv) > 1 else 12)
