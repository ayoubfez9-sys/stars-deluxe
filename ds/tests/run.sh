#!/bin/sh
# The console on this computer, with the small program of tests/rom: draws with the stylus, saves, closes,
# opens again and finds the drawing; the sound keeps up; a state comes back as it was. Then tests/rom/scenes.c,
# drawn by melonDS and by our own 3D: as large, the two must agree.
set -e
cd "$(dirname "$0")/.."
cmake -S . -B out/here -DCMAKE_BUILD_TYPE=Release > /dev/null
cmake --build out/here --target ds_test -j"$(nproc)" > out/here.log 2>&1 || { tail -40 out/here.log; exit 1; }
T=out/try; rm -rf $T; mkdir -p $T
python3 tests/rom/build.py $T/essai.nds
out/here/ds_test $T/essai.nds $T/e.sav $T/a wempty t100,40 f6 t140,80 f6 t f4 wdrawn s$T/a.state b1 f8 wblown b0 k8 f6 k0 f6 x1:3 x3:2 2> /dev/null | tee $T/log
out/here/ds_test $T/essai.nds $T/e.sav $T/b wagain t20,150 t f4 wshort t k1 f30 l$T/a.state f1 wstate r f60 wreset c94000130FCFF0000023000000098967FD200000000000000 f5 wbefore k300 f5 k0 f5 wcode 2> /dev/null | tee -a $T/log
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
ok('a code waits for its buttons, then works', pic('b-before')(1, 194) [0] > 200 and pic('b-code')(1, 194)[1] > 200 and pic('b-code')(1, 194)[0] < 60)
log = open(T + '/log').read()
ok('states', 'state saved 1' in log and 'state loaded 1' in log)
runs = [tuple(map(float, m)) for m in re.findall(r'x(\d+): ([\d.]+) pictures.*ahead (\d+) to (\d+), short (\d+) of.*loudest (\d+)', log)]
ok('the pace', len(runs) == 2 and all(abs(r[1] - 59.83 * r[0]) < 3 * r[0] for r in runs))
ok('the sound', all(r[5] > 300 and r[4] <= 2 for r in runs))
P
python3 tests/rom/build.py $T/scenes.nds ZALS scenes.c
SOFT= CARD= FINE=
for i in 0 1 2 3 4 5 6 7 8 9 10; do SOFT="$SOFT f4 w$i k1 f4 k0"; CARD="$CARD f4 G$i k1 f4 k0"; FINE="$FINE f2 G$i k1 f2 k0"; done
out/here/ds_test $T/scenes.nds $T/s.sav $T/soft $SOFT > /dev/null 2>&1
out/here/ds_test $T/scenes.nds $T/s.sav $T/card g1,0 $CARD 2> $T/card.log > /dev/null
out/here/ds_test $T/scenes.nds $T/s.sav $T/fine g3,1 $FINE g0,0 f2 wback g2,1 f2 Gagain s$T/s.state l$T/s.state r f20 Gafter 2> $T/fine.log > /dev/null
python3 - $T <<'P'
import sys
T = sys.argv[1]
def pic(n):
    b = open(f'{T}/{n}.ppm', 'rb').read()
    w, h = map(int, b.split(b'\n')[1].split())
    return w, h, b[-w * h * 3:]
def ok(what, v):
    print('ok ' if v else 'NOT', what)
    if not v: sys.exit(1)
for i in range(11):
    _, _, a = pic(f'soft-{i}'); w, h, b = pic(f'card-{i}'); wf, hf, c = pic(f'fine-{i}')
    # By squares of 16 x 16: edges may fall one pixel aside, and the grain of a texture with them
    def mean(x, y, k): return sum(b[((y + j) * w + x + i) * 3 + k] - a[((y + j) * w + x + i) * 3 + k] for j in range(16) for i in range(16)) / 256
    off = sum(max(abs(mean(x, y, k)) for k in range(3)) > 14 for y in range(0, 192, 16) for x in range(0, 256, 16))
    same = sum(max(abs(a[(y * w + x) * 3 + k] - c[((y * 3 + 1) * wf + x * 3 + 1) * 3 + k]) for k in range(3)) < 40 for y in range(0, 192, 2) for x in range(0, w, 2))
    ok(f'scene {i}: {off} squares of 192 unlike, three times finer {100 * same // (96 * 128)} % alike', w == 256 and wf == 768 and off < 10 and same > 0.82 * 96 * 128)
ok('back to the plain picture, and again', pic('fine-back')[0] == 256 and pic('fine-again')[0] == 512 and pic('fine-after')[0] == 512)
P
