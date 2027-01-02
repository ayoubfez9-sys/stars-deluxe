#!/bin/sh
# The library finds our DS test program and its save, and it is played: stylus, save, menu, quick save, turned phone.
mkdir -p out after
P=io.github.ayoubfez9.alize
ZERO=00000000000000000000000000000000
TREE=content://com.android.externalstorage.documents/tree/primary%3AAlize
a() { timeout 60 adb "$@"; }
see() { a shell log -t SEE "$1"; a exec-out screencap -p > "out/$1.png"; }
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
a push scenes.nds "/sdcard/Alize/roms/Scenes.nds"
grep -q 3ds .github/ds/only 2>/dev/null && a push sleeper.elf "/sdcard/Alize/roms/Dormeur.elf"
a shell "echo not a game > '/sdcard/Alize/roms/Faux.nds'"
cat > prefs.xml <<X
<?xml version='1.0' encoding='utf-8' standalone='yes' ?>
<map><string name="CITRA_DIRECTORY">$TREE</string><string name="game_path">$TREE</string><boolean name="FirstApplicationLaunch" value="false" /></map>
X
a push prefs.xml /data/local/tmp/prefs.xml > /dev/null
# The virtual phone's graphics are drawn by its processor: HD 3D is slow there, so it is tried apart
ds() { # detail, steady
  echo "<?xml version='1.0' encoding='utf-8' standalone='yes' ?><map><int name=\"detail\" value=\"$1\" /><boolean name=\"steady\" value=\"$2\" /></map>" > ds.xml
  a push ds.xml /data/local/tmp/ds.xml > /dev/null
  a shell "cp /data/local/tmp/ds.xml /data/data/$P/shared_prefs/alize-ds.xml; chown \$(stat -c %u:%g /data/data/$P) /data/data/$P/shared_prefs/alize-ds.xml; restorecon -R /data/data/$P/shared_prefs"
}
a shell "mkdir -p /data/data/$P/shared_prefs; cp /data/local/tmp/prefs.xml /data/data/$P/shared_prefs/${P}_preferences.xml; chown -R \$(stat -c %u:%g /data/data/$P) /data/data/$P/shared_prefs; restorecon -R /data/data/$P"
ds 0 true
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
key() { for k in "$@"; do a shell input keyevent $k; sleep 0.5; done; } # 19-22 the cross, 96 A, 97 B, 108 START
state() { a shell "ls -la '/sdcard/Alize/ds/Essai DS/save' '/sdcard/Alize/ds/Essai DS/states'" | grep Essai\\\|quick; }
if grep -q 3ds .github/ds/only 2>/dev/null; then # the page for 3DS games, with a program that only sleeps
  a shell settings put global animator_duration_scale 1; a shell settings put global transition_animation_scale 1
  find_ "Dormeur" || find_ "Dormeur"; a shell screenrecord --size 540x1200 --time-limit 40 /sdcard/3ds.mp4 & sleep 1.5
  a shell log -t SEE "tap"; tap $x $y; wait $!; sleep 1; a pull /sdcard/3ds.mp4 3ds.mp4; see "3ds-1"
  ffmpeg -v error -i 3ds.mp4 -vf "fps=4,scale=180:-1,tile=14x10" -frames:v 1 "out/film-3ds.png"
  echo "still there: $(a shell pidof $P)"; a shell dumpsys activity activities | grep -m3 "ResumedActivity"
  a shell input keyevent 4; sleep 4; see "3ds-2"; sleep 20; see "3ds-3"; a shell input keyevent 3; sleep 5; a shell am start -n $M | tail -1; sleep 6; see "3ds-4"
  echo "still there: $(a shell pidof $P)"; a shell "rm /sdcard/Alize/roms/Dormeur.elf"
