#!/bin/sh
mkdir -p out
P=io.github.ayoubfez9.alize
set -x
timeout 30 adb root; sleep 6; timeout 60 adb wait-for-device
timeout 20 adb shell id
timeout 30 adb shell getprop ro.product.cpu.abilist
timeout 200 adb install -g app.apk 2>&1 | tail -2
timeout 30 adb shell settings put system user_rotation 0
timeout 30 adb logcat -c
timeout 60 adb shell am start -n $P/org.citra.citra_emu.bank.BankActivity 2>&1 | tail -5
sleep 25; timeout 30 adb exec-out screencap -p > out/1.png
timeout 30 adb shell input keyevent 4; sleep 3; timeout 30 adb exec-out screencap -p > out/2.png
timeout 30 adb shell 'ps -A | grep alize'
timeout 30 adb shell run-as $P ls 2>/dev/null
timeout 30 adb shell ls -la /data/data/$P/files/alize-bank
timeout 30 adb logcat -d > out/log.txt
grep -E "FATAL|AndroidRuntime|alizebank|F DEBUG|Fatal signal" out/log.txt | head -40
