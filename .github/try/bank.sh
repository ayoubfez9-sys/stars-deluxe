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
a shell "mkdir -p /sdcard/Alize/roms /sdcard/Alize/config /sdcard/Alize/nand/data/$ZERO/sysdata/00010017/00000000; echo '[Core]' > /sdcard/Alize/config/config.ini"
for g in us um; do a push $g.cxi /sdcard/Alize/roms/$g.cxi; done
cat > prefs.xml <<X
<?xml version='1.0' encoding='utf-8' standalone='yes' ?>
<map><string name="CITRA_DIRECTORY">$TREE</string><string name="game_path">$TREE</string><boolean name="FirstApplicationLaunch" value="false" /></map>
X
a push prefs.xml /data/local/tmp/prefs.xml > /dev/null
a shell "mkdir -p /data/data/$P/shared_prefs; cp /data/local/tmp/prefs.xml /data/data/$P/shared_prefs/${P}_preferences.xml; chown -R \$(stat -c %u:%g /data/data/$P) /data/data/$P/shared_prefs; restorecon -R /data/data/$P"
# This virtual phone remembers the folder as chosen for the app, as the system's picker would have it
cat > grants.xml <<X
<?xml version='1.0' encoding='utf-8' standalone='yes' ?>
<uri-grants>
<uri-grant sourceUserId="0" targetUserId="0" sourcePkg="com.android.externalstorage" targetPkg="$P" uri="$TREE" prefix="true" modeFlags="3" createdTime="$(date +%s)000" />
</uri-grants>
X
a shell stop; sleep 3
a push grants.xml /data/system/urigrants.xml > /dev/null
a shell "chown system:system /data/system/urigrants.xml; chmod 600 /data/system/urigrants.xml; restorecon /data/system/urigrants.xml; setprop sys.boot_completed 0"
a shell start
for i in $(seq 1 40); do sleep 3; [ "$(a shell getprop sys.boot_completed | tr -d '\r')" = 1 ] && break; done
sleep 15; a shell input keyevent 82
a shell appops set --uid $P MANAGE_EXTERNAL_STORAGE allow   # asked for in the app's first steps
a shell cmd locale set-app-locales $P --user 0 --locales fr-FR; a logcat -c
adb logcat > out/log.txt 2>/dev/null &
a shell am start -n $P/org.citra.citra_emu.ui.main.MainActivity | tail -1
sleep 30; see 0; a shell am start -n $P/org.citra.citra_emu.ui.main.MainActivity | tail -1; sleep 25; a shell find /sdcard/Alize -maxdepth 8 | head -40; a shell ls -la /data/data/$P/files/alize-icons; a shell cat /data/data/$P/files/alize-icons/why.txt
# Ultra Moon is in the library and has no save
a shell am start -n $P/org.citra.citra_emu.bank.BankActivity --ela installed 1125899908632576,1125899908632832 | tail -1
sleep 20; see 1
a shell input tap 768 288; sleep 3              # Alpha Sapphire
a shell input tap 135 529; sleep 2
a shell input tap 855 2310; sleep 3; see 2      # to the bank
a shell input tap 985 288; sleep 7; see 3       # the planet
a shell input swipe 540 1900 540 700 300; sleep 3; see 4
a shell input swipe 540 700 540 2200 100; sleep 3
a shell input tap 128 519; sleep 3; see 5       # the first kind
a shell input tap 128 519; sleep 9; see 6       # one of them, from the internet
a shell input tap 540 636; sleep 3; see 7       # into the bank
a shell input tap 540 285; sleep 3; see 8       # the events
a shell input tap 128 519; sleep 6; see 9
a shell input tap 540 636; sleep 3
a shell input tap 893 285; sleep 3; see 10      # made
a shell input tap 330 519; sleep 4; see 11
a shell input tap 860 1560; sleep 5; see 12
a shell input keyevent 4; sleep 1; a shell input keyevent 4; sleep 2; see 13
a shell input tap 747 189; sleep 3              # save
a shell input tap 840 1392; sleep 12; see 14
a shell settings put system accelerometer_rotation 0; a shell settings put system user_rotation 1; sleep 8; see 15
a shell input tap 1690 124; sleep 5; see 16
a shell ls -la /data/data/$P/files/alize-bank /data/data/$P/files/alize-bank/copies
a pull "$TITLES/0011c500/data/00000001/main" after/as > /dev/null
a pull "$TITLES/001b5000/data/00000001/main" after/us > /dev/null
a pull /data/data/$P/files/alize-bank/bank.dat after/bank > /dev/null
kill %1 2>/dev/null
exit 0