fi
if grep -q dive .github/ds/only 2>/dev/null; then # only the way into a game, twice: cold, then warm
  a shell settings put global animator_duration_scale 1; a shell settings put global transition_animation_scale 1
  for t in cold warm again; do
    a shell am force-stop $P; sleep 1; a shell am start -n $M | tail -1; sleep 20; [ $t = cold ] && find_ "Scènes" # later the top of the page names it too
    a shell screenrecord --size 540x1200 --time-limit 14 /sdcard/$t.mp4 & sleep 1.5
    R=$!; a shell log -t SEE "tap $t"; tap $x $y
    if [ $t = again ]; then sleep 4; a shell log -t SEE "another language"; a shell cmd locale set-app-locales $P --user 0 --locales en-US; fi # the page is made anew on the way
    wait $R; sleep 1; a pull /sdcard/$t.mp4 $t.mp4; see "after-$t"
    ffmpeg -v error -i $t.mp4 -vf "fps=10,scale=180:-1,tile=14x10" -frames:v 1 "out/film-$t.png"
  done
  exit 0
fi
find_ "Programme d" && a shell input swipe $x $y $x $y 2500; sleep 4; see 1-sheet; a shell input keyevent 4; sleep 3
find_ "Programme d" && tap $x $y; sleep 12; see 2-upright
tap 400 1000; sleep 1; hold 700 1400 500; sleep 1; see 3-stylus; state
hold 629 2350 1500; sleep 6; state
hold 961 2086 2500 & sleep 1; see 4-pressed; wait $!
tap 421 1809; sleep 3; see 5-menu
key 20 20 20 96; sleep 8; see 6-quick; state
key 97; sleep 2; tap 250 1600; sleep 1; see 7-after
tap 421 1809; sleep 3; key 20 20 20 20 96; sleep 3; see 8-ask; find_ "android:id/button1" && tap $x $y; sleep 8; see 9-back
a shell settings put system user_rotation 1; sleep 6; see A-lying
tap 335 207; sleep 2; tap 1200 500; sleep 1; see B-swapped
tap 455 207; sleep 2; see C-fast; tap 455 207
tap 213 207; sleep 3; see D-menu; key 20 20 20 96 96; see E-modes; key 97; sleep 2; see F-one
a shell input keyevent 3; sleep 3; a shell am start -n $M | tail -1; sleep 5; see G-back
a shell input keyevent 4; sleep 3; key 20 20 20 20 20 20 20 20 96; sleep 5; see H-library
a shell settings put system user_rotation 0; sleep 4; see I-library
echo "still there: $(a shell pidof $P:ds)"
find_ "Programme d" && tap $x $y; sleep 10; see J-again
a shell am force-stop $P; sleep 2; ds 2 false; a shell am start -n $M | tail -1; sleep 20
# The 3D, finer and finer, and the codes
a shell settings put global animator_duration_scale 1; a shell settings put global transition_animation_scale 1; a shell am force-stop $P; sleep 1; a shell am start -n $M | tail -1; sleep 20
find_ "Scènes" && tap $x $y; for i in 1 2 3 4 5 6 7 8 9; do see Ka$i; done; sleep 30; see K-scene
tap 421 1809; sleep 3; key 20 20 20 20 20 20 20 96; see L-detail; key 97; sleep 20; see M-finer
key 96; sleep 15; see N-outlines; for i in 1 2 3 4 5; do key 96; sleep 6; done; sleep 8; see O-letters
tap 421 1809; sleep 3; key 20 20 20 20 20 20 20 20 20 96; sleep 3; see P-codes
find_ "Argent au max" && tap $x $y; sleep 2; find_ "×2" && tap $x $y; sleep 1; find_ "×4" && tap $x $y; sleep 2; see Q-ticked
find_ "Ajouter" && tap $x $y; sleep 3; see R-own; a shell input keyevent 4; sleep 2; a shell input keyevent 4; sleep 2; see S-menu
a shell input keyevent 4; sleep 2; a shell settings put system user_rotation 1; sleep 6; see T-lying; sleep 8
tap 213 207; sleep 3; see U-menu; key 97; sleep 1; a shell input keyevent 3; sleep 3; a shell am force-stop $P; sleep 1; ds 8 true; a shell am start -n $M | tail -1; sleep 20; find_ "Scènes" && tap $x $y; sleep 75; see V-lowered; a shell settings put system user_rotation 0; sleep 2
a shell "cat /sdcard/Alize/ds/Scenes/codes.txt"
a pull "/sdcard/Alize/ds/Essai DS/save/Essai DS.sav" after/e.sav; a shell "find /sdcard/Alize/alize-backups | head; cat /data/data/$P/files/alize-ds-time/*"
exit 0
