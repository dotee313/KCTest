package com.kctest.game;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.util.AttributeSet;
import android.view.MotionEvent;
import android.view.View;

/** عرض خريطة المحرك مع تحريك وتقريب بإصبعين وتحديد مربع. */
public class GameView extends View {

    public interface TapListener {
        void onTap(int px, int py);
    }

    private static final int BG = 0xff070d18;
    private static final int GOLD = 0xffffd479;
    private static final float MIN_SCALE = 0.4f;
    private static final float MAX_SCALE = 8f;
    private static final float TAP_SLOP = 10f;
    private static final long TAP_TIMEOUT_MS = 450L;
    private static final int TILE = 8;
    private static final int MAP_W = 64;
    private static final int MAP_H = 40;

    private final Paint bitmapPaint = new Paint();
    private final Paint ringPaint = new Paint();
    private final Paint labelPaint = new Paint();
    private final Paint overlayPaint = new Paint();
    private final RectF spriteRect = new RectF();

    private Bitmap bitmap;
    private int imageWidth;
    private int imageHeight;
    private float scale = 1f;
    private float tx;
    private float ty;
    private boolean fitted;
    private int[] selection;
    private byte[] tiles;
    private int[] entities;
    private SpriteAtlas atlas;
    private TapListener tapListener;

    // حالة اللمس
    private int pointerId = -1;
    private int secondPointerId = -1;
    private boolean pinching;
    private boolean moved;
    private float startX;
    private float startY;
    private float lastX;
    private float lastY;
    private long startTime;
    private float pinchStartDistance;
    private float pinchStartScale;
    private float pinchAnchorX;
    private float pinchAnchorY;

    public GameView(Context context) {
        super(context);
        init();
    }

    public GameView(Context context, AttributeSet attrs) {
        super(context, attrs);
        init();
    }

    private void init() {
        setClickable(true);
        atlas = new SpriteAtlas(getContext());
        bitmapPaint.setFilterBitmap(false);
        bitmapPaint.setDither(false);
        overlayPaint.setAntiAlias(false);
        overlayPaint.setFilterBitmap(false);
        overlayPaint.setDither(false);
        ringPaint.setAntiAlias(true);
        ringPaint.setStyle(Paint.Style.STROKE);
        ringPaint.setColor(GOLD);
        labelPaint.setAntiAlias(true);
        labelPaint.setColor(GOLD);
        labelPaint.setTextAlign(Paint.Align.CENTER);
    }

    public void setTapListener(TapListener listener) {
        this.tapListener = listener;
    }

    public void setSelection(int[] sel) {
        this.selection = (sel != null && sel.length >= 3) ? sel.clone() : null;
        invalidate();
    }

    public void resetSelection() {
        this.selection = null;
        invalidate();
    }

