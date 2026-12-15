#pragma once
#include "Math3D.hpp"
#include <android/asset_manager.h>
#include <string>
#include <vector>

namespace ff {
struct Vertex {
    Vec3 position;
    Vec3 normal;
};
struct ModelData {
    std::vector<Vertex> vertices;
    Vec3 minimum;
    Vec3 maximum;
    bool valid{false};
};
bool LoadObj(AAssetManager* assets, const std::string& assetPath, ModelData& out);
}
