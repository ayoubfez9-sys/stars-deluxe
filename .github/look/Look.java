import android.content.Context;
import android.content.res.Configuration;
import android.graphics.*;
import android.os.Looper;
import android.os.SystemClock;
import android.view.View;
import java.lang.reflect.*;
import java.util.*;

/** Has the installed app's own battle menu draw itself, without a game: java's reflection stands in for one. */
public class Look {
    static Class<?> menuClass;
    static Object menu;

    static Field field(String n) throws Exception { Field f = menuClass.getDeclaredField(n); f.setAccessible(true); return f; }

    static Object member(ClassLoader l, long key, int species, int[][] moves) throws Exception {
        Class<?> mv = l.loadClass("org.citra.citra_emu.overlay.AlizeBattleMenu$Move");
        Class<?> mb = l.loadClass("org.citra.citra_emu.overlay.AlizeBattleMenu$Member");
        List<Object> list = new ArrayList<>();
        for (int[] m : moves) list.add(mv.getConstructor(int.class, int.class, int.class).newInstance(m[0], m[1], m[2]));
        return mb.getConstructor(long.class, String.class, int.class, int.class, int.class, List.class, int.class, int.class, int.class, int.class, int[].class)
            .newInstance(key, "Jungko", 50, 120, 120, list, species, 0, 1000, 0, null);
    }

    static void shot(String name) throws Exception {
        Bitmap b = Bitmap.createBitmap(1184, 768, Bitmap.Config.ARGB_8888);
        Canvas c = new Canvas(b);
        c.drawColor(0xFF17706A);
        ((View) menu).draw(c);
        try (java.io.FileOutputStream o = new java.io.FileOutputStream("/data/local/tmp/look/" + name + ".png")) {
            b.compress(Bitmap.CompressFormat.PNG, 100, o);
        }
        System.out.println("SHOT " + name);
    }

    public static void main(String[] a) throws Throwable {
        try { run(); } catch (Throwable t) { Throwable u = t; while (u.getCause() != null) u = u.getCause(); u.printStackTrace(System.out); }
        System.out.flush();
        System.exit(0);
    }

    static void run() throws Exception {
        Looper.prepareMainLooper();
        Locale.setDefault(Locale.FRANCE);
        try { Typeface.class.getDeclaredMethod("loadPreinstalledSystemFontMap").invoke(null); } catch (Exception e) { System.out.println("fonts: " + e); }
        Class<?> at = Class.forName("android.app.ActivityThread");
        Object thread = at.getMethod("systemMain").invoke(null);
        Context sys = (Context) at.getMethod("getSystemContext").invoke(thread);
        Context app = sys.createPackageContext("io.github.ayoubfez9.alize", 3);
        Configuration k = new Configuration(app.getResources().getConfiguration());
        k.setLocale(Locale.FRANCE);
        ClassLoader l = app.getClassLoader();
        Context ctx = app.createConfigurationContext(k);
        menuClass = l.loadClass("org.citra.citra_emu.overlay.AlizeBattleMenu");
        InvocationHandler nothing = (p, m, x) -> null;
        Class<?> f0 = l.loadClass("kotlin.jvm.functions.Function0"), f2 = l.loadClass("kotlin.jvm.functions.Function2");
        Method update = menuClass.getMethod("update", int.class, List.class, List.class);
        Method choose = menuClass.getDeclaredMethod("choose", int.class);
        choose.setAccessible(true);
        int[][][] sets = {
            {{348, 12, 15}, {337, 15, 15}, {89, 3, 10}, {411, 5, 5}},
            {{53, 15, 15}, {57, 11, 15}, {58, 10, 10}, {85, 4, 15}},
            {{94, 10, 10}, {585, 15, 15}, {14, 20, 20}, {247, 0, 15}},
            {{242, 15, 15}, {231, 15, 15}, {188, 10, 10}, {403, 15, 15}},
            {{157, 10, 10}, {404, 15, 15}, {33, 35, 35}}
        };
        for (int s = 0; s < sets.length; s++) {
            menu = menuClass.getConstructor(Context.class, f2, f0).newInstance(ctx,
                Proxy.newProxyInstance(l, new Class<?>[] {f2}, nothing), Proxy.newProxyInstance(l, new Class<?>[] {f0}, nothing));
            ((View) menu).layout(0, 0, 1184, 768);
            List<Object> mine = new ArrayList<>(), other = new ArrayList<>();
            mine.add(member(l, 1, 254, sets[s]));
            other.add(member(l, 2, 262, new int[][] {{33, 35, 35}}));
            update.invoke(menu, 2, mine, other);
            if (s == 0) {
                Thread.sleep(150);
                shot("0-coming");
                field("mega").setBoolean(menu, true);
            }
            Thread.sleep(900);
            shot(s + "-rest");
            field("glideFrom").setInt(menu, 0);
            field("cursor").setInt(menu, 1);
            field("glideAt").setLong(menu, SystemClock.uptimeMillis() - 70);
            shot(s + "-between");
            Thread.sleep(400);
            shot(s + "-second");
            choose.invoke(menu, 1);
            Thread.sleep(60);
            shot(s + "-launch-a");
            Thread.sleep(180);
            shot(s + "-launch-b");
        }
    }
}
