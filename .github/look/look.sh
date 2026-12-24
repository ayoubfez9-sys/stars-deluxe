#!/bin/sh
P=io.github.ayoubfez9.alize
a() { timeout 120 adb "$@"; }
a root; sleep 5; timeout 60 adb wait-for-device
timeout 300 adb install -g app.apk 2>&1 | tail -1
a shell mkdir -p /data/local/tmp/look
a push look.zip /data/local/tmp/look.zip
a shell "CLASSPATH=/data/local/tmp/look.zip app_process /data/local/tmp Look"
a pull /data/local/tmp/look out
a logcat -d > log.txt
exit 0
