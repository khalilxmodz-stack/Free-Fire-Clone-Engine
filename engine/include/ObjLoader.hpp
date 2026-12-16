#pragma once
#include "Math3D.hpp"
#include <android/asset_manager.h>
#include <cstdint>
#include <string>
#include <vector>

namespace ff {
struct Vec2 { float x{0.0f}; float y{0.0f}; };
struct Vertex { Vec3 position; Vec3 normal; Vec2 texCoord; };
struct ModelSection {
    uint32_t firstVertex{0};
    uint32_t vertexCount{0};
    std::string materialName;
    std::string texturePath;
};
struct ModelObject {
    std::string name;
    uint32_t firstVertex{0};
    uint32_t vertexCount{0};
    Vec3 minimum;
    Vec3 maximum;
};
struct ModelData {
    std::vector<Vertex> vertices;
    std::vector<ModelSection> sections;
    std::vector<ModelObject> objects;
    Vec3 minimum;
    Vec3 maximum;
    bool valid{false};
};
bool LoadObj(AAssetManager* assets,const std::string& assetPath,ModelData& out);
}
