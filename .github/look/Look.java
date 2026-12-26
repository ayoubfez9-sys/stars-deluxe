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

    static Object named(ClassLoader l, long key, String name, int level, int hp, int max, int species, int[][] moves, int exp, int status) throws Exception {
        Class<?> mv = l.loadClass("org.citra.citra_emu.overlay.AlizeBattleMenu$Move");
        Class<?> mb = l.loadClass("org.citra.citra_emu.overlay.AlizeBattleMenu$Member");
        List<Object> list = new ArrayList<>();
        for (int[] m : moves) list.add(mv.getConstructor(int.class, int.class, int.class).newInstance(m[0], m[1], m[2]));
        return mb.getConstructor(long.class, String.class, int.class, int.class, int.class, List.class, int.class, int.class, int.class, int.class, int[].class)
            .newInstance(key, name, level, hp, max, list, species, 0, exp, status, null);
    }

    static View[] all;

    static void full(String name) throws Exception {
        Bitmap b = Bitmap.createBitmap(1200, 720, Bitmap.Config.ARGB_8888);
        for (int pass = 0; pass < 40; pass++) { // the bars move with each drawing
            Canvas c = new Canvas(b);
            c.drawColor(0xFF17706A);
            for (View v : all) {
                if (v == menu) { c.save(); c.translate(104 * 3, 48 * 3); }
                v.draw(c);
                if (v == menu) c.restore();
            }
        }
        try (java.io.FileOutputStream o = new java.io.FileOutputStream("/data/local/tmp/look/" + name + ".png")) {
            b.compress(Bitmap.CompressFormat.PNG, 100, o);
        }
        Method twin = menuClass.getMethod("twin", int.class);
        Method nameOf = l0.loadClass("org.citra.citra_emu.overlay.AlizeBattleMenu$Member").getMethod("getName");
        StringBuilder s = new StringBuilder("TWINS " + name);
        for (int i = 0; i < 4; i++) { Object m = twin.invoke(menu, i); s.append(' ').append(m == null ? "-" : nameOf.invoke(m)); }
        Object known = menuClass.getMethod("getKnown").invoke(menu);
        System.out.println(s + " asked " + (known == null ? "-" : nameOf.invoke(known)));
    }

    static ClassLoader l0;

    /** Pictures of our own in place of a game's: round heads with ears, small and large. */
    static void drawings(java.io.File home) throws Exception {
        home.mkdirs();
        int species = 722, many = 6;
        java.nio.ByteBuffer b = java.nio.ByteBuffer.allocate(16 + species * 8 + many * 4096).order(java.nio.ByteOrder.LITTLE_ENDIAN);
        b.put(new byte[] {'A', 'L', 'I', 'C'}).putInt(species).putInt(0).putInt(many);
        for (int i = 0; i < species; i++) b.putShort((short) (i % many)).putShort((short) (i % many)).putShort((short) 0).putShort((short) 0);
        for (int n = 0; n < many; n++) for (int y = 0; y < 32; y++) for (int x = 0; x < 64; x++) {
            double r = 7 + n * 1.1, dx = x - 30, dy = y - 31 + r;
            boolean in = dx * dx / 1.5 + dy * dy < r * r, edge = in && dx * dx / 1.5 + dy * dy > (r - 1.4) * (r - 1.4);
            boolean ear = Math.abs(Math.abs(dx) - r * .7) < 2 && dy < 0 && dy > -r - 3, eye = Math.abs(Math.abs(dx) - 3) < 1 && Math.abs(dy + 1) < 1.5;
            int c = Color.HSVToColor(new float[] {n * 61 % 360, .65f, 1f});
            int v = !(in || ear) ? 0 : edge || eye ? 4 << 11 | 2 << 6 | 6 << 1 | 1 : (Color.red(c) >> 3) << 11 | (Color.green(c) >> 3) << 6 | (Color.blue(c) >> 3) << 1 | 1;
            b.putShort((short) v);
        }
        try (java.io.FileOutputStream o = new java.io.FileOutputStream(new java.io.File(home, "icons.bin"))) { o.write(b.array()); }
    }

    static void twins(ClassLoader l, Context ctx, Object tap, Object open, Class<?> f2, Class<?> f0) throws Exception {
        l0 = l;
        String o = "org.citra.citra_emu.overlay.";
        Class<?> cardsC = l.loadClass(o + "AlizeBattleCards"), pagesC = l.loadClass(o + "AlizePages"), plateC = l.loadClass(o + "AlizePlates$Plate");
        drawings(new java.io.File(ctx.getFilesDir(), "alize-icons"));
        menu = menuClass.getConstructor(Context.class, f2, f0).newInstance(ctx, tap, open);
        Object cards = cardsC.getConstructor(Context.class, menuClass).newInstance(ctx, menu);
        Object pages = pagesC.getConstructor(Context.class, menuClass, cardsC, f2).newInstance(ctx, menu, cards, tap);
        ((View) menu).layout(0, 0, 888, 576);
        ((View) cards).layout(0, 0, 1200, 720);
        ((View) pages).layout(0, 0, 1200, 720);
        all = new View[] {(View) cards, (View) menu, (View) pages};
        List<Object> mine = new ArrayList<>(), other = new ArrayList<>();
        // The one at the head of the team isn't the one asked first
        mine.add(named(l, 1, "Tarsal", 6, 12, 20, 280, new int[][] {{45, 40, 40}, {93, 24, 25}, {104, 15, 15}}, 200, 0));
        mine.add(named(l, 2, "Arcko", 13, 37, 37, 252, new int[][] {{1, 16, 35}, {43, 30, 30}, {72, 14, 15}, {98, 30, 30}}, 1300, 0));
        mine.add(named(l, 3, "Zigzaton", 5, 19, 19, 263, new int[][] {{33, 35, 35}}, 140, 0));
        other.add(named(l, 11, "N\u00e9nupiot", 9, 8, 25, 270, new int[][] {{310, 15, 15}}, 0, 0));
        other.add(named(l, 12, "Grainipiot", 9, 20, 25, 273, new int[][] {{117, 10, 10}}, 0, 0));
        Method update = menuClass.getMethod("update", int.class, List.class, List.class), said = menuClass.getMethod("setSaid", String.class);
        Method heard = menuClass.getMethod("heard", String.class), seen = menuClass.getMethod("twinsSeen", List.class);
        Method share = menuClass.getMethod("expShare", mine.get(0).getClass());
        heard.invoke(menu, "Ava & Aya les Jumelles envoient\nun N\u00e9nupiot et un Grainipiot!");
        heard.invoke(menu, "Arcko et Tarsal! Go!");
        Constructor<?> pc = plateC.getConstructors()[0];
        List<Object> plates = new ArrayList<>();
        plates.add(pc.newInstance(0, 0, 1f, (float) (Float) share.invoke(menu, mine.get(1))));
        plates.add(pc.newInstance(0, 0, 0.6f, (float) (Float) share.invoke(menu, mine.get(0))));
        plates.add(pc.newInstance(0, 0, 0.8f, 0f));
        plates.add(pc.newInstance(0, 0, 0.32f, 0f));
        Method show = cardsC.getMethod("show", List.class, List.class), twin = menuClass.getMethod("twin", int.class);
        for (int step = 0; step < 4; step++) {
            said.invoke(menu, step < 2 ? "Que doit faire Arcko?" : "Que doit faire Tarsal?");
            int page = step == 1 || step == 3 ? 2 : 1;
            for (int i = 0; i < 50; i++) { update.invoke(menu, page, mine, other); seen.invoke(menu, plates); }
            List<Object> four = new ArrayList<>();
            for (int i = 0; i < 4; i++) four.add(twin.invoke(menu, i));
            cardsC.getMethod("setAsked", long.class).invoke(cards, (long) (Long) menuClass.getMethod("getChoosing").invoke(menu));
            show.invoke(cards, four, plates);
            full("d" + step + "-warm");
            Thread.sleep(900);
            full("d" + step + (page == 2 ? "-moves" : "-commands"));
            if (step == 1) {
                Method choose = menuClass.getDeclaredMethod("choose", int.class);
                choose.setAccessible(true);
                choose.invoke(menu, 3);
                Thread.sleep(800);
                pagesC.getMethod("aim", List.class, List.class).invoke(pages,
                    Arrays.asList(four.get(2), four.get(3), four.get(0), four.get(1)), Arrays.asList(true, true, false, true));
                menuClass.getMethod("aiming", boolean.class, boolean.class).invoke(menu, true, false);
                Method open2 = pagesC.getMethod("show", int.class, List.class, boolean.class);
                open2.invoke(pages, 20, new ArrayList<>(), false);
                Thread.sleep(500);
                full("d-target");
                open2.invoke(pages, 0, new ArrayList<>(), false);
                menuClass.getMethod("aiming", boolean.class, boolean.class).invoke(menu, false, false);
            }
        }
        // The other way round in memory, and one the game's picture tells apart
        Thread.sleep(200);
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
        // No app runs behind this: one that only knows its own files
        final Context[] self = new Context[1];
        self[0] = new android.content.ContextWrapper(ctx) {
            @Override public Context getApplicationContext() { return self[0]; }
        };
        Class<?> ac = l.loadClass("org.citra.citra_emu.CitraApplication");
        Object application = ac.getConstructor().newInstance();
        Method attach = android.content.ContextWrapper.class.getDeclaredMethod("attachBaseContext", Context.class);
        attach.setAccessible(true);
        attach.invoke(application, self[0]);
        for (Field f : ac.getDeclaredFields()) {
            if (f.getType() == ac) { f.setAccessible(true); f.set(null, application); }
        }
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
        twins(l, ctx, Proxy.newProxyInstance(l, new Class<?>[] {f2}, nothing), Proxy.newProxyInstance(l, new Class<?>[] {f0}, nothing), f2, f0);
        for (int s = 0; s < 1; s++) {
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
