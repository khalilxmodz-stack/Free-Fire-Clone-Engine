package com.khalilxmodz.battleroyale;

import android.content.res.AssetManager;

public final class NativeBridge {
    static {
        System.loadLibrary("freefire_native");
    }
    private NativeBridge() {}
    public static native boolean nativeInit(AssetManager assets);
    public static native void nativeResize(int width, int height);
    public static native void nativeFrame();
    public static native void nativeTouch(int action, int pointerId, float x, float y);
    public static native String nativeHudState();
    public static native void nativeShutdown();
}
