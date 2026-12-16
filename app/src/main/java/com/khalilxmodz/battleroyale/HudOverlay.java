package com.khalilxmodz.battleroyale;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.view.MotionEvent;
import android.view.View;

import java.io.InputStream;

public final class HudOverlay extends View {
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final float density;
    private Bitmap startLogo;
    private Bitmap loadingBackground;

    public HudOverlay(Context context) {
        super(context);
        density = getResources().getDisplayMetrics().density;
        setFocusable(true);
        setClickable(true);
        startLogo = loadAsset("ui/logo_kixStudio_whenstartgame.png");
        loadingBackground = loadAsset("ui/loading_background.jpeg");
    }

    private Bitmap loadAsset(String path) {
        try (InputStream stream = getContext().getAssets().open(path)) {
            return BitmapFactory.decodeStream(stream);
        } catch (Exception ignored) {
            return null;
        }
    }

    private void circle(Canvas canvas, float x, float y, float radius,
                        int color, Paint.Style style, float stroke) {
        paint.setColor(color);
        paint.setStyle(style);
        paint.setStrokeWidth(stroke);
        canvas.drawCircle(x, y, radius, paint);
    }

    private void button(Canvas canvas, float x, float y, float radius,
                        String label, int fill, float textSize) {
        circle(canvas, x, y, radius, fill, Paint.Style.FILL, 1);
        circle(canvas, x, y, radius, 0xCCFFFFFF, Paint.Style.STROKE, 1.5f * density);
        paint.setStyle(Paint.Style.FILL);
        paint.setColor(Color.WHITE);
        paint.setTextAlign(Paint.Align.CENTER);
        paint.setTextSize(textSize * density);
        paint.setTypeface(Typeface.create("sans-serif-condensed", Typeface.BOLD));
        paint.setShadowLayer(2 * density, 1, 1, Color.BLACK);
        canvas.drawText(label, x, y + 4 * density, paint);
        paint.clearShadowLayer();
    }

    @Override protected void onDraw(Canvas canvas) {
        super.onDraw(canvas);
        float w = getWidth(), h = getHeight();

        String state = NativeBridge.nativeHudState();
        if (state == null) state = "LOADING";
        if (state.startsWith("LOADING") || state.startsWith("INITIALIZING")) {
            if (loadingBackground != null) {
                paint.setAlpha(230);
                canvas.drawBitmap(loadingBackground, null, new RectF(0, 0, w, h), paint);
                paint.setAlpha(255);
            }
            paint.setColor(Color.WHITE);
            paint.setTextSize(23 * density);
            paint.setTypeface(Typeface.DEFAULT_BOLD);
            paint.setTextAlign(Paint.Align.CENTER);
            paint.setShadowLayer(4 * density, 1, 2, Color.BLACK);
            canvas.drawText("LOADING BERMUDA", w * 0.5f, h * 0.82f, paint);
            paint.clearShadowLayer();
            postInvalidateDelayed(100);
            return;
        }

        paint.setTypeface(Typeface.create("sans-serif-condensed", Typeface.BOLD));
        paint.setTextSize(16 * density);
        paint.setStyle(Paint.Style.FILL);
        paint.setColor(Color.WHITE);
        paint.setTextAlign(Paint.Align.LEFT);
        paint.setShadowLayer(3 * density, 1, 1, Color.BLACK);

        String[] parts = state.split("\\|");
        canvas.drawText("BERMUDA  /  OFFLINE BATTLE ROYALE", 18 * density, 27 * density, paint);
        for (int i = 0; i < parts.length; i++) {
            canvas.drawText(parts[i], 18 * density, (50 + i * 21) * density, paint);
        }
        paint.clearShadowLayer();

        if (startLogo != null) {
            float logoW = Math.min(110 * density, w * 0.13f);
            float logoH = logoW * startLogo.getHeight() / Math.max(1f, startLogo.getWidth());
            paint.setAlpha(225);
            canvas.drawBitmap(startLogo, null,
                    new RectF(w - logoW - 18 * density, 16 * density,
                              w - 18 * density, 16 * density + logoH), paint);
            paint.setAlpha(255);
        }

        // Left virtual joystick.
        float joystickX = w * 0.16f, joystickY = h * 0.80f;
        circle(canvas, joystickX, joystickY, 56 * density, 0x55333333, Paint.Style.FILL, 1);
        circle(canvas, joystickX, joystickY, 56 * density, 0xBFFFFFFF, Paint.Style.STROKE, 2 * density);
        circle(canvas, joystickX, joystickY, 23 * density, 0xAAFFFFFF, Paint.Style.FILL, 1);

        // Combat and movement buttons. Their hit areas match the native touch map.
        button(canvas, w * 0.86f, h * 0.80f, 38 * density, "FIRE", 0xB5B52C24, 14);
        button(canvas, w * 0.86f, h * 0.55f, 27 * density, "JUMP", 0x99777777, 11);
        button(canvas, w * 0.715f, h * 0.80f, 25 * density, "RELOAD", 0x99777777, 10);
        button(canvas, w * 0.715f, h * 0.56f, 27 * density, "GLOO", 0xAA287E91, 12);
        button(canvas, w * 0.515f, h * 0.82f, 25 * density, "SPRINT", 0x99777777, 10);
        button(canvas, w * 0.535f, h * 0.62f, 24 * density, "CROUCH", 0x99777777, 9);

        // Center reticle.
        float cx = w * 0.50f, cy = h * 0.47f;
        paint.setColor(0xF5FFFFFF);
        paint.setStrokeWidth(2 * density);
        canvas.drawLine(cx - 10 * density, cy, cx - 3 * density, cy, paint);
        canvas.drawLine(cx + 3 * density, cy, cx + 10 * density, cy, paint);
        canvas.drawLine(cx, cy - 10 * density, cx, cy - 3 * density, paint);
        canvas.drawLine(cx, cy + 3 * density, cx, cy + 10 * density, paint);

        postInvalidateDelayed(100);
    }

    @Override public boolean onTouchEvent(MotionEvent event) {
        int masked = event.getActionMasked();
        int action = masked;
        if (masked == MotionEvent.ACTION_POINTER_DOWN) action = 5;
        else if (masked == MotionEvent.ACTION_POINTER_UP) action = 6;
        else if (masked == MotionEvent.ACTION_CANCEL) action = 3;

        if (masked == MotionEvent.ACTION_MOVE) {
            for (int i = 0; i < event.getPointerCount(); i++) {
                NativeBridge.nativeTouch(2, event.getPointerId(i),
                    event.getX(i) / Math.max(1, getWidth()),
                    event.getY(i) / Math.max(1, getHeight()));
            }
        } else {
            int index = event.getActionIndex();
            NativeBridge.nativeTouch(action, event.getPointerId(index),
                event.getX(index) / Math.max(1, getWidth()),
                event.getY(index) / Math.max(1, getHeight()));
        }
        return true;
    }

    @Override protected void onDetachedFromWindow() {
        if (startLogo != null && !startLogo.isRecycled()) startLogo.recycle();
        if (loadingBackground != null && !loadingBackground.isRecycled()) loadingBackground.recycle();
        startLogo = null;
        loadingBackground = null;
        super.onDetachedFromWindow();
    }
}
