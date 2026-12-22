#!/usr/bin/env python3
"""Cuts lines out of a source that needs the console, so a host test runs the shipped lines.

  cut.py <file> <first line regex> <end regex> [n]

Prints from the first line matching <first> up to, not including, the n-th later line matching
<end> (default 1)."""
import re
import sys

path, first, end = sys.argv[1:4]
n = int(sys.argv[4]) if len(sys.argv) > 4 else 1
lines = open(path, encoding='latin-1').read().split('\n')
start = next((i for i, l in enumerate(lines) if re.search(first, l)), None)
if start is None:
    sys.exit('cut.py: %s: no line matches %s' % (path, first))
for i in range(start + 1, len(lines)):
    if re.search(end, lines[i]):
        n -= 1
        if n == 0:
            sys.stdout.buffer.write(('\n'.join(lines[start:i]) + '\n').encode('latin-1'))
            sys.exit(0)
sys.exit('cut.py: %s: no end %s' % (path, end))
