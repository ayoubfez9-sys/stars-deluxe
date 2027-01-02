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
        try (java.io.FileOutputStream o = new java.io.FileOutputStream(new java.io.File(home, "icons2.bin"))) { o.write(b.array()); }
    }

    static void twins(ClassLoader l, Context ctx, Object tap, Object open, Class<?> f2, Class<?> f0) throws Exception {
        l0 = l;
        String o = "org.citra.citra_emu.overlay.";
        things(ctx);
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

    static Object rich(ClassLoader l, long key, String name, int level, int hp, int max, int species, int[][] moves, int exp, int[] d) throws Exception {
        Class<?> mv = l.loadClass("org.citra.citra_emu.overlay.AlizeBattleMenu$Move");
        Class<?> mb = l.loadClass("org.citra.citra_emu.overlay.AlizeBattleMenu$Member");
        List<Object> list = new ArrayList<>();
        for (int[] m : moves) list.add(mv.getConstructor(int.class, int.class, int.class).newInstance(m[0], m[1], m[2]));
        return mb.getConstructor(long.class, String.class, int.class, int.class, int.class, List.class, int.class, int.class, int.class, int.class, int[].class)
            .newInstance(key, name, level, hp, max, list, species, 0, exp, 0, d);
    }

    static void things(Context ctx) throws Exception {
        java.io.File home = new java.io.File(ctx.getFilesDir(), "alize-icons");
        home.mkdirs();
        int n = 40;
        java.nio.ByteBuffer b = java.nio.ByteBuffer.allocate(12 + 1600 + n * 2048).order(java.nio.ByteOrder.LITTLE_ENDIAN);
        b.put("ALII".getBytes()).putInt(1).putInt(n);
        for (int i = 0; i < 800; i++) b.putShort((short) (i % n));
        try (java.io.FileWriter w = new java.io.FileWriter(new java.io.File(home, "items-seen2.txt"))) { w.write("17 17\n"); }
        for (int k = 0; k < n; k++) for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
            double dx = x - 15.5, dy = y - 15.5, r = Math.sqrt(dx * dx + dy * dy), max = 8 + k % 5;
            int c = r > max ? 0 : r > max - 1.6 ? 1 : y < 14 ? ((k * 7 % 20 + 11) << 11 | (k * 11 % 20 + 8) << 6 | (k * 5 % 20 + 8) << 1 | 1) : y < 17 ? 1 : 0xFFFF;
            b.putShort((short) c);
        }
        try (java.io.FileOutputStream o = new java.io.FileOutputStream(new java.io.File(home, "items2.bin"))) { o.write(b.array()); }
    }

    static int px(int i) { return i < 30 ? 32 + i % 6 * 148 / 5 : 0; }

    /** One of our heads as the game would draw it in a place of the box, on a sandy wallpaper; n < 0: nobody. */
    static int[] raw(int i, int n) {
        int[] p = new int[28 * 28];
        for (int y = 0; y < 28; y++) for (int x = 0; x < 28; x++) {
            int k = (i * 31 + x * 7 + y * 13) % 17;
            p[y * 28 + x] = Color.rgb(200 - k - i, 170 - k, 110 + k);
            int X = x + 16, Y = y + 3; // where it stands in its own picture
            if (n < 0 || Y > 31) continue;
            double r = 7 + n * 1.1, dx = X - 30, dy = Y - 31 + r;
            boolean in = dx * dx / 1.5 + dy * dy < r * r, edge = in && dx * dx / 1.5 + dy * dy > (r - 1.4) * (r - 1.4);
            boolean ear = Math.abs(Math.abs(dx) - r * .7) < 2 && dy < 0 && dy > -r - 3, eye = Math.abs(Math.abs(dx) - 3) < 1 && Math.abs(dy + 1) < 1.5;
            int c = Color.HSVToColor(new float[] {n * 61 % 360, .65f, 1f});
            if (in || ear) p[y * 28 + x] = edge || eye ? Color.rgb(33, 16, 49) : c;
        }
        return p;
    }

    /** The memory says nothing: only the pictures tell. */
    static void unread(View sea, Object pages, Method boxed, Constructor<?> bc, Object none, List<Object> mine, Class<?> pagesC, Class<?> boxC, Method show) throws Exception {
        List<Object> held = new ArrayList<>();
        for (int i = 0; i < 30; i++) held.add(none);
        int[] who = new int[30];
        Arrays.fill(who, -1);
        who[0] = 280 % 6; who[8] = 252 % 6; who[13] = 2; who[20] = 263 % 6;
        int[][] steps = {{100, 106, 0, -1, -1}, {40, 46, 0, 0, -1}, {40, 46, 0, 0, 1}, {40, 40, 1, 0, 0}, {128, 76, 1, 10, 0}, {128, 76, 0, 10, 3}, {40, 136, 0, 18, 0}, {40, 136, 0, 18, 9}};
        for (int[] s : steps) {
            if (s[4] == 0 && s[2] == 1) who[0] = -1;
            if (s[4] == 3) who[10] = 280 % 6;
            for (int again = 0; again < 3; again++) {
                List<Object> cells = new ArrayList<>(), raws = new ArrayList<>();
                for (int i = 0; i < 36; i++) cells.add(i < 30 ? new int[0] : null);
                for (int i = 0; i < 30; i++) {
                    int x = px(i), y = 66 + i / 6 * 30;
                    boolean hid = Math.abs(s[0] - 4 - x) < 26 && y - s[1] >= -30 && y - s[1] <= 38;
                    raws.add(hid ? null : raw(i, who[i]));
                    if (hid) cells.set(i, null);
                }
                boxed.invoke(pages, "Bo\u00eete 1", bc.newInstance(s[0], s[1], s[2] == 1, cells, raws), held, mine);
                pump();
            }
            if (s[4] == 1) {
                pagesC.getMethod("boxMenu", List.class, boxC).invoke(pages, Arrays.asList("D\u00e9placer", "R\u00e9sum\u00e9"), bc.newInstance(275, 47, false, new ArrayList<>(), new ArrayList<>()));
            }
            show.invoke(pages, 16, new ArrayList<Object>(), false);
            Thread.sleep(700);
            page("u-" + Arrays.asList("start", "over", "menu", "taken", "carried", "put", "away", "later").get(Arrays.asList(steps).indexOf(s)), sea, (View) pages);
        }
    }

    /** What was left for the main thread to do. */
    static void pump() throws Exception {
        android.os.Handler h = new android.os.Handler(Looper.myLooper());
        h.sendEmptyMessage(7777);
        Method next = android.os.MessageQueue.class.getDeclaredMethod("next");
        next.setAccessible(true);
        for (int i = 0; i < 500; i++) {
            android.os.Message m = (android.os.Message) next.invoke(Looper.myQueue());
            if (m == null || m.what == 7777 && m.getTarget() == h) return;
            m.getTarget().dispatchMessage(m);
        }
    }

    static HardwareRenderer card;
    static android.media.ImageReader seen;

    /** As on a phone: by the graphics card, which alone draws the living sea. */
    static Bitmap hard(View... views) throws Exception {
        // This one is slow at it, and that is no reason to leave the sea out of its pictures
        try {
            Field at = menuClass.getClassLoader().loadClass("org.citra.citra_emu.overlay.AlizeOcean").getDeclaredField("drawnAt");
            at.setAccessible(true);
            at.setLong(null, 0L);
        } catch (Exception e) { System.out.println("the sea's time: " + e); }
        if (card == null) {
            seen = android.media.ImageReader.newInstance(1200, 720, PixelFormat.RGBA_8888, 3,
                android.hardware.HardwareBuffer.USAGE_GPU_COLOR_OUTPUT | android.hardware.HardwareBuffer.USAGE_GPU_SAMPLED_IMAGE | android.hardware.HardwareBuffer.USAGE_CPU_READ_OFTEN);
            card = new HardwareRenderer();
            card.setSurface(seen.getSurface());
            card.start();
        }
        RenderNode n = new RenderNode("page");
        n.setPosition(0, 0, 1200, 720);
        RecordingCanvas c = n.beginRecording(1200, 720);
        c.drawColor(0xFF17706A);
        for (View v : views) v.draw(c);
        n.endRecording();
        card.setContentRoot(n);
        card.createRenderRequest().setWaitForPresent(true).syncAndDraw();
        android.media.Image im = null;
        for (int i = 0; i < 100 && im == null; i++) { Thread.sleep(20); im = seen.acquireLatestImage(); }
        if (im == null) return null;
        android.media.Image.Plane p = im.getPlanes()[0];
        Bitmap wide = Bitmap.createBitmap(p.getRowStride() / 4, 720, Bitmap.Config.ARGB_8888);
        wide.copyPixelsFromBuffer(p.getBuffer());
        im.close();
        return Bitmap.createBitmap(wide, 0, 0, 1200, 720);
    }

    static void page(String name, View... views) throws Exception {
        Bitmap b = Bitmap.createBitmap(1200, 720, Bitmap.Config.ARGB_8888);
        for (int pass = 0; pass < 6; pass++) {
            try { pump(); } catch (Throwable t) { if (pass == 0) System.out.println("PUMP " + t + " " + t.getCause()); }
            Canvas c = new Canvas(b);
            c.drawColor(0xFF17706A);
            for (View v : views) v.draw(c);
            if (pass == 2) try { // while it comes in
                Bitmap h = hard(views);
                if (h != null && (name.contains("team") || name.contains("bag") || name.contains("x-"))) try (java.io.FileOutputStream o = new java.io.FileOutputStream("/data/local/tmp/look/" + name + "-in.png")) { h.compress(Bitmap.CompressFormat.PNG, 100, o); }
            } catch (Throwable t) { System.out.println("HARD " + t); }
            Thread.sleep(60);
        }
        Thread.sleep(500);
        try {
            Bitmap h = hard(views);
            if (h != null) b = h;
        } catch (Throwable t) { System.out.println("HARD " + t); }
        try (java.io.FileOutputStream o = new java.io.FileOutputStream("/data/local/tmp/look/" + name + ".png")) {
            b.compress(Bitmap.CompressFormat.PNG, 100, o);
        }
        System.out.println("SHOT " + name);
    }

    static void pages(ClassLoader l, Context ctx, Object tap, Object open, Class<?> f2, Class<?> f0) throws Exception {
        String o = "org.citra.citra_emu.overlay.";
        Class<?> cardsC = l.loadClass(o + "AlizeBattleCards"), pagesC = l.loadClass(o + "AlizePages");
        Object m = menuClass.getConstructor(Context.class, f2, f0).newInstance(ctx, tap, open);
        Object cards = cardsC.getConstructor(Context.class, menuClass).newInstance(ctx, m);
        View pages = (View) pagesC.getConstructor(Context.class, menuClass, cardsC, f2).newInstance(ctx, m, cards, tap);
        pages.layout(0, 0, 1200, 720);
        Class<?> dexC = l.loadClass(o + "AlizeDex");
        Object dex = dexC.getField("INSTANCE").get(null);
        dexC.getMethod("load", Context.class).invoke(dex, ctx);
        Class<?> bagC = l.loadClass(o + "AlizeBag"), entryC = l.loadClass(o + "AlizeBag$Entry"), shownC = l.loadClass(o + "AlizeBag$Shown");
        final Object bag = bagC.getConstructor(Context.class).newInstance(ctx);
        final Method nameOf = bagC.getMethod("nameOf", int.class);
        Class<?> f1 = l.loadClass("kotlin.jvm.functions.Function1");
        pagesC.getMethod("setItemName", f1).invoke(pages, Proxy.newProxyInstance(l, new Class<?>[] {f1}, (p, k, x) -> k.getName().equals("invoke") ? nameOf.invoke(bag, x[0]) : null));
        View sea = (View) l.loadClass(o + "AlizeFrame").getConstructors()[0].newInstance(ctx, null);
        l.loadClass(o + "AlizeFrame").getMethod("setPlaces", List.class).invoke(sea, new ArrayList<>());
        sea.layout(0, 0, 1200, 720);
        List<Object> mine = new ArrayList<>();
        mine.add(rich(l, 1, "Tarsal", 26, 52, 60, 280, new int[][] {{45, 40, 40}, {93, 24, 25}, {104, 15, 15}, {347, 20, 20}}, 21000, new int[] {31, 30, 55, 44, 48, 213, 28, 15, 0, 0, 0, 0, 0}));
        mine.add(rich(l, 2, "Jungko", 38, 104, 118, 254, new int[][] {{348, 12, 15}, {337, 15, 15}, {89, 3, 10}, {411, 5, 5}}, 60000, new int[] {88, 62, 101, 74, 120, 0, 65, 10, 0, 0, 0, 0, 0}));
        mine.add(rich(l, 3, "Zigzaton", 5, 0, 19, 263, new int[][] {{33, 35, 35}}, 140, new int[] {9, 9, 9, 9, 11, 0, 53, 0, 0, 0, 0, 0, 0}));
        mine.add(rich(l, 4, "Gobou", 22, 14, 66, 258, new int[][] {{55, 20, 25}, {33, 35, 35}, {193, 40, 40}}, 9000, new int[] {40, 33, 36, 34, 28, 0, 67, 2, 0, 0, 0, 0, 0}));
        mine.add(rich(l, 5, "Goelise", 24, 55, 55, 278, new int[][] {{17, 35, 35}, {55, 25, 25}}, 14000, new int[] {24, 22, 40, 22, 60, 0, 51, 3, 0, 0, 0, 0, 0}));
        mine.add(rich(l, 6, "Skitty", 20, 48, 52, 300, new int[][] {{45, 40, 40}, {33, 35, 35}}, 6400, new int[] {30, 28, 22, 24, 35, 0, 56, 4, 0, 0, 0, 0, 0}));
        Method show = pagesC.getMethod("show", int.class, List.class, boolean.class);
        List<Object> none = new ArrayList<>();
        Field cursor = pagesC.getDeclaredField("cursor");
        cursor.setAccessible(true);
        show.invoke(pages, 8, mine, false);
        Thread.sleep(600);
        page("p-team", sea, pages);
        cursor.setInt(pages, 1);
        page("p-team-gliding", sea, pages);
        Thread.sleep(300);
        page("p-team-second", sea, pages);
        Field chosen = pagesC.getDeclaredField("chosen");
        chosen.setAccessible(true);
        chosen.setLong(pages, 2);
        show.invoke(pages, 9, mine, false);
        Thread.sleep(600);
        page("p-team-menu", sea, pages);
        show.invoke(pages, 1, mine, false);
        Thread.sleep(600);
        page("p-battle-team", pages);
        List<Object> list = new ArrayList<>();
        int[][] things = {{17, 13}, {26, 4}, {18, 7}, {22, 2}, {28, 5}, {38, 1}};
        for (int[] t : things) list.add(entryC.getConstructors()[0].newInstance(3, t[0], t[1], nameOf.invoke(bag, t[0])));
        Object shown = shownC.getConstructors()[0].newInstance(1, list, 0, 14);
        show.invoke(pages, 10, none, false);
        pagesC.getMethod("holdField", shownC, int.class, List.class).invoke(pages, shown, 1, Arrays.asList("Un spray qui soigne un Pok\u00e9mon", "et lui rend des PV."));
        show.invoke(pages, 10, none, false);
        Thread.sleep(600);
        page("p-bag", sea, pages); Thread.sleep(1500); page("p-bag", sea, pages);
        show.invoke(pages, 11, none, false);
        Thread.sleep(600);
        page("p-bag-item", sea, pages);
        Class<?> seenC = l.loadClass(o + "AlizeDex$Seen"), rowC = l.loadClass(o + "AlizeDex$Row");
        List<Object> rows = new ArrayList<>();
        int[] states = {3, 3, 2, 3, 1, 2, 3};
        for (int i = -3; i <= 3; i++) rows.add(rowC.getConstructors()[0].newInstance(i, states[i + 3], 0));
        Method dexed = pagesC.getMethod("dex", int.class, seenC);
        dexed.invoke(pages, 32, seenC.getConstructors()[0].newInstance(none, 0f, rows));
        show.invoke(pages, 17, none, false);
        Thread.sleep(600);
        page("p-dex-list", sea, pages);
        show.invoke(pages, 15, none, false);
        Thread.sleep(600);
        page("p-dex", sea, pages);
        pagesC.getMethod("summary", mine.get(0).getClass(), String.class).invoke(pages, mine.get(1), "Baie Oran");
        show.invoke(pages, 18, none, false);
        Thread.sleep(600);
        page("p-summary", sea, pages);
        pagesC.getMethod("options", int.class, List.class).invoke(pages, 1, Arrays.asList("Rapide", "Oui", "Choix", "Normal", "Oui"));
        show.invoke(pages, 14, none, false);
        Thread.sleep(600);
        page("p-options", sea, pages);
        try {
            Class<?> boxC = l.loadClass(o + "AlizePlates$Box");
            Field sorting = pagesC.getDeclaredField("sorting");
            sorting.setAccessible(true);
            sorting.setBoolean(pages, true);
            int[] who = {258, 0, 263, 0, 270, 0, 280, 280, 0, 300, 0, 0, 0, 304, 0, 0, 318, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
            List<Object> held = new ArrayList<>(), cells = new ArrayList<>();
            for (int i = 0; i < 30; i++) held.add(rich(l, who[i] == 0 ? 0 : 100 + i, who[i] == 0 ? "" : new String[] {"Gobou", "", "Zigzaton", "", "N\u00e9nupiot", "", "Tarsal", "Kirlia", "", "Skitty", "", "", "", "Galekid", "", "", "Carvanha"}[i], who[i] == 0 ? 0 : 5 + i, 0, 0, who[i], new int[][] {{55, 20, 25}, {33, 35, 35}, {193, 40, 40}}, 1200, new int[] {0, 0, 0, 0, 0, i == 9 ? 155 : 0, 28, 4, 0, 0, 0, 0, 0}));
            for (int i = 0; i < 36; i++) cells.add(i < 30 ? new int[0] : null);
            Method boxed = pagesC.getMethod("box", String.class, boxC, List.class, List.class);
            Constructor<?> bc = boxC.getConstructors()[0];
            boxed.invoke(pages, "Bo\u00eete 3", bc.newInstance(40, 76, false, cells, new ArrayList<>()), held, mine);
            show.invoke(pages, 16, none, false);
            Thread.sleep(600);
            page("r-box", sea, pages);
            pagesC.getMethod("boxMenu", List.class, boxC).invoke(pages, Arrays.asList("D\u00e9placer", "R\u00e9sum\u00e9", "Objet", "Marquer", "Rel\u00e2cher", "Quitter"), bc.newInstance(275, 47, false, new ArrayList<>(), new ArrayList<>()));
            show.invoke(pages, 21, none, false);
            Thread.sleep(600);
            page("r-box-menu", sea, pages);
            boxed.invoke(pages, "Bo\u00eete 3", bc.newInstance(40, 76, true, cells, new ArrayList<>()), held, mine);
            boxed.invoke(pages, "Bo\u00eete 3", bc.newInstance(100, 106, true, cells, new ArrayList<>()), held, mine);
            show.invoke(pages, 16, none, false);
            Thread.sleep(600);
            page("r-box-holding", sea, pages);
            boxed.invoke(pages, "Bo\u00eete 3", bc.newInstance(248, 89, false, cells, new ArrayList<>()), held, mine);
            show.invoke(pages, 16, none, false);
            Thread.sleep(600);
            page("r-box-team", sea, pages);
            unread(sea, pages, boxed, bc, rich(l, 0, "", 0, 0, 0, 0, new int[0][], 0, new int[13]), mine, pagesC, boxC, show);
            pagesC.getMethod("offer", List.class, entryC).invoke(pages, Arrays.asList("", "Utiliser", "Capacit\u00e9s Concours", "Retour"), null);
            show.invoke(pages, 11, none, false);
            Thread.sleep(600);
            page("r-item", sea, pages);
        } catch (Throwable t) { Throwable u = t; while (u.getCause() != null) u = u.getCause(); u.printStackTrace(System.out); }
        Class<?> dockC = l.loadClass(o + "AlizeDock"), cardC = l.loadClass(o + "AlizeCard"), openedC = l.loadClass(o + "AlizeCard$Entry");
        View dock = (View) dockC.getConstructor(Context.class, menuClass, f2, f0).newInstance(ctx, m, tap, open);
        dock.layout(0, 0, 1200, 720);
        dockC.getMethod("open").invoke(dock);
        dockC.getMethod("fill", int[].class).invoke(dock, new int[] {130, 50, 350, 210, 270, 320});
        Thread.sleep(700);
        page("q-menu", dock);
        Method pick = dockC.getDeclaredMethod("pick", int.class);
        pick.setAccessible(true);
        pick.invoke(dock, 1);
        View card = (View) cardC.getConstructors()[0].newInstance(ctx, m, null);
        card.layout(0, 0, 1200, 720);
        cardC.getMethod("open", openedC, RectF.class).invoke(card, dockC.getMethod("last").invoke(dock), dockC.getMethod("lastPlace").invoke(dock));
        Field since = cardC.getDeclaredField("since");
        since.setAccessible(true);
        int[] times = {25, 70, 130, 210};
        for (int i = 0; i < times.length; i++) {
            Bitmap b = Bitmap.createBitmap(1200, 720, Bitmap.Config.ARGB_8888);
            Canvas c = new Canvas(b);
            c.drawColor(0xFF17706A);
            dock.draw(c);
            since.setLong(card, SystemClock.uptimeMillis() - times[i]);
            card.draw(c);
            try (java.io.FileOutputStream f = new java.io.FileOutputStream("/data/local/tmp/look/q-card-" + i + ".png")) { b.compress(Bitmap.CompressFormat.PNG, 100, f); }
        }
        Thread.sleep(500);
        page("q-card-4", dock, card);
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
        try {
            pages(l, ctx, Proxy.newProxyInstance(l, new Class<?>[] {f2}, nothing), Proxy.newProxyInstance(l, new Class<?>[] {f0}, nothing), f2, f0);
        } catch (Throwable t) { Throwable u = t; while (u.getCause() != null) u = u.getCause(); u.printStackTrace(System.out); }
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
