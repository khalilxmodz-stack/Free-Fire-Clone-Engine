#include "GameEngine.hpp"
#include <jni.h>
#include <android/asset_manager_jni.h>
#include <chrono>
#include <memory>
#include <mutex>

namespace {
std::unique_ptr<ff::GameRuntime> g_game;
std::mutex g_mutex;
std::chrono::steady_clock::time_point g_lastFrame;
}
extern "C" JNIEXPORT jboolean JNICALL
Java_com_khalilxmodz_battleroyale_NativeBridge_nativeInit(JNIEnv* env,jclass,jobject assetManager) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_game=std::make_unique<ff::GameRuntime>();
    AAssetManager* assets=AAssetManager_fromJava(env,assetManager);
    const bool ok=g_game->Initialize(assets);
    g_lastFrame=std::chrono::steady_clock::now();
    return ok?JNI_TRUE:JNI_FALSE;
}
extern "C" JNIEXPORT void JNICALL
Java_com_khalilxmodz_battleroyale_NativeBridge_nativeResize(JNIEnv*,jclass,jint width,jint height) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if(g_game) g_game->Resize(width,height);
}
extern "C" JNIEXPORT void JNICALL
Java_com_khalilxmodz_battleroyale_NativeBridge_nativeFrame(JNIEnv*,jclass) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if(!g_game) return;
    const auto now=std::chrono::steady_clock::now();
    const float dt=std::chrono::duration<float>(now-g_lastFrame).count();
    g_lastFrame=now;
    g_game->Update(dt);
    g_game->Render();
}
extern "C" JNIEXPORT void JNICALL
Java_com_khalilxmodz_battleroyale_NativeBridge_nativeTouch(
    JNIEnv*,jclass,jint action,jint pointerId,jfloat x,jfloat y) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if(g_game) g_game->Touch(action,pointerId,x,y);
}
extern "C" JNIEXPORT jstring JNICALL
Java_com_khalilxmodz_battleroyale_NativeBridge_nativeHudState(JNIEnv* env,jclass) {
    std::lock_guard<std::mutex> lock(g_mutex);
    const std::string state=g_game?g_game->HudState():"LOADING";
    return env->NewStringUTF(state.c_str());
}
extern "C" JNIEXPORT void JNICALL
Java_com_khalilxmodz_battleroyale_NativeBridge_nativeShutdown(JNIEnv*,jclass) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if(g_game) { g_game->Shutdown(); g_game.reset(); }
}
