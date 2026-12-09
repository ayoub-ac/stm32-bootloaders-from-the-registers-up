#!/usr/bin/env python3
"""check_width.py - every line of the book's code fits a printed
listing: at most 70 columns (CONVENTIONS.md §3).

    python3 tools/check_width.py
"""
import glob
import os
import sys

BOOK = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
LIMIT = 70

bad = 0
for pattern in ('code/**/*.c', 'code/**/*.h', 'code/**/*.def',
                'code/**/*.ld', 'code/**/Makefile', 'code/**/*.mk'):
    for path in glob.glob(os.path.join(BOOK, pattern), recursive=True):
        if os.sep + 'build' + os.sep in path:
            continue
        with open(path, encoding='utf-8') as f:
            for n, line in enumerate(f, 1):
                width = len(line.rstrip('\n').expandtabs(8))
                if width > LIMIT:
                    bad += 1
                    print('%s:%d: %d columns' % (
                        os.path.relpath(path, BOOK), n, width))
print('check_width: %s' % ('ok' if not bad else '%d long lines' % bad))
sys.exit(1 if bad else 0)
