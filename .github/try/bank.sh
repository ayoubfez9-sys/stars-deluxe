#!/bin/sh
mkdir -p out
P=io.github.ayoubfez9.alize
adb root; sleep 4; adb wait-for-device
adb shell getprop ro.product.cpu.abilist
adb install -g app.apk 2>&1 | tail -2
adb shell settings put system user_rotation 0
adb logcat -c
adb shell am start -W -n $P/org.citra.citra_emu.bank.BankActivity 2>&1 | tail -5
sleep 25; adb exec-out screencap -p > out/1.png
adb shell input keyevent 4; sleep 3; adb exec-out screencap -p > out/2.png
adb shell 'ps -A | grep alize'
adb shell run-as $P ls 2>/dev/null
adb shell ls -la /data/data/$P/files/alize-bank
adb logcat -d > out/log.txt
grep -E "FATAL|AndroidRuntime|alizebank|F DEBUG|Fatal signal" out/log.txt | head -40
