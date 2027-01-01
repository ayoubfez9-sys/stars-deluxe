#!/bin/sh
# The console on this computer, with the small program of tests/rom: draws with the stylus, saves, closes,
# opens again and finds the drawing; the sound keeps up; a state comes back as it was.
set -e
cd "$(dirname "$0")/.."
cmake -S . -B out/here -DCMAKE_BUILD_TYPE=Release > /dev/null
cmake --build out/here --target ds_test -j"$(nproc)" > out/here.log 2>&1 || { tail -40 out/here.log; exit 1; }
T=out/try; rm -rf $T; mkdir -p $T
python3 tests/rom/build.py $T/essai.nds
out/here/ds_test $T/essai.nds $T/e.sav $T/a wempty t100,40 f6 t140,80 f6 t f4 wdrawn s$T/a.state b1 f8 wblown b0 k8 f6 k0 f6 x1:3 x3:2 2> /dev/null | tee $T/log
out/here/ds_test $T/essai.nds $T/e.sav $T/b wagain t20,150 t f4 wshort t k1 f30 l$T/a.state f1 wstate r f60 wreset 2> /dev/null | tee -a $T/log
python3 - $T <<'P'
import re, sys
T = sys.argv[1]
def pic(n):
    b = open(f'{T}/{n}.ppm', 'rb').read()[-256 * 384 * 3:]
    return lambda x, y: tuple(b[(y * 256 + x) * 3:][:3])
def dot(n, x, y): r, g, b = pic(n)(x, 192 + y); return r > 200 and g > 200 and b < 60
def ok(what, v):
    print('ok ' if v else 'NOT', what)
    if not v: sys.exit(1)
ok('an empty board', not dot('a-empty', 101, 41))
ok('the stylus draws', dot('a-drawn', 101, 41) and dot('a-drawn', 141, 81))
ok('the triangle turns', any(pic('a-empty')(x, 90) != pic('a-drawn')(x, 90) for x in range(256)))
ok('breath is heard', pic('a-blown')(1, 194)[0] > 200 and pic('a-blown')(1, 194)[1] < 60)
ok('the save is there again', dot('b-again', 101, 41) and dot('b-again', 141, 81))
ok('a touch too short to be seen is seen', dot('b-short', 21, 149))
ok('a state comes back', dot('b-state', 141, 81))
ok('with the save of its time, seen after a reset', not dot('b-reset', 141, 81) and pic('b-reset')(100, 290)[2] > 60)
log = open(T + '/log').read()
ok('states', 'state saved 1' in log and 'state loaded 1' in log)
runs = [tuple(map(float, m)) for m in re.findall(r'x(\d+): ([\d.]+) pictures.*ahead (\d+) to (\d+), short (\d+) of.*loudest (\d+)', log)]
ok('the pace', len(runs) == 2 and all(abs(r[1] - 59.83 * r[0]) < 3 * r[0] for r in runs))
ok('the sound', all(r[5] > 300 and r[4] <= 2 for r in runs))
P
