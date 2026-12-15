#include "ObjLoader.hpp"
#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

namespace ff {
namespace {
int ResolveIndex(int index, int count) {
    if (index > 0) return index-1;
    if (index < 0) return count+index;
    return -1;
}
struct FaceIndex { int position{-1}; int normal{-1}; };
FaceIndex ParseFaceIndex(const std::string& token, int positionCount, int normalCount) {
    FaceIndex result;
    const auto first=token.find('/');
    const auto last=token.rfind('/');
    const std::string p=token.substr(0,first);
    if (!p.empty()) result.position=ResolveIndex(std::stoi(p),positionCount);
    if (last!=std::string::npos && last+1<token.size()) {
        const std::string n=token.substr(last+1);
        if (!n.empty()) result.normal=ResolveIndex(std::stoi(n),normalCount);
    }
    return result;
}
}
bool LoadObj(AAssetManager* assets,const std::string& assetPath,ModelData& out) {
    if (!assets) return false;
    AAsset* asset=AAssetManager_open(assets,assetPath.c_str(),AASSET_MODE_BUFFER);
    if (!asset) return false;
    const off_t length=AAsset_getLength(asset);
    if (length<=0 || length>32*1024*1024) { AAsset_close(asset); return false; }
    std::string source(static_cast<size_t>(length),'\0');
    const int bytes=AAsset_read(asset,source.data(),static_cast<size_t>(length));
    AAsset_close(asset);
    if (bytes<=0) return false;
    source.resize(static_cast<size_t>(bytes));

    std::vector<Vec3> positions,normals;
    std::istringstream input(source);
    std::string line;
    out=ModelData{};
    while(std::getline(input,line)) {
        std::istringstream row(line);
        std::string tag; row>>tag;
        if(tag=="v") {
            Vec3 p; if(row>>p.x>>p.y>>p.z) positions.push_back(p);
        } else if(tag=="vn") {
            Vec3 n; if(row>>n.x>>n.y>>n.z) normals.push_back(Normalize(n));
        } else if(tag=="f") {
            std::vector<FaceIndex> face;
            std::string item;
            while(row>>item) {
                try { face.push_back(ParseFaceIndex(item,(int)positions.size(),(int)normals.size())); }
                catch(...) { face.clear(); break; }
            }
            for(size_t i=1;i+1<face.size();++i) {
                const FaceIndex tri[3]={face[0],face[i],face[i+1]};
                if(tri[0].position<0 || tri[1].position<0 || tri[2].position<0 ||
                   tri[0].position>=(int)positions.size() || tri[1].position>=(int)positions.size() ||
                   tri[2].position>=(int)positions.size()) continue;
                const Vec3 a=positions[tri[0].position], b=positions[tri[1].position], c=positions[tri[2].position];
                const Vec3 faceNormal=Normalize(Cross(b-a,c-a));
                for(const auto& index:tri) {
                    Vec3 normal=faceNormal;
                    if(index.normal>=0 && index.normal<(int)normals.size()) normal=normals[index.normal];
                    out.vertices.push_back({positions[index.position],normal});
                }
            }
        }
    }
    if(out.vertices.empty()) return false;
    out.minimum=out.maximum=out.vertices.front().position;
    for(const auto& v:out.vertices) {
        out.minimum.x=std::min(out.minimum.x,v.position.x);
        out.minimum.y=std::min(out.minimum.y,v.position.y);
        out.minimum.z=std::min(out.minimum.z,v.position.z);
        out.maximum.x=std::max(out.maximum.x,v.position.x);
        out.maximum.y=std::max(out.maximum.y,v.position.y);
        out.maximum.z=std::max(out.maximum.z,v.position.z);
    }
    out.valid=true;
    return true;
}
}
