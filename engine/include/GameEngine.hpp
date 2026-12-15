#pragma once
#include <android/asset_manager.h>
#include <string>
namespace ff {
class GameRuntime {
public:
    GameRuntime();
    ~GameRuntime();
    bool Initialize(AAssetManager* assets);
    void Resize(int width,int height);
    void Update(float deltaSeconds);
    void Render();
    void Touch(int action,int pointerId,float x,float y);
    std::string HudState() const;
    void Shutdown();
private:
    struct Impl;
    Impl* impl_;
};
}
