"""Two virtual phones: one creates a room, the other finds it and joins. The second is an Android 17 when there is one,
which has to be asked for the local network. They see each other through the machine that runs them."""
import os, re, subprocess, sys, time
P = 'io.github.ayoubfez9.alize'
A, B = 'emulator-5554', 'emulator-5556'
os.makedirs('out', exist_ok=True)

def sh(cmd, t=90):
    try:
        return subprocess.run(cmd, shell=isinstance(cmd, str), capture_output=True, timeout=t, text=True, errors='replace').stdout
    except subprocess.TimeoutExpired:
        return ''

def adb(s, *a, t=90): return sh(['adb', '-s', s, *a], t)
def see(s, n): open(f'out/{n}.png', 'wb').write(subprocess.run(['adb', '-s', s, 'exec-out', 'screencap', '-p'], capture_output=True, timeout=60).stdout)

def nodes(s):
    adb(s, 'shell', 'uiautomator dump /sdcard/ui.xml')
    x = adb(s, 'shell', 'cat /sdcard/ui.xml')
    return [(m[1], m[2], m[3], [int(v) for v in re.findall(r'\d+', m[4])]) for m in re.finditer(r'text="([^"]*)" resource-id="([^"]*)".*?content-desc="([^"]*)".*?bounds="([^"]*)"', x)]

def tap(s, *words, tries=6):
    for _ in range(tries):
        for w in words:
            for text, rid, desc, b in nodes(s):
                if w == text or w == desc or rid.endswith('/' + w):
                    adb(s, 'shell', f'input tap {(b[0]+b[2])//2} {(b[1]+b[3])//2}')
                    print('tapped', s, w, flush=True)
                    return True
        time.sleep(2)
    print('NOT FOUND', s, words, [n[0] for n in nodes(s) if n[0]][:40], flush=True)
    return False

def boot(s, m=100):
    for _ in range(m):
        if adb(s, 'shell', 'getprop sys.boot_completed', t=10).strip() == '1': return True
        time.sleep(4)
    return False

def second():
    root = os.environ.get('ANDROID_HOME') or os.environ['ANDROID_SDK_ROOT']
    tool = sh(f'ls -d {root}/cmdline-tools/*/bin | tail -1').strip()
    listed = sh(f'{tool}/sdkmanager --list 2>/dev/null', 200)
    new = [l.split('|')[0].strip() for l in listed.splitlines() if re.search(r'system-images;android-37[^;]*;google_apis[^;]*;x86_64', l)]
    print('Android 17 images', new, flush=True)
    for image in sorted(new, key=lambda n: ('ps16k' in n, 'playstore' in n, n))[:1] + ['system-images;android-34;google_apis;x86_64']:
        sh(f'yes | {tool}/sdkmanager "{image}" "emulator"', 600)
        sh(f'echo no | {tool}/avdmanager create avd -f -n second -k "{image}" -d pixel_6', 120)
        p = subprocess.Popen([f'{root}/emulator/emulator', '-avd', 'second', '-port', '5556', '-no-window', '-gpu', 'guest', '-no-snapshot', '-noaudio', '-no-boot-anim', '-camera-back', 'none', '-memory', '4096', '-accel', 'on'], stdout=open('second.txt', 'w'), stderr=subprocess.STDOUT)
        if boot(B):
            print('second phone', image, adb(B, 'shell', 'getprop ro.build.version.sdk').strip(), flush=True)
            return
        print('no start', image, open('second.txt').read()[-600:], flush=True)
        p.kill(); time.sleep(5)

