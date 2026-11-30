package com.kctest.game;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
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

    private final Paint bitmapPaint = new Paint();
    private final Paint ringPaint = new Paint();
    private final Paint labelPaint = new Paint();

    private Bitmap bitmap;
    private int imageWidth;
    private int imageHeight;
    private float scale = 1f;
    private float tx;
    private float ty;
    private boolean fitted;
    private int[] selection;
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
        bitmapPaint.setFilterBitmap(false);
        bitmapPaint.setDither(false);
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
    public void setFrame(int[] pixels, int w, int h, int[] sel) {
        if (pixels == null || w <= 0 || h <= 0 || pixels.length < (long) w * h) return;
        if (bitmap == null || bitmap.getWidth() != w || bitmap.getHeight() != h) {
            bitmap = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888);
            fitted = false;
        }
        bitmap.setPixels(pixels, 0, w, 0, 0, w, h);
        imageWidth = w;
        imageHeight = h;
        selection = (sel != null && sel.length >= 3) ? sel.clone() : null;
        if (!fitted && getWidth() > 0 && getHeight() > 0) fit();
        invalidate();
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
