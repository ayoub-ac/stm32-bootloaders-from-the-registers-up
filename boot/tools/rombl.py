#!/usr/bin/env python3
"""rombl.py - start ST's system-memory bootloader through
code/ch02/rombl and talk to it over the ST-LINK's virtual COM port.

    python3 tools/rombl.py

The ROM listens on USART2 (PA2/PA3) at 8 bits, even parity, one stop
bit (AN2606 Table 115); the baud rate is whatever the host sends the
first 0x7F at. AN3155 defines the protocol: a command is its code and
the code's complement; every answer starts with 0x79 (accepted) or
0x1F (refused). The script prints every byte it sends and receives,
then resets the board, which boots from main flash again.
"""
import os
import sys
import time

import serial

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import board  # noqa: E402

ELF = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..',
                   'code', 'ch02', 'rombl', 'build', 'rombl.elf')
ACK, NACK = 0x79, 0x1F


def hexs(b):
    return ' '.join('%02x' % x for x in b)


class Rom:
    def __init__(self, ser):
        self.ser = ser

    def send(self, data, what):
        print('  > %-24s %s' % (what, hexs(data)))
        self.ser.write(bytes(data))

    def recv(self, n, what):
        got = self.ser.read(n)
        print('  < %-24s %s' % (what, hexs(got)))
        if len(got) != n:
            raise RuntimeError('timeout: %d of %d bytes' % (len(got), n))
        return got

    def ack(self, what='answer'):
        b = self.recv(1, what)[0]
        if b != ACK:
            raise RuntimeError('expected 0x79, got 0x%02x' % b)

    def command(self, code, name):
        self.send([code, code ^ 0xFF], name)
        self.ack()

    @staticmethod
    def with_xor(data):
        x = 0
        for b in data:
            x ^= b
        return list(data) + [x]


def main():
    board.flash(ELF)
    with serial.Serial(board.port(), 115200, timeout=1) as ser:
        time.sleep(0.3)
        ser.reset_input_buffer()
        ser.write(b'b')
        print(ser.readline().decode(errors='replace').strip())
        ser.parity = serial.PARITY_EVEN
        time.sleep(0.05)
        ser.reset_input_buffer()
        rom = Rom(ser)
        print('synchronise:')
        for _ in range(10):
            rom.send([0x7F], 'sync')
            if ser.read(1) == bytes([ACK]):
                print('  < %-24s 79' % 'answer')
                break
        else:
            raise RuntimeError('no answer to 0x7F')
        print('Get:')
        rom.command(0x00, 'Get')
        n = rom.recv(1, 'byte count - 1')[0]
        body = rom.recv(n + 1, 'version, commands')
        rom.ack()
        print('    protocol version %d.%d, %d commands' %
              (body[0] >> 4, body[0] & 15, n))
        print('Get ID:')
        rom.command(0x02, 'Get ID')
        n = rom.recv(1, 'byte count - 1')[0]
        pid = rom.recv(n + 1, 'product ID')
        rom.ack()
        print('    product ID 0x%04x' % int.from_bytes(pid, 'big'))
        print('Read Memory, 1 byte at 0x1FFF6FFE:')
        rom.command(0x11, 'Read Memory')
        rom.send(Rom.with_xor((0x1FFF6FFE).to_bytes(4, 'big')),
                 'address, XOR')
        rom.ack()
        rom.send([0x00, 0xFF], 'byte count - 1, ~')
        rom.ack()
        bl = rom.recv(1, 'data')[0]
        print('    bootloader ID 0x%02x' % bl)
        # Leave the ROM with a reset: the chip boots from main flash
        # again (its option bytes say so) and the program starts over.
        ser.parity = serial.PARITY_NONE
        board.openocd('reset_config srst_only srst_nogate',
                      'init', 'reset run', 'shutdown')
        print('after a reset:')
        for _ in range(2):
            line = ser.readline().decode(errors='replace').strip()
            if line:
                print('    ' + line)

if __name__ == '__main__':
    main()