def ready(s, allow):
    adb(s, 'root'); time.sleep(6); adb(s, 'wait-for-device')
    adb(s, 'shell', 'settings put global hide_error_dialogs 1; settings put secure immersive_mode_confirmations confirmed; settings put global window_animation_scale 0')
    print(adb(s, 'install', *(['-g'] if allow else []), 'app.apk', t=400)[-200:], flush=True)
    zero = '0' * 32
    adb(s, 'shell', f"mkdir -p /sdcard/Alize/roms /sdcard/Alize/config /sdcard/Alize/nand/data/{zero}/sysdata/00010017/00000000; echo '[Core]' > /sdcard/Alize/config/config.ini")
    tree = 'content://com.android.externalstorage.documents/tree/primary%3AAlize'
    open('prefs.xml', 'w').write(f"<?xml version='1.0' encoding='utf-8' standalone='yes' ?>\n<map><string name=\"CITRA_DIRECTORY\">{tree}</string><string name=\"game_path\">{tree}</string><boolean name=\"FirstApplicationLaunch\" value=\"false\" /></map>\n")
    adb(s, 'push', 'prefs.xml', '/data/local/tmp/prefs.xml')
    adb(s, 'shell', f"mkdir -p /data/data/{P}/shared_prefs; cp /data/local/tmp/prefs.xml /data/data/{P}/shared_prefs/{P}_preferences.xml; chown -R $(stat -c %u:%g /data/data/{P}) /data/data/{P}/shared_prefs; restorecon -R /data/data/{P}")
    open('grants.xml', 'w').write(f"<?xml version='1.0' encoding='utf-8' standalone='yes' ?>\n<uri-grants>\n<uri-grant sourceUserId=\"0\" targetUserId=\"0\" sourcePkg=\"com.android.externalstorage\" targetPkg=\"{P}\" uri=\"{tree}\" prefix=\"true\" modeFlags=\"3\" createdTime=\"{int(time.time())}000\" />\n</uri-grants>\n")
    adb(s, 'shell', 'stop'); time.sleep(3)
    adb(s, 'push', 'grants.xml', '/data/system/urigrants.xml')
    adb(s, 'shell', 'chown system:system /data/system/urigrants.xml; chmod 600 /data/system/urigrants.xml; restorecon /data/system/urigrants.xml; setprop sys.boot_completed 0')
    adb(s, 'shell', 'start'); time.sleep(5); boot(s); time.sleep(12)
    adb(s, 'shell', 'input keyevent 82')
    adb(s, 'shell', f'appops set --uid {P} MANAGE_EXTERNAL_STORAGE allow; cmd locale set-app-locales {P} --user 0 --locales fr-FR; pm grant {P} android.permission.POST_NOTIFICATIONS; logcat -c')
    adb(s, 'shell', f'am start -n {P}/org.citra.citra_emu.ui.main.MainActivity'); time.sleep(35)
    see(s, s[-4:] + '-0-home')

second()
ready(A, True)
ready(B, False)
for s in (A, B):
    print(s, 'names on screen', [n[0] or n[2] for n in nodes(s) if n[0] or n[2]][:30], flush=True)
    tap(s, 'homeSettingsFragment', 'Paramètres', 'Réglages', 'Options')
    time.sleep(3)
    for _ in range(3):
        if tap(s, 'Multijoueur', tries=1): break
        adb(s, 'shell', 'input swipe 500 1500 500 700 300'); time.sleep(1)
    time.sleep(4); see(s, s[-4:] + '-1-window')
# The first one's room, as the second sees it: through 10.0.2.2
token = os.path.expanduser('~/.emulator_console_auth_token')
for port in (24872, 24880): print(adb(A, 'emu', 'redir', 'add', f'udp:{port}:{port}'), flush=True)
tap(A, 'create'); time.sleep(9); see(A, '5554-2-created')
print('A', [n[0] for n in nodes(A) if n[0]][:20], flush=True)
print(adb(A, 'shell', 'cat /proc/net/udp | head -20'), flush=True)
tap(B, 'join'); time.sleep(4); see(B, '5556-2-asked')
print('B', [n[0] for n in nodes(B) if n[0]][:20], flush=True)
if tap(B, 'permission_allow_button', 'Allow', 'Autoriser', tries=2): print('PERMISSION asked and given', flush=True)
time.sleep(14); see(B, '5556-3-joined'); see(A, '5554-3-joined')
print('A', [n[0] for n in nodes(A) if n[0]][:20], flush=True)
print('B', [n[0] for n in nodes(B) if n[0]][:20], flush=True)
for s in (A, B): open(f'out/{s}.txt', 'w').write(adb(s, 'logcat', '-d'))
sh('adb -s emulator-5556 emu kill')
