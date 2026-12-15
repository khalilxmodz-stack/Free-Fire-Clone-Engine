package com.khalilxmodz.battleroyale;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Color;
import android.graphics.Typeface;
import android.view.MotionEvent;
import android.view.View;

public final class HudOverlay extends View {
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final float density;

    public HudOverlay(Context context) {
        super(context);
        density = getResources().getDisplayMetrics().density;
        setFocusable(true);
        setClickable(true);
    }

    private void circle(Canvas canvas, float x, float y, float radius, int color, Paint.Style style, float stroke) {
        paint.setColor(color);
        paint.setStyle(style);
        paint.setStrokeWidth(stroke);
        canvas.drawCircle(x, y, radius, paint);
    }

    @Override protected void onDraw(Canvas canvas) {
        super.onDraw(canvas);
        float w = getWidth(), h = getHeight();
        paint.setTypeface(Typeface.create("sans-serif-condensed", Typeface.BOLD));
        paint.setTextSize(17 * density);
        paint.setStyle(Paint.Style.FILL);
        paint.setColor(Color.WHITE);
        paint.setShadowLayer(3 * density, 1, 1, Color.BLACK);

        String state = NativeBridge.nativeHudState();
        String[] parts = state == null ? new String[0] : state.split("\\|");
        canvas.drawText("SURVIVAL  /  TRAINING ISLAND", 18 * density, 28 * density, paint);
        for (int i = 0; i < parts.length; i++) {
            canvas.drawText(parts[i], 18 * density, (52 + i * 23) * density, paint);
        }
        paint.clearShadowLayer();

        float joystickX = w * 0.16f, joystickY = h * 0.80f;
        circle(canvas, joystickX, joystickY, 54 * density, 0x55333333, Paint.Style.FILL, 1);
        circle(canvas, joystickX, joystickY, 54 * density, 0x99FFFFFF, Paint.Style.STROKE, 2 * density);
        circle(canvas, joystickX, joystickY, 22 * density, 0xAAFFFFFF, Paint.Style.FILL, 1);

        float fireX = w * 0.86f, fireY = h * 0.80f;
        circle(canvas, fireX, fireY, 37 * density, 0x99B52C24, Paint.Style.FILL, 1);
        circle(canvas, fireX, fireY, 37 * density, 0xDDFFFFFF, Paint.Style.STROKE, 2 * density);
        paint.setColor(Color.WHITE);
        paint.setTextSize(13 * density);
        paint.setTextAlign(Paint.Align.CENTER);
        canvas.drawText("FIRE", fireX, fireY + 5 * density, paint);

        float jumpX = w * 0.87f, jumpY = h * 0.55f;
        circle(canvas, jumpX, jumpY, 25 * density, 0x88777777, Paint.Style.FILL, 1);
        paint.setColor(Color.WHITE);
        canvas.drawText("JUMP", jumpX, jumpY + 5 * density, paint);

        float reloadX = w * 0.70f, reloadY = h * 0.80f;
        circle(canvas, reloadX, reloadY, 24 * density, 0x88777777, Paint.Style.FILL, 1);
        paint.setColor(Color.WHITE);
        canvas.drawText("R", reloadX, reloadY + 5 * density, paint);

        float cx = w * 0.50f, cy = h * 0.47f;
        paint.setColor(0xEEFFFFFF);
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
}
