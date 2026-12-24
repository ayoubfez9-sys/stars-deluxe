#!/bin/sh
# Never waits for ever: the virtual phone may go away
mkdir -p out after
P=io.github.ayoubfez9.alize
ZERO=00000000000000000000000000000000
TITLES="/sdcard/Alize/sdmc/Nintendo 3DS/$ZERO/$ZERO/title/00040000"
TREE=content://com.android.externalstorage.documents/tree/primary%3AAlize
a() { timeout 60 adb "$@"; }
see() { a exec-out screencap -p > "out/$1.png"; }
press() { # the button of a dialog, by its number
  a shell uiautomator dump /sdcard/ui.xml > /dev/null
  a shell cat /sdcard/ui.xml | tr '>' '\n' | grep "android:id/button$1" | sed 's/.*bounds="\[\([0-9]*\),\([0-9]*\)\]\[\([0-9]*\),\([0-9]*\)\]".*/\1 \2 \3 \4/' > /tmp/b
  read x y X Y < /tmp/b || { echo "no button $1"; return; }
  a shell input tap $(((x + X) / 2)) $(((y + Y) / 2))
}
a root; sleep 6; timeout 60 adb wait-for-device
a shell settings put global hide_error_dialogs 1
a shell settings put secure immersive_mode_confirmations confirmed
timeout 300 adb install -g app.apk 2>&1 | tail -1
for s in "as 0011c500" "us 001b5000"; do
  set -- $s
  a shell "mkdir -p '$TITLES/$2/data/00000001'"
  a push "saves/$1" "$TITLES/$2/data/00000001/main" > /dev/null
done
cat > prefs.xml <<X
<?xml version='1.0' encoding='utf-8' standalone='yes' ?>
<map><string name="CITRA_DIRECTORY">$TREE</string></map>
X
a push prefs.xml /data/local/tmp/prefs.xml > /dev/null
a shell "mkdir -p /data/data/$P/shared_prefs; cp /data/local/tmp/prefs.xml /data/data/$P/shared_prefs/${P}_preferences.xml; chown -R \$(stat -c %u:%g /data/data/$P) /data/data/$P/shared_prefs; restorecon -R /data/data/$P"
a logcat -c
adb logcat > out/log.txt 2>/dev/null &
# The folder is lent to the app as its own choice in the system's picker would
a shell am start -n $P/org.citra.citra_emu.bank.BankActivity -d "$TREE" --grant-read-uri-permission --grant-write-uri-permission \
  --grant-prefix-uri-permission --grant-persistable-uri-permission | tail -3
sleep 25; see 1; a shell cat /data/data/$P/shared_prefs/${P}_preferences.xml; a shell dumpsys activity permissions | grep -A6 $P | head -20; press 1; sleep 2
a shell input tap 135 455; sleep 2; see 2       # the first of the box
a shell input tap 855 2310; sleep 3; see 3      # to the bank
a shell input tap 747 189; sleep 3; see 4       # save
press 1; sleep 10; see 5
a shell input tap 135 1445; sleep 2             # the first of the bank
a shell input tap 135 1445; sleep 4; see 6      # its page
a shell ls -la /data/data/$P/files/alize-bank /data/data/$P/files/alize-bank/copies
a pull "$TITLES/0011c500/data/00000001/main" after/as > /dev/null
a pull "$TITLES/001b5000/data/00000001/main" after/us > /dev/null
kill %1 2>/dev/null
exit 0
