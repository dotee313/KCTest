package com.kctest.game;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Paint;

import java.io.IOException;
import java.io.InputStream;
import java.util.LinkedHashMap;
import java.util.Map;

/** يخزّن بكسلات اللعبة المرخّصة ويولّد الأشكال المرسومة من أنماط ASCII. */
final class SpriteAtlas {

    private static final int SIZE = 16;
    private static final int SCALE = 2;

    private static final String[] FILE_NAMES = {
            "icon_gold", "icon_wood", "icon_food", "icon_iron",
            "icon_bow", "icon_sword", "icon_armL", "icon_armH",
            "icon_horse", "icon_medal", "icon_mail",
            "tree_pine", "tree_oak", "ore_gold", "ore_iron"
    };

    private static final String[] CITY_ROWS = {
            "K.K..K.K",
            "KKK..KKK",
            "KSKKKKSK",
            "KSSSSSSK",
            "KSKSSKSK",
            "KSKSSKSK",
            "KSSSSSSK",
            "KKKKKKKK"
    };

    private static final String[] SHIP_ROWS = {
            "....W...",
            "...WWW..",
            "..WWWWW.",
            "....N...",
            "NNNNNNNN",
            ".NNNNNN.",
            "..KKKK..",
            "........"
    };

    private final Map<String, Bitmap> bitmaps = new LinkedHashMap<>();
    private final Bitmap citySprite;
    private final Bitmap shipSprite;
    private final Bitmap fallback;
    private final Paint paint = new Paint();

    SpriteAtlas(Context ctx) {
        paint.setAntiAlias(false);
        paint.setFilterBitmap(false);
        paint.setDither(false);

        fallback = solidColor(0xffff00ff);
        for (String name : FILE_NAMES) {
            bitmaps.put(name, loadPng(ctx, name));
        }
        citySprite = patternBitmap(CITY_ROWS, "KS", new int[]{0xff1a1410, 0xffb8c4d4});
        shipSprite = patternBitmap(SHIP_ROWS, "WNK",
                new int[]{0xfff4f0e0, 0xff8a5a2b, 0xff1a1410});
    }

    /** Paint المستخدم لرسم البكسلات دون تنعيم. */
    Paint paint() {
        return paint;
    }

    Bitmap icon(String key) {
        return get("icon_" + key);
    }

    Bitmap tree(boolean pine) {
        return get(pine ? "tree_pine" : "tree_oak");
    }

    Bitmap ore(boolean gold) {
        return get(gold ? "ore_gold" : "ore_iron");
    }

    Bitmap city() {
        return citySprite;
    }

    Bitmap ship() {
        return shipSprite;
    }

    Bitmap army(int kind) {
        switch (kind) {
            case 1:
                return icon("bow");
            case 2:
                return icon("horse");
            case 3:
                return ship();
            case 0:
            default:
                return icon("sword");
        }
    }

    private Bitmap get(String name) {
        Bitmap bitmap = bitmaps.get(name);
        return bitmap != null ? bitmap : fallback;
    }

    private static Bitmap loadPng(Context ctx, String name) {
        InputStream in = null;
        try {
            in = ctx.getAssets().open("sprites/" + name + ".png");
            Bitmap bitmap = BitmapFactory.decodeStream(in);
            if (bitmap != null) return bitmap;
        } catch (Exception ignored) {
            // الصورة المفقودة تُستبدل بلون ثابت حتى لا يتعطل التطبيق.
        } finally {
            if (in != null) {
                try {
                    in.close();
                } catch (IOException ignored) {
                }
            }
        }
        return solidColor(fallbackColor(name));
    }

    private static int fallbackColor(String name) {
        if (name.contains("gold") || name.equals("icon_medal")) return 0xffffd479;
        if (name.contains("wood") || name.contains("tree") || name.equals("icon_bow")) {
            return 0xff6b4a2a;
        }
        if (name.equals("icon_food")) return 0xff7ac47a;
        if (name.contains("iron") || name.equals("icon_sword")
                || name.equals("icon_armL") || name.equals("icon_armH")
                || name.equals("icon_mail")) {
            return 0xffb8c4d4;
        }
        if (name.equals("icon_horse")) return 0xffa07050;
        return 0xff556070;
    }

    private static Bitmap solidColor(int argb) {
        Bitmap bitmap = Bitmap.createBitmap(SIZE, SIZE, Bitmap.Config.ARGB_8888);
        bitmap.eraseColor(argb);
        return bitmap;
    }

    private static Bitmap patternBitmap(String[] rows, String chars, int[] colors) {
        int size = rows.length * SCALE;
        int[] pixels = new int[size * size];
        for (int y = 0; y < rows.length; y++) {
            String row = rows[y];
            for (int x = 0; x < row.length(); x++) {
                int index = chars.indexOf(row.charAt(x));
                if (index < 0 || index >= colors.length) continue;
                int color = colors[index];
                for (int dy = 0; dy < SCALE; dy++) {
                    for (int dx = 0; dx < SCALE; dx++) {
                        pixels[(y * SCALE + dy) * size + x * SCALE + dx] = color;
                    }
                }
            }
        }
        Bitmap bitmap = Bitmap.createBitmap(size, size, Bitmap.Config.ARGB_8888);
        bitmap.setPixels(pixels, 0, size, 0, 0, size, size);
        return bitmap;
    }
}
