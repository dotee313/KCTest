package com.kctest.game;

import static android.view.ViewGroup.LayoutParams.MATCH_PARENT;
import static android.view.ViewGroup.LayoutParams.WRAP_CONTENT;

import android.app.Activity;
import android.graphics.Typeface;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.text.SpannableString;
import android.text.Spanned;
import android.text.TextUtils;
import android.text.style.ForegroundColorSpan;
import android.text.style.RelativeSizeSpan;
import android.text.style.StyleSpan;
import android.view.Gravity;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.TextView;

import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.atomic.AtomicBoolean;

/**
 *独立版 KCTest 的 Android 界面。所有 JNI 调用都在 {@link #lock} 上同步，
 *耗时工作放在单线程执行器中，结果通过 Handler 回到主线程更新 UI。
 */
public final class MainActivity extends Activity {

    static {
        System.loadLibrary("kctest");
    }

    private static native String nativeInit(String filesDir);
    private static native String nativeAbout();
    private static native int nativeStep();
    private static native int[] nativeFrame();
    private static native int nativeWidth();
    private static native int nativeHeight();
    private static native int nativeTileAt(int px, int py);
    private static native String nativeTileInfo(int idx);
    private static native String nativeStats();
    private static native String nativeCommand(String cmd);
    private static native int[] nativeSelection();
    private static native byte[] nativeTiles();
    private static native int[] nativeEntities();

    private static final int BG = 0xff0b1322;
    private static final int GOLD = 0xffffd479;
    private static final int GREEN = 0xff9be7b4;
    private static final int INFO_BG = 0xff142238;
    private static final int TEXT = 0xffd7e5f7;
    private static final int BUTTON_BG = 0xff1d2e4c;

    private final Object lock = new Object();
    private final Handler handler = new Handler(Looper.getMainLooper());
    private final AtomicBoolean running = new AtomicBoolean(false);

    private ExecutorService executor;
    private volatile boolean ready;
    private volatile boolean paused;
    private volatile boolean destroyed;
    private volatile boolean moveMode;
    private volatile String pendingInfo;

