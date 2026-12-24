#!/bin/sh
# Never waits for ever: the virtual phone may go away
mkdir -p out
P=io.github.ayoubfez9.alize
a() { timeout 40 adb "$@"; }
a root; sleep 6; timeout 60 adb wait-for-device
timeout 300 adb install -g app.apk 2>&1 | tail -1
a logcat -c
adb logcat > out/log.txt 2>/dev/null &
a shell am start -n $P/org.citra.citra_emu.bank.BankActivity | tail -3
for i in 1 2 3; do sleep 10; a exec-out screencap -p > out/$i.png; a shell 'ps -A | grep alize'; done
a shell input keyevent 4; sleep 3
a shell ls -la /data/data/$P/files/alize-bank
a exec-out screencap -p > out/4.png
kill %1 2>/dev/null
exit 0
