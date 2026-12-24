#!/bin/sh
# Runs the tests of $1 on the phone or emulator that adb sees.
set -e
F=$(ls "$1" | grep -E '^Tests(\.dll|\.so)?$' | head -1)
adb push "$1/$F" /data/local/tmp/alize-tests > /dev/null
adb shell chmod 755 /data/local/tmp/alize-tests
adb shell '/data/local/tmp/alize-tests; echo "exit $?"' | tee /tmp/android.txt
grep -q 'exit 0' /tmp/android.txt