    private GameView gameView;
    private TextView statsView;
    private TextView infoView;
    private Button moveButton;
    private Button pauseButton;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        executor = Executors.newSingleThreadExecutor();
        buildUi();
        runOnWorker("__init__");
    }

    // ---------------------------------------------------------------- UI

    private void buildUi() {
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setBackgroundColor(BG);
        root.setPadding(dp(6), dp(6), dp(6), dp(6));
        setContentView(root);

        // 1. 标题 + 副标题
        String subtitle = "استراتيجية 2D على محرك C++ — بنسخة مستقلة";
        SpannableString titleText = new SpannableString("KCTest\n" + subtitle);
        titleText.setSpan(new StyleSpan(Typeface.BOLD), 0, 6, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
        titleText.setSpan(new RelativeSizeSpan(1.45f), 0, 6, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
        titleText.setSpan(new ForegroundColorSpan(GOLD), 0, titleText.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
        titleText.setSpan(new RelativeSizeSpan(0.8f), 7, titleText.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
        TextView title = new TextView(this);
        title.setText(titleText);
        title.setTextSize(15f);
        title.setGravity(Gravity.CENTER);
        title.setPadding(0, dp(2), 0, dp(4));
        root.addView(title, new LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT));

        // 2. 状态（每 tick 更新，最多 5 行）
        statsView = new TextView(this);
        statsView.setTextSize(11.5f);
        statsView.setTextColor(TEXT);
        statsView.setMaxLines(5);
        statsView.setEllipsize(TextUtils.TruncateAt.END);
        statsView.setPadding(dp(2), 0, dp(2), dp(2));
        root.addView(statsView, new LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT));

        // 3. 地图视图（weight = 3）
        gameView = new GameView(this);
        gameView.setBackgroundColor(0xff070d18);
        gameView.setTapListener(this::onGameTap);
        LinearLayout.LayoutParams mapParams = new LinearLayout.LayoutParams(MATCH_PARENT, 0, 3f);
        mapParams.setMargins(0, dp(3), 0, dp(3));
        root.addView(gameView, mapParams);

        // 4. 信息面板
        infoView = new TextView(this);
        infoView.setMinHeight(dp(64));
        infoView.setBackgroundColor(INFO_BG);
        infoView.setTextColor(GREEN);
        infoView.setTextSize(12f);
        infoView.setPadding(dp(8), dp(6), dp(8), dp(6));
        infoView.setGravity(Gravity.TOP | Gravity.START);
        infoView.setTextIsSelectable(false);
        infoView.setMaxLines(4);
        infoView.setEllipsize(TextUtils.TruncateAt.END);
        infoView.setText("جارٍ تهيئة المحرك…");
        root.addView(infoView, new LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT));

        // 5. 横向命令栏
        HorizontalScrollView bar = new HorizontalScrollView(this);
        bar.setHorizontalScrollBarEnabled(true);
        LinearLayout row = new LinearLayout(this);
        row.setOrientation(LinearLayout.HORIZONTAL);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setPadding(dp(2), dp(2), dp(2), dp(2));
        bar.addView(row, new ViewGroup.LayoutParams(WRAP_CONTENT, WRAP_CONTENT));
        root.addView(bar, new LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT));

        addButton(row, "فلاحة", () -> cityCmd("build farm"));
        addButton(row, "منشرة", () -> cityCmd("build saw"));
        addButton(row, "منجم", () -> cityCmd("build mine"));
        addButton(row, "سوق", () -> cityCmd("build market"));
        addButton(row, "ثكنة", () -> cityCmd("build barracks"));
        addButton(row, "ميناء", () -> cityCmd("build port"));
        addButton(row, "جندي", () -> cityCmd("train infantry"));
        addButton(row, "رامٍ", () -> cityCmd("train archer"));
        addButton(row, "فارس", () -> cityCmd("train cavalry"));
        addButton(row, "سفينة", () -> cityCmd("train ship"));
        addButton(row, "استعمار", this::colonizeCmd);
        moveButton = addButton(row, "تحريك", this::toggleMove);
        addButton(row, "حفظ", () -> runCmd("save"));
        addButton(row, "تحميل", () -> {
            runCmd("load");
            refreshNow();
        });
        addButton(row, "جديد", this::restart);
        pauseButton = addButton(row, "إيقاف", this::togglePause);
        addButton(row, "مساعدة", () -> runCmd("help"));

        // 6. 提示
        TextView hint = new TextView(this);
        hint.setText("اسحب للتحريك، قرّب بإصبعين، اضغط على جيش ثم على هدفه للتحريك.");
        hint.setTextSize(11f);
        hint.setTextColor(0xff9fb3cc);
        hint.setGravity(Gravity.CENTER);
        hint.setPadding(0, dp(3), 0, 0);
        root.addView(hint, new LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT));
    }

    private Button addButton(LinearLayout row, String label, Runnable action) {
        Button button = new Button(this);
        button.setText(label);
        button.setTextSize(11f);
        button.setTextColor(GOLD);
        button.setBackgroundColor(BUTTON_BG);
        button.setAllCaps(false);
        button.setSingleLine(true);
        button.setMinWidth(dp(46));
        button.setMinHeight(dp(30));
        button.setPadding(dp(6), dp(2), dp(6), dp(2));
        button.setOnClickListener(v -> action.run());
        row.addView(button, new LinearLayout.LayoutParams(WRAP_CONTENT, WRAP_CONTENT));
        return button;
    }

    private int dp(float value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }

    // ---------------------------------------------------------------- worker / loop

    /** "__init__" 用于启动初始化；其余字符串直接作为命令发送给 JNI。 */
    private void runOnWorker(String tag) {
        if (!"__init__".equals(tag)) {
            runCmd(tag);
            return;
        }
        final String filesDir = getFilesDir().getAbsolutePath();
        try {
            executor.execute(() -> {
                String result = null;
                try {
                    synchronized (lock) {
                        result = nativeInit(filesDir);
                        if (result == null || result.isEmpty()) result = nativeAbout();
                    }
                    ready = true;
                } catch (Throwable t) {
                    ready = false;
                    result = "تعذّر تهيئة المحرك";
                }
                final String message = result;
                handler.post(() -> {
                    if (destroyed) return;
                    infoView.setText(message != null && !message.isEmpty() ? message : "المحرك جاهز");
                    schedule();
                });
            });
        } catch (RuntimeException ignored) {
            // executor already shut down
        }
    }

    private void schedule() {
        if (destroyed || executor == null || executor.isShutdown()) return;
        try {
            executor.execute(() -> {
                try {
                    fetchAndPost(true);
                } catch (Throwable ignored) {
                    // loop must survive a bad frame / native error
                }
                if (!destroyed) handler.postDelayed(this::schedule, 250);
            });
        } catch (RuntimeException ignored) {
            if (!destroyed) handler.postDelayed(this::schedule, 250);
        }
    }

    private void refreshNow() {
        if (executor == null || executor.isShutdown()) return;
        try {
            executor.execute(() -> {
                try {
                    fetchAndPost(false);
                } catch (Throwable ignored) {
                }
            });
        } catch (RuntimeException ignored) {
        }
    }

    private void fetchAndPost(boolean advance) {
        if (!running.compareAndSet(false, true)) return;
        int[] frame = null;
        int[] sel = null;
        byte[] tiles = null;
        int[] ents = null;
        String stats = null;
        String info = null;
        int w = 0;
        int h = 0;
        try {
            synchronized (lock) {
                if (advance && ready && !paused) nativeStep();
                w = nativeWidth();
                h = nativeHeight();
                frame = nativeFrame();
                stats = nativeStats();
                sel = nativeSelection();
                tiles = nativeTiles();
                ents = nativeEntities();
            }
            info = pendingInfo;
            pendingInfo = null;
        } catch (Throwable t) {
            // keep the previously drawn frame
        } finally {
            running.set(false);
        }
        final int[] finalFrame = frame;
        final int[] finalSel = sel;
        final byte[] finalTiles = tiles;
        final int[] finalEntities = ents;
        final String finalStats = stats;
        final String finalInfo = info;
        final int finalW = w;
        final int finalH = h;
        handler.post(() -> {
            if (destroyed) return;
            if (finalStats != null && !finalStats.isEmpty()) statsView.setText(finalStats);
            if (finalInfo != null) infoView.setText(finalInfo);
            if (finalFrame != null && finalW > 0 && finalH > 0
                    && finalFrame.length >= (long) finalW * finalH) {
                gameView.setFrame(finalFrame, finalW, finalH, finalSel, finalTiles, finalEntities);
            } else if (finalSel != null) {
                gameView.setSelection(finalSel);
            }
        });
    }

    private void runCmd(String cmd) {
        runCmd(cmd, null);
    }

    private void runCmd(String cmd, String fallbackInfo) {
        if (cmd == null || executor == null || executor.isShutdown()) return;
        try {
            executor.execute(() -> {
                String result = null;
                try {
                    synchronized (lock) {
                        result = nativeCommand(cmd);
                    }
                } catch (Throwable t) {
                    result = "تعذّر تنفيذ الأمر";
                }
                if (result == null || result.isEmpty()) {
                    result = fallbackInfo != null && !fallbackInfo.isEmpty() ? fallbackInfo : "تم التنفيذ";
                }
                postInfo(result);
            });
        } catch (RuntimeException ignored) {
        }
    }

    private void postInfo(String text) {
        if (text == null) return;
        pendingInfo = text;
        handler.post(() -> {
            if (destroyed) return;
            infoView.setText(text);
            if (text.equals(pendingInfo)) pendingInfo = null;
        });
    }

    // ---------------------------------------------------------------- actions

    private void onGameTap(int px, int py) {
        if (executor == null || executor.isShutdown()) return;
        try {
            executor.execute(() -> {
                int tile = -1;
                int mapWidthTiles = 64;
                int[] sel = null;
                String tileInfo = null;
                try {
                    synchronized (lock) {
                        tile = nativeTileAt(px, py);
                        if (tile >= 0) tileInfo = nativeTileInfo(tile);
                        sel = nativeSelection();
                        mapWidthTiles = Math.max(1, nativeWidth() / 8);
                    }
                } catch (Throwable ignored) {
                }
                if (tile < 0) {
                    postInfo("ماء عميق أو خارج الخريطة");
                    return;
                }
                if (moveMode && sel != null && sel.length >= 3 && sel[2] >= 0 && sel[0] != tile) {
                    final int tx = tile % mapWidthTiles;
                    final int ty = tile / mapWidthTiles;
                    handler.post(() -> {
                        moveMode = false;
                        if (moveButton != null) moveButton.setText("تحريك");
                    });
                    runCmd("move " + sel[2] + " " + tx + " " + ty);
                } else {
                    runCmd("select " + tile, tileInfo);
                }
            });
        } catch (RuntimeException ignored) {
        }
    }

    private void cityCmd(String action) {
        if (executor == null || executor.isShutdown()) return;
        try {
            executor.execute(() -> {
                int city = -1;
                try {
                    synchronized (lock) {
                        int[] sel = nativeSelection();
                        if (sel != null && sel.length >= 2) city = sel[1];
                    }
                } catch (Throwable ignored) {
                }
                if (city < 0) {
                    postInfo("اختر مدينة/جيشاً أولاً");
                    return;
                }
                runCmd(action + " " + city);
            });
        } catch (RuntimeException ignored) {
        }
    }

    private void colonizeCmd() {
        if (executor == null || executor.isShutdown()) return;
        try {
            executor.execute(() -> {
                int tile = -1;
                int mapWidthTiles = 64;
                try {
                    synchronized (lock) {
                        int[] sel = nativeSelection();
                        if (sel != null && sel.length >= 1) tile = sel[0];
                        mapWidthTiles = Math.max(1, nativeWidth() / 8);
                    }
                } catch (Throwable ignored) {
                }
                if (tile < 0) {
                    postInfo("اختر مدينة/جيشاً أولاً");
                    return;
                }
                runCmd("colonize " + (tile % mapWidthTiles) + " " + (tile / mapWidthTiles));
            });
        } catch (RuntimeException ignored) {
        }
    }

    private void toggleMove() {
        if (executor == null || executor.isShutdown()) return;
        try {
            executor.execute(() -> {
                int army = -1;
                try {
                    synchronized (lock) {
                        int[] sel = nativeSelection();
                        if (sel != null && sel.length >= 3) army = sel[2];
                    }
                } catch (Throwable ignored) {
                }
                if (army < 0) {
                    postInfo("اختر مدينة/جيشاً أولاً");
                    return;
                }
                handler.post(() -> {
                    moveMode = !moveMode;
                    if (moveButton != null) moveButton.setText(moveMode ? "إلغاء التحريك" : "تحريك");
                    infoView.setText(moveMode ? "اضغط على الخريطة لتحديد هدف الجيش" : "تم إلغاء وضع التحريك");
                });
            });
        } catch (RuntimeException ignored) {
        }
    }

    private void togglePause() {
        paused = !paused;
        handler.post(() -> {
            if (pauseButton != null) pauseButton.setText(paused ? "تشغيل" : "إيقاف");
        });
        runCmd(paused ? "pause" : "resume");
    }

    private void restart() {
        handler.post(() -> {
            if (gameView != null) gameView.resetSelection();
            infoView.setText("بدء لعبة جديدة…");
        });
        runCmd("restart 1337");
        refreshNow();
    }

    @Override
    protected void onDestroy() {
        destroyed = true;
        handler.removeCallbacksAndMessages(null);
        if (executor != null) executor.shutdownNow();
        super.onDestroy();
    }
}
