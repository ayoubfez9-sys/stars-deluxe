#!/bin/sh
# The library finds our DS test program and its save, and it is played: stylus, save, menu, quick save, turned phone.
mkdir -p out after
P=io.github.ayoubfez9.alize
ZERO=00000000000000000000000000000000
TREE=content://com.android.externalstorage.documents/tree/primary%3AAlize
a() { timeout 60 adb "$@"; }
see() { a exec-out screencap -p > "out/$1.png"; }
find_() { # the middle of what says $1
  a shell uiautomator dump /sdcard/ui.xml > /dev/null
  a shell cat /sdcard/ui.xml | tr '>' '\n' | grep "$1" | head -1 | sed 's/.*bounds="\[\([0-9]*\),\([0-9]*\)\]\[\([0-9]*\),\([0-9]*\)\]".*/\1 \2 \3 \4/' > /tmp/b
  read x y X Y < /tmp/b || { echo "nothing says $1"; return 1; }
  echo "$1 at $x $y $X $Y"; x=$(((x + X) / 2)); y=$(((y + Y) / 2))
}
tap() { a shell input tap "$1" "$2"; }
hold() { a shell input swipe "$1" "$2" "$1" "$2" "${3:-400}"; }
a root; sleep 6; timeout 60 adb wait-for-device
a shell settings put global hide_error_dialogs 1
a shell settings put secure immersive_mode_confirmations confirmed
a shell settings put system accelerometer_rotation 0
timeout 300 adb install -g app.apk 2>&1 | tail -1
a shell "mkdir -p /sdcard/Alize/roms /sdcard/Alize/config /sdcard/Alize/nand/data/$ZERO/sysdata/00010017/00000000; echo '[Core]' > /sdcard/Alize/config/config.ini"
a push essai.nds "/sdcard/Alize/roms/Essai DS.nds"; a push essai.sav "/sdcard/Alize/roms/Essai DS.sav"
a shell "echo not a game > '/sdcard/Alize/roms/Faux.nds'"
cat > prefs.xml <<X
<?xml version='1.0' encoding='utf-8' standalone='yes' ?>
<map><string name="CITRA_DIRECTORY">$TREE</string><string name="game_path">$TREE</string><boolean name="FirstApplicationLaunch" value="false" /></map>
X
a push prefs.xml /data/local/tmp/prefs.xml > /dev/null
a shell "mkdir -p /data/data/$P/shared_prefs; cp /data/local/tmp/prefs.xml /data/data/$P/shared_prefs/${P}_preferences.xml; chown -R \$(stat -c %u:%g /data/data/$P) /data/data/$P/shared_prefs; restorecon -R /data/data/$P"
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
a shell appops set --uid $P MANAGE_EXTERNAL_STORAGE allow
a shell cmd locale set-app-locales $P --user 0 --locales fr-FR; a logcat -c
adb logcat > out/log.txt 2>/dev/null &
M=$P/org.citra.citra_emu.ui.main.MainActivity
a shell am start -n $M | tail -1; sleep 30; a shell am start -n $M | tail -1; sleep 15; see 0-library
find_ "Programme d" && a shell input swipe $x $y $x $y 900 && sleep 4 && see 1-sheet && a shell input keyevent 4 && sleep 2
find_ "Programme d" && tap $x $y; sleep 12; see 2-upright
echo "process: $(a shell pidof $P:ds)"; a shell dumpsys gfxinfo $P 2>/dev/null | head -3
tap 400 1000; tap 700 1200; sleep 1; see 3-stylus
. .github/ds/places.sh
hold $START; sleep 3; a shell "ls -la '/sdcard/Alize/ds/Essai DS/save'"
hold $A_ 1500 & sleep 1; see 4-pressed; wait $!
tap $MENU; sleep 2; see 5-menu
find_ "menu du jeu DS" ; tap $QUICK; sleep 8; see 6-quick; a shell "ls -la '/sdcard/Alize/ds/Essai DS/states'"
a shell input keyevent 4; sleep 3
a shell settings put system user_rotation 1; sleep 5; see 7-lying
tap $SWAP_L; sleep 2; see 8-swapped; tap 1200 500; sleep 1; see 9-stylus
tap $MENU_L; sleep 2; see 10-menu; a shell input keyevent 4; sleep 1
a shell input keyevent 3; sleep 3; a shell am start -n $M | tail -1; sleep 4; see 11-back
a shell input keyevent 4; sleep 2; tap $LEAVE_L; sleep 4; see 12-library
a shell settings put system user_rotation 0; sleep 3
find_ "Programme d" && tap $x $y; sleep 8; see 13-again
a pull "/sdcard/Alize/ds/Essai DS/save/Essai DS.sav" after/e.sav; a shell "find /sdcard/Alize/alize-backups /sdcard/Alize/ds | head -20"
exit 0
