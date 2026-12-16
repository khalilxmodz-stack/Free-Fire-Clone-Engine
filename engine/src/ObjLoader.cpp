#include "ObjLoader.hpp"
#include <algorithm>
#include <sstream>
#include <unordered_map>
#include <vector>

namespace ff {
namespace {
bool ReadAsset(AAssetManager* manager,const std::string& path,std::string& output) {
    if(!manager) return false;
    AAsset* asset=AAssetManager_open(manager,path.c_str(),AASSET_MODE_BUFFER);
    if(!asset) return false;
    const off_t length=AAsset_getLength(asset);
    if(length<=0 || length>96*1024*1024) { AAsset_close(asset); return false; }
    output.assign(static_cast<size_t>(length),'\0');
    const int bytes=AAsset_read(asset,output.data(),static_cast<size_t>(length));
    AAsset_close(asset);
    if(bytes<=0) return false;
    output.resize(static_cast<size_t>(bytes));
    return true;
}
std::string ParentPath(const std::string& path) {
    const size_t slash=path.find_last_of('/');
    return slash==std::string::npos ? std::string{} : path.substr(0,slash+1);
}
std::string JoinPath(const std::string& base,const std::string& relative) {
    if(relative.empty()) return {};
    if(relative.front()=='/') return relative.substr(1);
    return base+relative;
}
int ResolveIndex(int index,int count) {
    if(index>0) return index-1;
    if(index<0) return count+index;
    return -1;
}
struct FaceIndex { int position{-1},texCoord{-1},normal{-1}; };
FaceIndex ParseFaceIndex(const std::string& token,int positions,int texCoords,int normals) {
    FaceIndex result;
    const size_t first=token.find('/');
    const size_t last=token.rfind('/');
    const std::string p=token.substr(0,first);
    if(!p.empty()) result.position=ResolveIndex(std::stoi(p),positions);
    if(first!=std::string::npos) {
        const size_t uvEnd=last==first ? token.size() : last;
        const std::string uv=token.substr(first+1,uvEnd-first-1);
        if(!uv.empty()) result.texCoord=ResolveIndex(std::stoi(uv),texCoords);
    }
    if(last!=std::string::npos && last+1<token.size()) {
        const std::string n=token.substr(last+1);
        if(!n.empty()) result.normal=ResolveIndex(std::stoi(n),normals);
    }
    return result;
}
std::unordered_map<std::string,std::string> LoadMaterials(
        AAssetManager* assets,const std::string& directory,const std::string& mtlName) {
    std::unordered_map<std::string,std::string> result;
    if(mtlName.empty()) return result;
    std::string text;
    if(!ReadAsset(assets,JoinPath(directory,mtlName),text)) return result;
    std::istringstream input(text);
    std::string line,current;
    while(std::getline(input,line)) {
        std::istringstream row(line);
        std::string tag; row>>tag;
        if(tag=="newmtl") row>>current;
        else if(tag=="map_Kd" && !current.empty()) {
            std::string path; std::getline(row,path);
            const size_t first=path.find_first_not_of(" \t");
            if(first!=std::string::npos) result[current]=JoinPath(directory,path.substr(first));
        }
    }
    return result;
}
void CloseSection(ModelData& out,ModelSection& section) {
    section.vertexCount=static_cast<uint32_t>(out.vertices.size())-section.firstVertex;
    if(section.vertexCount) out.sections.push_back(section);
    section.firstVertex=static_cast<uint32_t>(out.vertices.size());
}
void CloseObject(ModelData& out,const std::string& name,const std::vector<Vec3>& positions,
                 size_t firstPosition,size_t firstVertex) {
    const size_t count=out.vertices.size()-firstVertex;
    if(name.empty() || count==0 || firstPosition>=positions.size()) return;
    ModelObject object;
    object.name=name;
    object.firstVertex=static_cast<uint32_t>(firstVertex);
    object.vertexCount=static_cast<uint32_t>(count);
    object.minimum=object.maximum=positions[firstPosition];
    for(size_t i=firstPosition+1;i<positions.size();++i) {
        object.minimum.x=std::min(object.minimum.x,positions[i].x);
        object.minimum.y=std::min(object.minimum.y,positions[i].y);
        object.minimum.z=std::min(object.minimum.z,positions[i].z);
        object.maximum.x=std::max(object.maximum.x,positions[i].x);
        object.maximum.y=std::max(object.maximum.y,positions[i].y);
        object.maximum.z=std::max(object.maximum.z,positions[i].z);
    }
    out.objects.push_back(object);
}
}
bool LoadObj(AAssetManager* assets,const std::string& assetPath,ModelData& out) {
    out=ModelData{};
    std::string source;
    if(!ReadAsset(assets,assetPath,source)) return false;
    std::string mtlName;
    {
        std::istringstream scan(source); std::string line;
        while(std::getline(scan,line)) {
            std::istringstream row(line); std::string tag; row>>tag;
            if(tag=="mtllib") { row>>mtlName; break; }
        }
    }
    const std::string directory=ParentPath(assetPath);
    const auto textures=LoadMaterials(assets,directory,mtlName);

    std::vector<Vec3> positions,normals;
    std::vector<Vec2> texCoords;
    std::istringstream input(source);
    std::string line,objectName,currentMaterial;
    size_t objectFirstPosition=0,objectFirstVertex=0;
    ModelSection active;
    while(std::getline(input,line)) {
        std::istringstream row(line);
        std::string tag; row>>tag;
        if(tag=="v") {
            Vec3 p; if(row>>p.x>>p.y>>p.z) positions.push_back(p);
        } else if(tag=="vt") {
            Vec2 uv; if(row>>uv.x>>uv.y) texCoords.push_back(uv);
        } else if(tag=="vn") {
            Vec3 n; if(row>>n.x>>n.y>>n.z) normals.push_back(Normalize(n));
        } else if(tag=="o" || tag=="g") {
            CloseObject(out,objectName,positions,objectFirstPosition,objectFirstVertex);
            objectName.clear(); row>>objectName;
            objectFirstPosition=positions.size();
            objectFirstVertex=out.vertices.size();
        } else if(tag=="usemtl") {
            std::string next; row>>next;
            if(next!=currentMaterial) {
                CloseSection(out,active);
                currentMaterial=next;
                active.materialName=currentMaterial;
                const auto found=textures.find(currentMaterial);
                active.texturePath=found==textures.end()?std::string{}:found->second;
            }
        } else if(tag=="f") {
            std::vector<FaceIndex> face;
            std::string item;
            while(row>>item) {
                try { face.push_back(ParseFaceIndex(item,(int)positions.size(),(int)texCoords.size(),(int)normals.size())); }
                catch(...) { face.clear(); break; }
            }
            for(size_t i=1;i+1<face.size();++i) {
                const FaceIndex tri[3]={face[0],face[i],face[i+1]};
                bool valid=true;
                for(const auto& index:tri)
                    if(index.position<0 || index.position>=(int)positions.size()) valid=false;
                if(!valid) continue;
                const Vec3 a=positions[tri[0].position],b=positions[tri[1].position],c=positions[tri[2].position];
                const Vec3 faceNormal=Normalize(Cross(b-a,c-a));
                for(const auto& index:tri) {
                    const Vec3 normal=(index.normal>=0 && index.normal<(int)normals.size())
                        ? normals[index.normal] : faceNormal;
                    const Vec2 uv=(index.texCoord>=0 && index.texCoord<(int)texCoords.size())
                        ? texCoords[index.texCoord] : Vec2{};
                    out.vertices.push_back({positions[index.position],normal,uv});
                }
            }
        }
    }
    CloseObject(out,objectName,positions,objectFirstPosition,objectFirstVertex);
    CloseSection(out,active);
    if(out.vertices.empty()) return false;

    out.minimum=out.maximum=out.vertices.front().position;
    for(const auto& vertex:out.vertices) {
        out.minimum.x=std::min(out.minimum.x,vertex.position.x);
        out.minimum.y=std::min(out.minimum.y,vertex.position.y);
        out.minimum.z=std::min(out.minimum.z,vertex.position.z);
        out.maximum.x=std::max(out.maximum.x,vertex.position.x);
        out.maximum.y=std::max(out.maximum.y,vertex.position.y);
        out.maximum.z=std::max(out.maximum.z,vertex.position.z);
    }
    out.valid=true;
    return true;
}
}