    /** استقبال إطار جديد من المحرك (PW*PH قيم ARGB). */
    public void setFrame(int[] pixels, int w, int h, int[] sel, byte[] tiles, int[] entities) {
        if (pixels == null || w <= 0 || h <= 0 || pixels.length < (long) w * h) return;
        if (bitmap == null || bitmap.getWidth() != w || bitmap.getHeight() != h) {
            bitmap = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888);
            fitted = false;
        }
        bitmap.setPixels(pixels, 0, w, 0, 0, w, h);
        imageWidth = w;
        imageHeight = h;
        selection = (sel != null && sel.length >= 3) ? sel.clone() : null;
        this.tiles = tiles;
        this.entities = entities;
        if (!fitted && getWidth() > 0 && getHeight() > 0) fit();
        invalidate();
    }

    /** توافق مع المتصلين القدامى الذين لا يمرّرون بيانات التراكب. */
    public void setFrame(int[] pixels, int w, int h, int[] sel) {
        setFrame(pixels, w, h, sel, null, null);
    }

    private void fit() {
        if (bitmap == null || getWidth() <= 0 || getHeight() <= 0) return;
        scale = Math.min((float) getWidth() / imageWidth, (float) getHeight() / imageHeight) * 0.98f;
        if (scale <= 0f) scale = 1f;
        tx = (getWidth() - imageWidth * scale) * 0.5f;
        ty = (getHeight() - imageHeight * scale) * 0.5f;
        fitted = true;
        invalidate();
    }

    @Override
    protected void onSizeChanged(int w, int h, int oldw, int oldh) {
        super.onSizeChanged(w, h, oldw, oldh);
        if (bitmap != null && w > 0 && h > 0) fit();
    }

    @Override
    protected void onDraw(Canvas canvas) {
        super.onDraw(canvas);
        canvas.drawColor(BG);
        if (bitmap == null) return;

        canvas.save();
        canvas.translate(tx, ty);
        canvas.scale(scale, scale);
        canvas.drawBitmap(bitmap, 0f, 0f, bitmapPaint);
        drawOverlays(canvas);

        if (selection != null && selection.length >= 1 && selection[0] >= 0) {
            int mapWidthTiles = Math.max(1, imageWidth / 8);
            int tileX = selection[0] % mapWidthTiles;
            int tileY = selection[0] / mapWidthTiles;
            float cx = tileX * 8f + 4f;
            float cy = tileY * 8f + 4f;
            ringPaint.setStrokeWidth(2f / scale);
            canvas.drawCircle(cx, cy, 6f, ringPaint);
            if (selection.length >= 2 && selection[1] >= 0) {
                labelPaint.setTextSize(9f / scale);
                labelPaint.setShadowLayer(2f / scale, 0f, 1f / scale, 0xff000000);
                canvas.drawText("مدينة #" + selection[1], cx, cy - 10f / scale, labelPaint);
                labelPaint.clearShadowLayer();
            }
        }
        canvas.restore();
    }

    /** رسم أشجار/معادن/وحدات فوق إطار الخريطة بإحداثيات البكسل الأصلية. */
    private void drawOverlays(Canvas canvas) {
        if (atlas == null) return;

        if (tiles != null && tiles.length >= MAP_W * MAP_H * 4) {
            overlayPaint.setStyle(Paint.Style.FILL);
            for (int i = 0; i < MAP_W * MAP_H; i++) {
                int tx = i % MAP_W;
                int ty = i / MAP_W;
                int terrain = tiles[i * 4] & 0xff;
                int res = tiles[i * 4 + 1] & 0xff;
                int vision = tiles[i * 4 + 3] & 0xff;
                float cx = tx * TILE + TILE * 0.5f;
                float cy = ty * TILE + TILE * 0.5f;
                overlayPaint.setAlpha(vision == 1 ? 220 : 90);

                if (terrain == 4) {
                    Bitmap tree = atlas.tree(((tx + ty) & 1) == 0);
                    spriteRect.set(cx - 6f, cy - 6f, cx + 6f, cy + 6f);
                    canvas.drawBitmap(tree, null, spriteRect, overlayPaint);
                }
                if (res == 1 || res == 2) {
                    Bitmap ore = atlas.ore(res == 2);
                    spriteRect.set(cx - 5f, cy - 5f, cx + 5f, cy + 5f);
                    canvas.drawBitmap(ore, null, spriteRect, overlayPaint);
                }
            }
            overlayPaint.setAlpha(255);
        }

        if (entities != null) {
            overlayPaint.setStyle(Paint.Style.FILL);
            for (int j = 0; j + 6 < entities.length; j += 7) {
                int type = entities[j];
                // المعرّف entities[j + 1] محجوز للاستخدام المستقبلي.
                int x = entities[j + 2];
                int y = entities[j + 3];
                int owner = entities[j + 4];
                int kind = entities[j + 5];
                int hp = entities[j + 6];
                float cx = x;
                float cy = y;

                overlayPaint.setColor(ownerColor(owner));
                overlayPaint.setAlpha(210);
                canvas.drawCircle(cx, cy, 10f, overlayPaint);
                overlayPaint.setAlpha(255);

                Bitmap sprite = null;
                if (type == 0) {
                    sprite = atlas.city();
                } else if (type == 1) {
                    sprite = atlas.army(kind);
                }
                if (sprite != null) {
                    spriteRect.set(cx - 8f, cy - 8f, cx + 8f, cy + 8f);
                    canvas.drawBitmap(sprite, null, spriteRect, overlayPaint);
                }

                if (type == 1) {
                    float barY = cy - 11f;
                    overlayPaint.setColor(0xff202020);
                    canvas.drawRect(cx - 6f, barY, cx + 6f, barY + 2f, overlayPaint);
                    int clampedHp = Math.max(0, Math.min(100, hp));
                    if (clampedHp > 0) {
                        overlayPaint.setColor(clampedHp > 40 ? 0xff6fdc8c : 0xffe06a5a);
                        canvas.drawRect(cx - 6f, barY,
                                cx - 6f + 12f * clampedHp / 100f, barY + 2f, overlayPaint);
                    }
                }
            }
        }
    }

    private static int ownerColor(int owner) {
        switch (owner) {
            case 0:
                return 0xff3b6fe0;
            case 1:
                return 0xffd93a3a;
            case 2:
                return 0xff44445a;
            case -1:
            default:
                return 0xffe8c52e;
        }
    }

    // ---------------------------------------------------------------- touch

    @Override
    public boolean onTouchEvent(MotionEvent event) {
        int action = event.getActionMasked();
        int index = event.getActionIndex();
        switch (action) {
            case MotionEvent.ACTION_DOWN:
                pointerId = event.getPointerId(0);
                secondPointerId = -1;
                pinching = false;
                moved = false;
                startX = lastX = event.getX(0);
                startY = lastY = event.getY(0);
                startTime = event.getEventTime();
                break;

            case MotionEvent.ACTION_POINTER_DOWN:
                if (pointerId >= 0 && secondPointerId < 0) {
                    secondPointerId = event.getPointerId(index);
                    int pi = event.findPointerIndex(pointerId);
                    int qi = event.findPointerIndex(secondPointerId);
                    if (pi >= 0 && qi >= 0) {
                        pinching = true;
                        moved = true;
                        float midX = (event.getX(pi) + event.getX(qi)) * 0.5f;
                        float midY = (event.getY(pi) + event.getY(qi)) * 0.5f;
                        pinchStartDistance = Math.max(1f, distance(event, pi, qi));
                        pinchStartScale = scale;
                        pinchAnchorX = (midX - tx) / scale;
                        pinchAnchorY = (midY - ty) / scale;
                    } else {
                        secondPointerId = -1;
                    }
                }
                break;

            case MotionEvent.ACTION_MOVE:
                if (pinching && secondPointerId >= 0) {
                    int pi = event.findPointerIndex(pointerId);
                    int qi = event.findPointerIndex(secondPointerId);
                    if (pi >= 0 && qi >= 0) {
                        float newScale = clamp(pinchStartScale * distance(event, pi, qi) / pinchStartDistance);
                        float midX = (event.getX(pi) + event.getX(qi)) * 0.5f;
                        float midY = (event.getY(pi) + event.getY(qi)) * 0.5f;
                        scale = newScale;
                        tx = midX - pinchAnchorX * newScale;
                        ty = midY - pinchAnchorY * newScale;
                        invalidate();
                    } else if (pi >= 0) {
                        pan(event, pi);
                    }
                } else {
                    int pi = event.findPointerIndex(pointerId);
                    if (pi >= 0) pan(event, pi);
                }
                break;

            case MotionEvent.ACTION_POINTER_UP:
                int liftedId = event.getPointerId(index);
                if (liftedId == pointerId) {
                    if (secondPointerId >= 0) {
                        int ni = event.findPointerIndex(secondPointerId);
                        if (ni >= 0) {
                            pointerId = secondPointerId;
                            startX = lastX = event.getX(ni);
                            startY = lastY = event.getY(ni);
                            startTime = event.getEventTime();
                            moved = true;
                        }
                    } else {
                        resetTouch();
                    }
                } else if (liftedId == secondPointerId) {
                    int pi = event.findPointerIndex(pointerId);
                    if (pi >= 0) {
                        startX = lastX = event.getX(pi);
                        startY = lastY = event.getY(pi);
                        startTime = event.getEventTime();
                        moved = true;
                    }
                }
                pinching = false;
                secondPointerId = -1;
                break;

            case MotionEvent.ACTION_UP:
                int upId = event.getPointerId(index);
                boolean isTap = upId == pointerId && !pinching && !moved
                        && (event.getEventTime() - startTime) < TAP_TIMEOUT_MS;
                if (isTap && tapListener != null && bitmap != null) {
                    float x = event.getX(index);
                    float y = event.getY(index);
                    int px = clampInt((int) Math.floor((x - tx) / scale), imageWidth);
                    int py = clampInt((int) Math.floor((y - ty) / scale), imageHeight);
                    tapListener.onTap(px, py);
                }
                resetTouch();
                break;

            case MotionEvent.ACTION_CANCEL:
                resetTouch();
                break;

            default:
                break;
        }
        return true;
    }

    private void pan(MotionEvent event, int index) {
        float x = event.getX(index);
        float y = event.getY(index);
        tx += x - lastX;
        ty += y - lastY;
        lastX = x;
        lastY = y;
        float dx = x - startX;
        float dy = y - startY;
        if (dx * dx + dy * dy > TAP_SLOP * TAP_SLOP) moved = true;
        invalidate();
    }

    private static float distance(MotionEvent event, int a, int b) {
        float dx = event.getX(a) - event.getX(b);
        float dy = event.getY(a) - event.getY(b);
        return (float) Math.sqrt(dx * dx + dy * dy);
    }

    private static float clamp(float value) {
        return Math.max(MIN_SCALE, Math.min(MAX_SCALE, value));
    }

    private static int clampInt(int value, int bound) {
        if (bound <= 0) return 0;
        return Math.max(0, Math.min(bound - 1, value));
    }

    private void resetTouch() {
        pointerId = -1;
        secondPointerId = -1;
        pinching = false;
        moved = false;
    }
}
