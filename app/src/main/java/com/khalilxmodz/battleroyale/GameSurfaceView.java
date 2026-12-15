package com.khalilxmodz.battleroyale;

import android.content.Context;
import android.opengl.GLSurfaceView;
import android.util.Log;

import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

public final class GameSurfaceView extends GLSurfaceView implements GLSurfaceView.Renderer {
    private static final String TAG = "FreeFireClone";

    public GameSurfaceView(Context context) {
        super(context);
        setEGLContextClientVersion(3);
        setPreserveEGLContextOnPause(true);
        setRenderer(this);
        setRenderMode(RENDERMODE_CONTINUOUSLY);
    }

    @Override public void onSurfaceCreated(GL10 gl, EGLConfig config) {
        if (!NativeBridge.nativeInit(getContext().getAssets())) {
            Log.e(TAG, "Native game engine initialization failed.");
        }
    }

    @Override public void onSurfaceChanged(GL10 gl, int width, int height) {
        NativeBridge.nativeResize(width, height);
    }

    @Override public void onDrawFrame(GL10 gl) {
        NativeBridge.nativeFrame();
    }

    public void releaseEngine() {
        queueEvent(NativeBridge::nativeShutdown);
    }
}
