#include "GameEngine.hpp"
#include "GameRules.hpp"
#include "Math3D.hpp"
#include "ObjLoader.hpp"
#include "stb_image.h"

#include <GLES3/gl3.h>
#include <android/log.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <string>
#include <unordered_map>
#include <vector>

#define FF_LOGI(...) __android_log_print(ANDROID_LOG_INFO,"FreeFireClone",__VA_ARGS__)
#define FF_LOGW(...) __android_log_print(ANDROID_LOG_WARN,"FreeFireClone",__VA_ARGS__)
#define FF_LOGE(...) __android_log_print(ANDROID_LOG_ERROR,"FreeFireClone",__VA_ARGS__)

namespace ff {
namespace {
struct Vec4 { float x,y,z,w; };
struct GpuSection { GLuint texture{0}; GLint first{0}; GLsizei count{0}; };
struct GpuMesh {
    GLuint vao{0},vbo{0};
    GLsizei count{0};
    std::vector<GpuSection> sections;
};
struct Aabb {
    float minX{0},maxX{0},minY{0},maxY{0},minZ{0},maxZ{0};
};
bool SegmentIntersectsAabb(const Vec3& start,const Vec3& end,const Aabb& box) {
    const Vec3 direction=end-start;
    float low=0.001f,high=0.999f;
    const float origins[3]={start.x,start.y,start.z};
    const float deltas[3]={direction.x,direction.y,direction.z};
    const float mins[3]={box.minX,box.minY,box.minZ};
    const float maxs[3]={box.maxX,box.maxY,box.maxZ};
    for(int axis=0;axis<3;++axis) {
        if(std::fabs(deltas[axis])<0.00001f) {
            if(origins[axis]<mins[axis] || origins[axis]>maxs[axis]) return false;
            continue;
        }
        float a=(mins[axis]-origins[axis])/deltas[axis];
        float b=(maxs[axis]-origins[axis])/deltas[axis];
        if(a>b) std::swap(a,b);
        low=std::max(low,a);
        high=std::min(high,b);
        if(low>high) return false;
    }
    return true;
}
struct Bot {
    Vec3 position;
    float health{100.0f};
    float attackTimer{0.0f};
    float yaw{0.0f};
    float walkBlend{0.0f};
    bool alive{true};
};
struct PlacedGloo { Vec3 position; float yaw{0.0f}; };
struct DamagePopup { Vec3 position; int damage{0}; float life{0.95f}; bool elimination{false}; };

const char* kVertexShader=R"SHADER(#version 300 es
precision highp float;
layout(location=0) in vec3 aPosition;
layout(location=1) in vec3 aNormal;
layout(location=2) in vec2 aTexCoord;
uniform mat4 uMvp;
uniform mat4 uModel;
out vec3 vNormal;
out vec2 vTexCoord;
void main() {
    vec4 world=uModel*vec4(aPosition,1.0);
    vNormal=normalize(mat3(uModel)*aNormal);
    vTexCoord=aTexCoord;
    gl_Position=uMvp*vec4(aPosition,1.0);
}
)SHADER";

const char* kFragmentShader=R"SHADER(#version 300 es
precision mediump float;
in vec3 vNormal;
in vec2 vTexCoord;
uniform vec4 uColor;
uniform vec3 uLightDirection;
uniform sampler2D uTexture;
uniform int uHasTexture;
out vec4 fragColor;
void main() {
    vec4 base=uColor;
    if(uHasTexture==1) base*=texture(uTexture,vTexCoord);
    float diffuse=max(dot(normalize(vNormal),normalize(-uLightDirection)),0.0);
    float lighting=0.52+0.48*diffuse;
    fragColor=vec4(base.rgb*lighting,base.a);
}
)SHADER";

GLuint CompileShader(GLenum type,const char* source) {
    GLuint shader=glCreateShader(type);
    glShaderSource(shader,1,&source,nullptr);
    glCompileShader(shader);
    GLint ok=0;
    glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
    if(!ok) {
        char log[1024]{};
        glGetShaderInfoLog(shader,sizeof(log),nullptr,log);
        FF_LOGE("Shader compile failed: %s",log);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}
GLuint CreateProgram() {
    GLuint vs=CompileShader(GL_VERTEX_SHADER,kVertexShader);
    GLuint fs=CompileShader(GL_FRAGMENT_SHADER,kFragmentShader);
    if(!vs||!fs) {
        if(vs) glDeleteShader(vs);
        if(fs) glDeleteShader(fs);
        return 0;
    }
    GLuint program=glCreateProgram();
    glAttachShader(program,vs);
    glAttachShader(program,fs);
    glLinkProgram(program);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok=0;
    glGetProgramiv(program,GL_LINK_STATUS,&ok);
    if(!ok) {
        char log[1024]{};
        glGetProgramInfoLog(program,sizeof(log),nullptr,log);
        FF_LOGE("Program link failed: %s",log);
        glDeleteProgram(program);
        return 0;
    }
    return program;
}
void DestroyMesh(GpuMesh& mesh) {
    if(mesh.vbo) glDeleteBuffers(1,&mesh.vbo);
    if(mesh.vao) glDeleteVertexArrays(1,&mesh.vao);
    mesh={};
}
void UploadMesh(GpuMesh& mesh,const std::vector<Vertex>& vertices) {
    if(vertices.empty()) return;
    DestroyMesh(mesh);
    glGenVertexArrays(1,&mesh.vao);
    glGenBuffers(1,&mesh.vbo);
    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER,mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(Vertex),vertices.data(),GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,position)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,normal)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,texCoord)));
    glBindVertexArray(0);
    mesh.count=static_cast<GLsizei>(vertices.size());
}
void AddTriangle(std::vector<Vertex>& out,Vec3 a,Vec3 b,Vec3 c) {
    const Vec3 n=Normalize(Cross(b-a,c-a));
    out.push_back({a,n,{0,0}});
    out.push_back({b,n,{1,0}});
    out.push_back({c,n,{1,1}});
}
std::vector<Vertex> MakeCube() {
    std::vector<Vertex> v;
    v.reserve(36);
    const float s=0.5f;
    const Vec3 p[8]={{-s,-s,-s},{s,-s,-s},{s,s,-s},{-s,s,-s},
                     {-s,-s,s},{s,-s,s},{s,s,s},{-s,s,s}};
    const int f[6][4]={{0,3,2,1},{4,5,6,7},{0,4,7,3},{1,2,6,5},{0,1,5,4},{3,7,6,2}};
    for(const auto& face:f) {
        AddTriangle(v,p[face[0]],p[face[1]],p[face[2]]);
        AddTriangle(v,p[face[0]],p[face[2]],p[face[3]]);
    }
    return v;
}
std::vector<Vertex> MakeGround() {
    std::vector<Vertex> v;
    const Vec3 a{-55,0,-55},b{55,0,-55},c{55,0,55},d{-55,0,55};
    AddTriangle(v,a,c,b);
    AddTriangle(v,a,d,c);
    return v;
}
Mat4 BoxTransform(const Vec3& p,const Vec3& size,float yaw=0.0f) {
    return Multiply(Translation(p.x,p.y,p.z),
           Multiply(RotationY(yaw),Scaling(size.x,size.y,size.z)));
}
bool ReadAssetBytes(AAssetManager* assets,const std::string& path,std::string& bytes) {
    if(!assets) return false;
    AAsset* asset=AAssetManager_open(assets,path.c_str(),AASSET_MODE_BUFFER);
    if(!asset) return false;
    const off_t length=AAsset_getLength(asset);
    if(length<=0 || length>32*1024*1024) { AAsset_close(asset); return false; }
    bytes.assign(static_cast<size_t>(length),'\0');
    const int read=AAsset_read(asset,bytes.data(),static_cast<size_t>(length));
    AAsset_close(asset);
    if(read<=0) return false;
    bytes.resize(static_cast<size_t>(read));
    return true;
}
GLuint LoadTexture(AAssetManager* assets,const std::string& path) {
    std::string bytes;
    if(!ReadAssetBytes(assets,path,bytes)) {
        FF_LOGW("Texture not found: %s",path.c_str());
        return 0;
    }
    int width=0,height=0,channels=0;
    stbi_set_flip_vertically_on_load(1);
    stbi_uc* pixels=stbi_load_from_memory(
        reinterpret_cast<const stbi_uc*>(bytes.data()),
        static_cast<int>(bytes.size()),&width,&height,&channels,STBI_rgb_alpha);
    if(!pixels || width<=0 || height<=0) {
        FF_LOGW("Could not decode texture %s: %s",path.c_str(),stbi_failure_reason());
        if(pixels) stbi_image_free(pixels);
        return 0;
    }
    GLuint texture=0;
    glGenTextures(1,&texture);
    glBindTexture(GL_TEXTURE_2D,texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
    glBindTexture(GL_TEXTURE_2D,0);
    stbi_image_free(pixels);
    return texture;
}
void UploadModel(GpuMesh& mesh,const ModelData& model,AAssetManager* assets,
                 std::unordered_map<std::string,GLuint>& textureCache) {
    UploadMesh(mesh,model.vertices);
    for(const auto& section:model.sections) {
        GLuint texture=0;
        if(!section.texturePath.empty()) {
            auto it=textureCache.find(section.texturePath);
            if(it==textureCache.end()) {
                texture=LoadTexture(assets,section.texturePath);
                textureCache.emplace(section.texturePath,texture);
            } else texture=it->second;
        }
        mesh.sections.push_back({texture,static_cast<GLint>(section.firstVertex),
                                 static_cast<GLsizei>(section.vertexCount)});
    }
}
bool ContainsText(const std::string& value,const char* part) {
    return value.find(part)!=std::string::npos;
}
}

struct GameRuntime::Impl {
    GLuint program{0};
    GLint mvpLocation{-1},modelLocation{-1},colorLocation{-1},lightLocation{-1};
    GLint textureLocation{-1},hasTextureLocation{-1};
    AAssetManager* assets{nullptr};
    GpuMesh cube,ground,playerMesh,mapMesh,weaponMesh,glooMesh,zoneLine;
    ModelData playerData,mapData,weaponData,glooData;
    std::unordered_map<std::string,GLuint> textureCache;
    Mat4 viewProjection{Mat4::Identity()};
    int width{1},height{1};

    Vec3 player{0,0,0},velocity{0,0,0};
    float playerYaw{0},moveX{0},moveY{0},fireTimer{0},reloadTimer{0};
    float cameraPitch{0.12f},recoilPitch{0};
    float animationClock{0.0f},walkBlend{0.0f},hitMarkerTimer{0.0f};
    float health{200.0f};
    int ammo{30},kills{0};
    bool grounded{true},fireHeld{false},jumpRequested{false},gameOver{false};
    bool sprintEnabled{false},crouching{false};
    int leftPointer{-1},lookPointer{-1},firePointer{-1};
    float leftStartX{0},leftStartY{0},lastLookX{0},lastLookY{0};
    SafeZone zone{130.0f,26.0f,60.0f,0.22f};
    std::vector<Bot> bots;
    std::vector<Aabb> colliders;
    std::vector<PlacedGloo> placedGloos;
    std::vector<DamagePopup> damagePopups;

    static constexpr float kMapWorldSize=320.0f;
    static constexpr float kWorldHalfExtent=kMapWorldSize*0.5f;
    static constexpr int kTerrainResolution=224;
    std::vector<float> terrainHeights;
    float mapScale{1.0f},mapCenterX{0},mapCenterZ{0},mapYOffset{0};
    bool hasTerrain{false};
    bool initialized{false};

    void Draw(const GpuMesh& mesh,const Mat4& model,const Vec4& color,GLenum mode=GL_TRIANGLES);
    void DrawBox(const Vec3& p,const Vec3& size,const Vec4& color,float yaw=0.0f);
    void DrawModel(const GpuMesh& mesh,const Mat4& model,const Vec4& color);
    void DrawWorld();
    void DrawCharacter(const Vec3& p,float yaw,bool enemy);
    Mat4 CharacterTransform(const ModelData& data,const Vec3& p,float yaw,float targetHeight) const;
    void DrawAnimatedCharacter(const Vec3& p,float yaw,bool enemy,float blend);
    void DrawModelPart(const GpuMesh& mesh,const Mat4& model,const Vec4& color,const ModelObject& part);
    Mat4 CharacterPartTransform(const ModelObject& part,const Vec3& p,float yaw,
                                float targetHeight,float swing,float bob) const;
    void UpdateDamagePopups(float dt);
    void BuildZoneLine();
    void BuildMapPhysics();
    void BuildTerrainGrid();
    Vec3 MapToWorld(const Vec3& p) const;
    float GroundHeightAt(float x,float z) const;
    bool IsBlocked(float x,float y,float z) const;
    bool IsShotBlocked(const Vec3& start,const Vec3& end) const;
    void MovePlayer(float dt);
    void Update(float dt);
    void Render();
    void Fire();
    void Reload();
    void DeployGloo();
    void SpawnBots();
    void Touch(int action,int id,float x,float y);
    int AliveCount() const;
};

void GameRuntime::Impl::Draw(const GpuMesh& mesh,const Mat4& model,const Vec4& color,GLenum mode) {
    if(!mesh.vao || mesh.count<=0 || !program) return;
    const Mat4 mvp=Multiply(viewProjection,model);
    glUseProgram(program);
    glUniformMatrix4fv(mvpLocation,1,GL_FALSE,mvp.v);
    glUniformMatrix4fv(modelLocation,1,GL_FALSE,model.v);
    glUniform4f(colorLocation,color.x,color.y,color.z,color.w);
    glUniform3f(lightLocation,-0.35f,-1.0f,-0.25f);
    glUniform1i(hasTextureLocation,0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D,0);
    glBindVertexArray(mesh.vao);
    if(mesh.sections.empty()) {
        glDrawArrays(mode,0,mesh.count);
    } else {
        for(const auto& section:mesh.sections) {
            glUniform1i(hasTextureLocation,section.texture?1:0);
            glBindTexture(GL_TEXTURE_2D,section.texture);
            glDrawArrays(mode,section.first,section.count);
        }
    }
    glBindTexture(GL_TEXTURE_2D,0);
    glBindVertexArray(0);
}
void GameRuntime::Impl::DrawModel(const GpuMesh& mesh,const Mat4& model,const Vec4& color) {
    Draw(mesh,model,color);
}
void GameRuntime::Impl::DrawModelPart(const GpuMesh& mesh,const Mat4& model,
                                      const Vec4& color,const ModelObject& part) {
    if(!mesh.vao || part.vertexCount==0 || !program) return;
    const Mat4 mvp=Multiply(viewProjection,model);
    glUseProgram(program);
    glUniformMatrix4fv(mvpLocation,1,GL_FALSE,mvp.v);
    glUniformMatrix4fv(modelLocation,1,GL_FALSE,model.v);
    glUniform4f(colorLocation,color.x,color.y,color.z,color.w);
    glUniform3f(lightLocation,-0.35f,-1.0f,-0.25f);
    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(mesh.vao);
    const GLint partStart=static_cast<GLint>(part.firstVertex);
    const GLint partEnd=partStart+static_cast<GLint>(part.vertexCount);
    for(const auto& section:mesh.sections) {
        const GLint start=std::max(partStart,section.first);
        const GLint end=std::min(partEnd,section.first+section.count);
        if(end<=start) continue;
        glUniform1i(hasTextureLocation,section.texture?1:0);
        glBindTexture(GL_TEXTURE_2D,section.texture);
        glDrawArrays(GL_TRIANGLES,start,end-start);
    }
    glBindTexture(GL_TEXTURE_2D,0);
    glBindVertexArray(0);
}
Mat4 RotationX(float angle) {
    Mat4 r=Mat4::Identity();
    const float c=std::cos(angle),s=std::sin(angle);
    r.v[5]=c; r.v[6]=s; r.v[9]=-s; r.v[10]=c;
    return r;
}
Mat4 GameRuntime::Impl::CharacterPartTransform(const ModelObject& part,const Vec3& p,
                                               float yaw,float targetHeight,
                                               float swing,float bob) const {
    const float h=std::max(0.001f,playerData.maximum.y-playerData.minimum.y);
    const float scale=targetHeight/h;
    const float cx=(playerData.minimum.x+playerData.maximum.x)*0.5f;
    const float cz=(playerData.minimum.z+playerData.maximum.z)*0.5f;
    const Vec3 pivot{
        (part.minimum.x+part.maximum.x)*0.5f-cx,
        part.maximum.y-playerData.minimum.y,
        (part.minimum.z+part.maximum.z)*0.5f-cz};
    const Mat4 pivotRotation=Multiply(Translation(pivot.x,pivot.y,pivot.z),
        Multiply(RotationX(swing),Translation(-pivot.x,-pivot.y,-pivot.z)));
    return Multiply(Translation(p.x,p.y+bob,p.z),
        Multiply(RotationY(yaw),Multiply(Scaling(scale,scale,scale),
        Multiply(pivotRotation,Translation(-cx,-playerData.minimum.y,-cz)))));
}
void GameRuntime::Impl::DrawAnimatedCharacter(const Vec3& p,float yaw,bool enemy,float blend) {
    if(!playerMesh.vao || playerData.objects.empty()) {
        DrawCharacter(p,yaw,enemy);
        return;
    }
    const float phase=animationClock*8.5f+(enemy?0.9f:0.0f);
    const float bob=std::fabs(std::sin(phase*2.0f))*0.045f*blend;
    const Vec4 tint=enemy?Vec4{0.92f,0.78f,0.78f,1}:Vec4{1,1,1,1};
    for(size_t i=0;i<playerData.objects.size();++i) {
        const auto& part=playerData.objects[i];
        const float partHeight=part.maximum.y-part.minimum.y;
        const float partWidth=std::max(part.maximum.x-part.minimum.x,
                                       part.maximum.z-part.minimum.z);
        float swing=0.0f;
        if(partHeight>0.34f && partWidth<0.42f) {
            swing=std::sin(phase+(i%2==0?0.0f:kPi))*0.43f*blend;
        }
        const Mat4 model=CharacterPartTransform(part,p,yaw,1.48f,swing,bob);
        DrawModelPart(playerMesh,model,tint,part);
    }
}
void GameRuntime::Impl::DrawBox(const Vec3& p,const Vec3& size,const Vec4& color,float yaw) {
    Draw(cube,BoxTransform(p,size,yaw),color);
}
Mat4 GameRuntime::Impl::CharacterTransform(const ModelData& data,const Vec3& p,float yaw,float targetHeight) const {
    const float height=std::max(0.001f,data.maximum.y-data.minimum.y);
    const float scale=targetHeight/height;
    const float cx=(data.minimum.x+data.maximum.x)*0.5f;
    const float cz=(data.minimum.z+data.maximum.z)*0.5f;
    return Multiply(Translation(p.x,p.y,p.z),
        Multiply(RotationY(yaw),Multiply(Scaling(scale,scale,scale),
        Translation(-cx,-data.minimum.y,-cz))));
}
void GameRuntime::Impl::DrawCharacter(const Vec3& p,float yaw,bool enemy) {
    if(playerMesh.vao) {
        DrawModel(playerMesh,CharacterTransform(playerData,p,yaw,1.48f),
                  enemy?Vec4{0.92f,0.78f,0.78f,1}:Vec4{1,1,1,1});
        return;
    }
    const Vec4 shirt=enemy?Vec4{0.67f,0.19f,0.16f,1}:Vec4{0.12f,0.29f,0.42f,1};
    const Vec4 pants=enemy?Vec4{0.20f,0.23f,0.26f,1}:Vec4{0.16f,0.19f,0.22f,1};
    DrawBox({p.x,p.y+1.10f,p.z},{0.58f,0.82f,0.34f},shirt,yaw);
    DrawBox({p.x,p.y+1.78f,p.z},{0.34f,0.34f,0.34f},{0.72f,0.55f,0.40f,1},yaw);
    const Vec3 forward{std::sin(yaw),0,-std::cos(yaw)};
    const Vec3 right{std::cos(yaw),0,std::sin(yaw)};
    for(int side=-1;side<=1;side+=2) {
        DrawBox(p+right*(0.17f*side)+Vec3{0,0.48f,0},{0.20f,0.70f,0.22f},pants,yaw);
        DrawBox(p+right*(0.39f*side)+Vec3{0,1.12f,0},{0.18f,0.66f,0.19f},shirt,yaw);
    }
    DrawBox(p+forward*0.34f+Vec3{0,1.28f,0},{0.16f,0.15f,0.68f},{0.12f,0.13f,0.15f,1},yaw);
}
Vec3 GameRuntime::Impl::MapToWorld(const Vec3& p) const {
    return {(p.x-mapCenterX)*mapScale,
            p.y*mapScale+mapYOffset,
            (p.z-mapCenterZ)*mapScale};
}
void GameRuntime::Impl::BuildMapPhysics() {
    colliders.clear();
    terrainHeights.assign(kTerrainResolution*kTerrainResolution,-10000.0f);
    hasTerrain=false;
    if(!mapData.valid) return;
    const float sx=mapData.maximum.x-mapData.minimum.x;
    const float sz=mapData.maximum.z-mapData.minimum.z;
    const float extent=std::max(1.0f,std::max(sx,sz));
    mapScale=kMapWorldSize/extent;
    mapCenterX=(mapData.minimum.x+mapData.maximum.x)*0.5f;
    mapCenterZ=(mapData.minimum.z+mapData.maximum.z)*0.5f;
    mapYOffset=-mapData.minimum.y*mapScale;

    for(const auto& object:mapData.objects) {
        const bool terrain=ContainsText(object.name,"Terrain") || ContainsText(object.name,"Road");
        const bool solid=ContainsText(object.name,"Building") ||
                         ContainsText(object.name,"RockWall") ||
                         ContainsText(object.name,"Stone_Bridge");
        if(terrain) hasTerrain=true;
        if(solid) {
            const Vec3 lo=MapToWorld(object.minimum);
            const Vec3 hi=MapToWorld(object.maximum);
            colliders.push_back({lo.x,hi.x,lo.y,hi.y,lo.z,hi.z});
        }
    }
    BuildTerrainGrid();
}
void GameRuntime::Impl::BuildTerrainGrid() {
    if(!mapData.valid || !hasTerrain) return;
    constexpr float worldMin=-kWorldHalfExtent;
    constexpr float worldSize=kMapWorldSize;
    const float cell=worldSize/static_cast<float>(kTerrainResolution);

    for(const auto& object:mapData.objects) {
        if(!(ContainsText(object.name,"Terrain") || ContainsText(object.name,"Road"))) continue;
        const size_t begin=object.firstVertex;
        const size_t end=std::min(mapData.vertices.size(),begin+object.vertexCount);
        for(size_t i=begin;i+2<end;i+=3) {
            const Vec3 a=MapToWorld(mapData.vertices[i].position);
            const Vec3 b=MapToWorld(mapData.vertices[i+1].position);
            const Vec3 c=MapToWorld(mapData.vertices[i+2].position);
            const Vec3 normal=Normalize(Cross(b-a,c-a));
            if(normal.y<0.48f) continue;
            const float denominator=(b.z-c.z)*(a.x-c.x)+(c.x-b.x)*(a.z-c.z);
            if(std::fabs(denominator)<0.00001f) continue;
            const int minX=std::max(0,static_cast<int>(std::floor((std::min({a.x,b.x,c.x})-worldMin)/cell)));
            const int maxX=std::min(kTerrainResolution-1,static_cast<int>(std::floor((std::max({a.x,b.x,c.x})-worldMin)/cell)));
            const int minZ=std::max(0,static_cast<int>(std::floor((std::min({a.z,b.z,c.z})-worldMin)/cell)));
            const int maxZ=std::min(kTerrainResolution-1,static_cast<int>(std::floor((std::max({a.z,b.z,c.z})-worldMin)/cell)));
            for(int z=minZ;z<=maxZ;++z) {
                const float pz=worldMin+(static_cast<float>(z)+0.5f)*cell;
                for(int x=minX;x<=maxX;++x) {
                    const float px=worldMin+(static_cast<float>(x)+0.5f)*cell;
                    const float u=((b.z-c.z)*(px-c.x)+(c.x-b.x)*(pz-c.z))/denominator;
                    const float v=((c.z-a.z)*(px-c.x)+(a.x-c.x)*(pz-c.z))/denominator;
                    const float w=1.0f-u-v;
                    if(u>=-0.001f && v>=-0.001f && w>=-0.001f) {
                        const float height=u*a.y+v*b.y+w*c.y;
                        float& current=terrainHeights[static_cast<size_t>(z)*kTerrainResolution+x];
                        current=std::max(current,height);
                    }
                }
            }
        }
    }
}
float GameRuntime::Impl::GroundHeightAt(float x,float z) const {
    if(!hasTerrain || terrainHeights.empty()) return 0.0f;
    const float gx=Clamp((x+kWorldHalfExtent)/kMapWorldSize*
                         static_cast<float>(kTerrainResolution)-0.5f,
                         0.0f,static_cast<float>(kTerrainResolution-1));
    const float gz=Clamp((z+kWorldHalfExtent)/kMapWorldSize*
                         static_cast<float>(kTerrainResolution)-0.5f,
                         0.0f,static_cast<float>(kTerrainResolution-1));
    const int x0=static_cast<int>(std::floor(gx)),z0=static_cast<int>(std::floor(gz));
    const int x1=std::min(kTerrainResolution-1,x0+1),z1=std::min(kTerrainResolution-1,z0+1);
    const float tx=gx-static_cast<float>(x0),tz=gz-static_cast<float>(z0);
    const float values[4]={
        terrainHeights[static_cast<size_t>(z0)*kTerrainResolution+x0],
        terrainHeights[static_cast<size_t>(z0)*kTerrainResolution+x1],
        terrainHeights[static_cast<size_t>(z1)*kTerrainResolution+x0],
        terrainHeights[static_cast<size_t>(z1)*kTerrainResolution+x1]};
    const float weights[4]={(1-tx)*(1-tz),tx*(1-tz),(1-tx)*tz,tx*tz};
    float sum=0.0f,totalWeight=0.0f;
    for(int i=0;i<4;++i) if(values[i]>-9999.0f) {
        sum+=values[i]*weights[i]; totalWeight+=weights[i];
    }
    return totalWeight>0.0001f?sum/totalWeight:0.0f;
}
bool GameRuntime::Impl::IsBlocked(float x,float y,float z) const {
    constexpr float radius=0.30f;
    constexpr float capsuleHeight=1.46f;
    auto overlaps=[&](const Aabb& box) {
        return x+radius>box.minX && x-radius<box.maxX &&
               y+capsuleHeight>box.minY && y<box.maxY &&
               z+radius>box.minZ && z-radius<box.maxZ;
    };
    for(const auto& box:colliders) if(overlaps(box)) return true;
    for(const auto& wall:placedGloos) {
        const Vec3 f{std::sin(wall.yaw),0,-std::cos(wall.yaw)};
        const Vec3 r{std::cos(wall.yaw),0,std::sin(wall.yaw)};
        const Vec3 d=Vec3{x-wall.position.x,0,z-wall.position.z};
        const float alongF=std::fabs(Dot(d,f));
        const float alongR=std::fabs(Dot(d,r));
        if(alongF<0.50f+radius && alongR<1.55f+radius &&
           y+capsuleHeight>wall.position.y && y<wall.position.y+2.45f) return true;
    }
    return false;
}
void GameRuntime::Impl::DrawWorld() {
    if(mapMesh.vao) {
        const Mat4 model=Multiply(Translation(0.0f,mapYOffset,0.0f),
            Multiply(Scaling(mapScale,mapScale,mapScale),Translation(-mapCenterX,0,-mapCenterZ)));
        DrawModel(mapMesh,model,{1,1,1,1});
    } else {
        Draw(ground,Mat4::Identity(),{0.24f,0.43f,0.21f,1});
        const Vec4 wall{0.62f,0.55f,0.43f,1},roof{0.40f,0.27f,0.21f,1};
        DrawBox({-12,1.5f,-10},{7,3,6},wall);
        DrawBox({-12,3.25f,-10},{7.4f,0.5f,6.4f},roof);
        DrawBox({13,1.3f,-16},{6,2.6f,7},{0.70f,0.62f,0.47f,1});
        DrawBox({13,2.8f,-16},{6.4f,0.4f,7.4f},roof);
        DrawBox({17,1.2f,12},{8,2.4f,5},{0.58f,0.60f,0.53f,1});
        DrawBox({17,2.55f,12},{8.4f,0.4f,5.4f},roof);
        const Vec3 trees[]={{-25,0,-22},{-30,0,8},{-22,0,27},{26,0,-25},{31,0,4},{-3,0,30},{28,0,27}};
        for(const auto& t:trees) {
            DrawBox(t+Vec3{0,1.1f,0},{0.55f,2.2f,0.55f},{0.30f,0.20f,0.12f,1});
            DrawBox(t+Vec3{0,2.8f,0},{2,2.3f,2},{0.16f,0.39f,0.18f,1});
        }
    }
    for(const auto& wall:placedGloos) {
        if(glooMesh.vao) {
            const Mat4 model=CharacterTransform(glooData,wall.position,wall.yaw,2.45f);
            DrawModel(glooMesh,model,{1,1,1,1});
        } else {
            DrawBox(wall.position+Vec3{0,1.2f,0},{3.1f,2.4f,0.45f},{0.30f,0.72f,0.82f,0.85f},wall.yaw);
        }
    }
}
void GameRuntime::Impl::BuildZoneLine() {
    std::vector<Vertex> ring;
    constexpr int segments=96;
    for(int i=0;i<segments;++i) {
        const float a=2.0f*kPi*static_cast<float>(i)/segments;
        ring.push_back({{std::cos(a),0.025f,std::sin(a)},{0,1,0},{0,0}});
    }
    UploadMesh(zoneLine,ring);
}
void GameRuntime::Impl::SpawnBots() {
    bots.clear();
    const Vec3 points[]={{70,0,40},{-88,0,-73},{100,0,-50},
                         {-105,0,45},{22,0,112},{-112,0,-38}};
    for(const auto& p:points) {
        Vec3 spawn=p;
        spawn.y=GroundHeightAt(spawn.x,spawn.z);
        bots.push_back({spawn,100.0f,1.0f,0.0f,0.0f,true});
    }
}
int GameRuntime::Impl::AliveCount() const {
    int count=1;
    for(const auto& bot:bots) if(bot.alive) ++count;
    return count;
}
void GameRuntime::Impl::Reload() {
    if(ammo<30 && reloadTimer<=0.0f && !gameOver) reloadTimer=1.35f;
}
void GameRuntime::Impl::DeployGloo() {
    if(gameOver || placedGloos.size()>=3) return;
    const Vec3 forward{std::sin(playerYaw),0,-std::cos(playerYaw)};
    const Vec3 position=player+forward*3.1f;
    const float ground=GroundHeightAt(position.x,position.z);
    if(IsBlocked(position.x,ground,position.z)) return;
    placedGloos.push_back({{position.x,ground,position.z},playerYaw});
}
void GameRuntime::Impl::Fire() {
    if(gameOver || reloadTimer>0.0f || ammo<=0) return;
    --ammo;
    recoilPitch=std::min(0.12f,recoilPitch+0.022f);
    const float pitch=cameraPitch+recoilPitch;
    const Vec3 forward{std::sin(playerYaw)*std::cos(pitch),std::sin(pitch),
                       -std::cos(playerYaw)*std::cos(pitch)};
    const float moving=std::min(1.0f,std::sqrt(velocity.x*velocity.x+velocity.z*velocity.z)/6.0f);
    const float threshold=0.996f-moving*0.012f;
    int best=-1;
    float bestDistance=155.0f;
    const Vec3 origin=player+Vec3{0,crouching?1.05f:1.38f,0};
    for(size_t i=0;i<bots.size();++i) {
        if(!bots[i].alive) continue;
        const Vec3 target=bots[i].position+Vec3{0,1.12f,0};
        const Vec3 to=target-origin;
        const float distance=Length(to);
        if(distance>bestDistance || distance<0.01f) continue;
        if(IsShotBlocked(origin,target)) continue;
        if(Dot(Normalize(to),forward)>threshold) {
            best=static_cast<int>(i);
            bestDistance=distance;
        }
    }
    if(best>=0) {
        const float damage=bestDistance<25.0f?34.0f:27.0f;
        bots[best].health-=damage;
        const bool eliminated=bots[best].health<=0.0f;
        damagePopups.push_back({bots[best].position+Vec3{0,2.05f,0},
                                static_cast<int>(std::round(damage)),0.95f,eliminated});
        if(damagePopups.size()>12) damagePopups.erase(damagePopups.begin());
        hitMarkerTimer=0.18f;
        if(eliminated) {
            bots[best].alive=false;
            ++kills;
        }
    }
}
bool GameRuntime::Impl::IsShotBlocked(const Vec3& start,const Vec3& end) const {
    for(const auto& box:colliders)
        if(SegmentIntersectsAabb(start,end,box)) return true;
    for(const auto& wall:placedGloos) {
        const float halfX=1.55f*std::fabs(std::cos(wall.yaw))+0.50f*std::fabs(std::sin(wall.yaw));
        const float halfZ=1.55f*std::fabs(std::sin(wall.yaw))+0.50f*std::fabs(std::cos(wall.yaw));
        const Aabb box{wall.position.x-halfX,wall.position.x+halfX,
                       wall.position.y,wall.position.y+2.45f,
                       wall.position.z-halfZ,wall.position.z+halfZ};
        if(SegmentIntersectsAabb(start,end,box)) return true;
    }
    return false;
}
void GameRuntime::Impl::UpdateDamagePopups(float dt) {
    for(auto& popup:damagePopups) {
        popup.life-=dt;
        popup.position.y+=0.62f*dt;
    }
    damagePopups.erase(std::remove_if(damagePopups.begin(),damagePopups.end(),
        [](const DamagePopup& p){return p.life<=0.0f;}),damagePopups.end());
}
void GameRuntime::Impl::MovePlayer(float dt) {
    if(jumpRequested && grounded && !gameOver && !crouching) {
        velocity.y=6.2f;
        grounded=false;
    }
    jumpRequested=false;

    const Vec3 forward{std::sin(playerYaw),0,-std::cos(playerYaw)};
    const Vec3 right{std::cos(playerYaw),0,std::sin(playerYaw)};
    Vec3 desired=right*moveX+forward*moveY;
    if(Length(desired)>1.0f) desired=Normalize(desired);

    const float maxSpeed=crouching?1.65f:(sprintEnabled?6.8f:4.8f);
    const Vec3 target=desired*maxSpeed;
    const float acceleration=grounded?22.0f:7.5f;
    velocity.x+=Clamp(target.x-velocity.x,-acceleration*dt,acceleration*dt);
    velocity.z+=Clamp(target.z-velocity.z,-acceleration*dt,acceleration*dt);
    if(Length(desired)<0.01f && grounded) {
        velocity.x*=std::max(0.0f,1.0f-10.0f*dt);
        velocity.z*=std::max(0.0f,1.0f-10.0f*dt);
    }
    if(gameOver) {
        velocity.x*=std::max(0.0f,1.0f-8.0f*dt);
        velocity.z*=std::max(0.0f,1.0f-8.0f*dt);
    }

    const float bodyY=player.y;
    float nextX=Clamp(player.x+velocity.x*dt,-148.0f,148.0f);
    const float nextGroundX=GroundHeightAt(nextX,player.z);
    const bool steepStepX=grounded && nextGroundX>player.y+0.55f;
    if(!steepStepX && !IsBlocked(nextX,bodyY,player.z)) player.x=nextX;
    else velocity.x=0.0f;

    float nextZ=Clamp(player.z+velocity.z*dt,-148.0f,148.0f);
    const float nextGroundZ=GroundHeightAt(player.x,nextZ);
    const bool steepStepZ=grounded && nextGroundZ>player.y+0.55f;
    if(!steepStepZ && !IsBlocked(player.x,bodyY,nextZ)) player.z=nextZ;
    else velocity.z=0.0f;

    const float ground=GroundHeightAt(player.x,player.z);
    if(grounded) {
        if(ground<=player.y+0.55f && ground>=player.y-0.80f) {
            player.y=ground;
        } else if(player.y>ground+0.80f) {
            grounded=false;
        }
    }
    if(!grounded) {
        velocity.y-=15.5f*dt;
        player.y+=velocity.y*dt;
        if(player.y<=ground) {
            player.y=ground;
            velocity.y=0.0f;
            grounded=true;
        }
    }
}
void GameRuntime::Impl::Update(float dt) {
    if(!initialized) return;
    dt=Clamp(dt,0.0f,0.05f);
    zone.Update(dt);
    recoilPitch=std::max(0.0f,recoilPitch-0.15f*dt);
    if(reloadTimer>0.0f) {
        reloadTimer-=dt;
        if(reloadTimer<=0.0f) { reloadTimer=0.0f; ammo=30; }
    }
    animationClock+=dt;
    const float horizontalSpeed=std::sqrt(velocity.x*velocity.x+velocity.z*velocity.z);
    walkBlend+=Clamp((std::min(1.0f,horizontalSpeed/4.0f)-walkBlend)*dt*8.0f,-1.0f,1.0f);
    hitMarkerTimer=std::max(0.0f,hitMarkerTimer-dt);
    UpdateDamagePopups(dt);
    MovePlayer(dt);
    if(!zone.Contains(player.x,player.z))
        health-=zone.DamagePerSecond(player.x,player.z)*dt;

    for(auto& bot:bots) {
        if(!bot.alive || gameOver) continue;
        Vec3 toward=player-bot.position;
        toward.y=0;
        const float distance=Length(toward);
        bot.attackTimer-=dt;
        if(distance>0.001f) bot.yaw=std::atan2(toward.x,-toward.z);
        const float botMoving=(distance>3.0f && distance<125.0f)?1.0f:0.0f;
        bot.walkBlend+=Clamp((botMoving-bot.walkBlend)*dt*6.0f,-1.0f,1.0f);
        if(distance>3.0f && distance<125.0f) {
            const Vec3 direction=Normalize(toward);
            const float nx=bot.position.x+direction.x*2.0f*dt;
            const float nz=bot.position.z+direction.z*2.0f*dt;
            if(!IsBlocked(nx,GroundHeightAt(nx,nz),nz)) {
                bot.position.x=nx;
                bot.position.z=nz;
            }
        }
        bot.position.y=GroundHeightAt(bot.position.x,bot.position.z);
        if(distance<38.0f && bot.attackTimer<=0.0f) {
            const Vec3 botEye=bot.position+Vec3{0,1.15f,0};
            const Vec3 playerEye=player+Vec3{0,crouching?0.95f:1.30f,0};
            if(!IsShotBlocked(botEye,playerEye))
                health-=distance<3.0f?5.0f:3.0f;
            bot.attackTimer=distance<3.0f?0.65f:1.25f;
        }
    }
    if(fireHeld) {
        fireTimer-=dt;
        if(fireTimer<=0.0f) {
            if(ammo==0) Reload();
            else { Fire(); fireTimer=0.145f; }
        }
    }
    if(health<=0.0f || AliveCount()==1) gameOver=true;
}
void GameRuntime::Impl::Touch(int action,int id,float x,float y) {
    const bool down=(action==0 || action==5);
    const bool up=(action==1 || action==3 || action==6);
    if(down) {
        if(x<0.42f && y>0.52f && leftPointer<0) {
            leftPointer=id;
            leftStartX=x; leftStartY=y;
            moveX=moveY=0;
        } else if(x>0.80f && y>0.70f && firePointer<0) {
            firePointer=id; fireHeld=true;
        } else if(x>0.80f && y>0.43f && y<=0.68f) {
            jumpRequested=true;
        } else if(x>0.64f && x<0.79f && y>0.72f) {
            Reload();
        } else if(x>0.64f && x<0.79f && y>0.44f && y<=0.69f) {
            DeployGloo();
        } else if(x>0.42f && x<0.59f && y>0.74f) {
            sprintEnabled=!sprintEnabled;
        } else if(x>0.45f && x<0.61f && y>0.52f && y<=0.70f) {
            crouching=!crouching;
        } else if(x>0.42f && lookPointer<0) {
            lookPointer=id; lastLookX=x; lastLookY=y;
        }
    } else if(action==2) {
        if(id==leftPointer) {
            moveX=Clamp((x-leftStartX)*3.2f,-1.0f,1.0f);
            moveY=Clamp((leftStartY-y)*3.2f,-1.0f,1.0f);
        } else if(id==lookPointer) {
            playerYaw-=Clamp(x-lastLookX,-0.18f,0.18f)*4.5f;
            cameraPitch=Clamp(cameraPitch+(y-lastLookY)*1.05f,-0.22f,0.42f);
            lastLookX=x; lastLookY=y;
        }
    }
    if(up) {
        if(id==leftPointer) { leftPointer=-1; moveX=moveY=0; }
        if(id==lookPointer) lookPointer=-1;
        if(id==firePointer) { firePointer=-1; fireHeld=false; }
    }
}
void GameRuntime::Impl::Render() {
    if(!initialized || !program) return;
    glViewport(0,0,width,height);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glClearColor(0.43f,0.68f,0.86f,1.0f);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);

    const float pitch=cameraPitch+recoilPitch*0.35f;
    const Vec3 forward{std::sin(playerYaw)*std::cos(pitch),std::sin(pitch),
                       -std::cos(playerYaw)*std::cos(pitch)};
    const Vec3 eye=player-forward*7.4f+Vec3{0,3.0f+(crouching?-0.42f:0.0f),0};
    const Vec3 target=player+Vec3{0,crouching?0.86f:1.08f,0}+forward*0.75f;
    const Mat4 projection=Perspective(Radians(58.0f),static_cast<float>(width)/std::max(1,height),0.1f,420.0f);
    const Mat4 view=LookAt(eye,target,{0,1,0});
    viewProjection=Multiply(projection,view);

    DrawWorld();
    for(const auto& bot:bots) if(bot.alive)
        DrawAnimatedCharacter(bot.position,bot.yaw,true,bot.walkBlend);
    DrawAnimatedCharacter(player,playerYaw,false,walkBlend);

    if(weaponMesh.vao) {
        const Vec3 right{std::cos(playerYaw),0,std::sin(playerYaw)};
        const Vec3 weaponPosition=player+Vec3{0,crouching?1.12f:1.34f,0}+
                                  forward*0.40f+right*0.23f;
        const float ex=weaponData.maximum.x-weaponData.minimum.x;
        const float ey=weaponData.maximum.y-weaponData.minimum.y;
        const float ez=weaponData.maximum.z-weaponData.minimum.z;
        const float dimension=std::max(0.001f,std::max(ex,std::max(ey,ez)));
        const float scale=0.72f/dimension;
        const Vec3 center{(weaponData.minimum.x+weaponData.maximum.x)*0.5f,
                          (weaponData.minimum.y+weaponData.maximum.y)*0.5f,
                          (weaponData.minimum.z+weaponData.maximum.z)*0.5f};
        const Mat4 transform=Multiply(Translation(weaponPosition.x,weaponPosition.y,weaponPosition.z),
            Multiply(RotationY(playerYaw+kPi*0.5f),
            Multiply(Scaling(scale,scale,scale),Translation(-center.x,-center.y,-center.z))));
        DrawModel(weaponMesh,transform,{1,1,1,1});
    }
    if(zoneLine.vao) {
        const Mat4 ring=Multiply(Translation(zone.CenterX(),0.08f,zone.CenterZ()),
                                  Scaling(zone.Radius(),1.0f,zone.Radius()));
        Draw(zoneLine,ring,{0.08f,0.68f,1.0f,0.95f},GL_LINE_LOOP);
    }
    glDisable(GL_BLEND);
}

GameRuntime::GameRuntime() : impl_(new Impl()) {}
GameRuntime::~GameRuntime() { Shutdown(); delete impl_; }
bool GameRuntime::Initialize(AAssetManager* assets) {
    if(!impl_) return false;
    impl_->assets=assets;
    impl_->program=CreateProgram();
    if(!impl_->program) return false;
    impl_->mvpLocation=glGetUniformLocation(impl_->program,"uMvp");
    impl_->modelLocation=glGetUniformLocation(impl_->program,"uModel");
    impl_->colorLocation=glGetUniformLocation(impl_->program,"uColor");
    impl_->lightLocation=glGetUniformLocation(impl_->program,"uLightDirection");
    impl_->textureLocation=glGetUniformLocation(impl_->program,"uTexture");
    impl_->hasTextureLocation=glGetUniformLocation(impl_->program,"uHasTexture");
    glUseProgram(impl_->program);
    glUniform1i(impl_->textureLocation,0);

    UploadMesh(impl_->cube,MakeCube());
    UploadMesh(impl_->ground,MakeGround());
    impl_->BuildZoneLine();
    if(assets) {
        if(LoadObj(assets,"models/player.obj",impl_->playerData)) {
            UploadModel(impl_->playerMesh,impl_->playerData,assets,impl_->textureCache);
            FF_LOGI("Loaded Bunny character: %zu vertices, %zu material sections",
                    impl_->playerData.vertices.size(),impl_->playerData.sections.size());
        } else FF_LOGW("Player OBJ missing; using temporary character");
        if(LoadObj(assets,"models/map.obj",impl_->mapData)) {
            UploadModel(impl_->mapMesh,impl_->mapData,assets,impl_->textureCache);
            impl_->BuildMapPhysics();
            FF_LOGI("Loaded Bermuda map: %zu vertices, %zu objects, %zu materials",
                    impl_->mapData.vertices.size(),impl_->mapData.objects.size(),impl_->mapData.sections.size());
        } else FF_LOGW("Map OBJ missing; using temporary training map");
        if(LoadObj(assets,"models/ak47.obj",impl_->weaponData)) {
            UploadModel(impl_->weaponMesh,impl_->weaponData,assets,impl_->textureCache);
            FF_LOGI("Loaded AK47 weapon model");
        }
        if(LoadObj(assets,"models/gloo_wall.obj",impl_->glooData)) {
            UploadModel(impl_->glooMesh,impl_->glooData,assets,impl_->textureCache);
            FF_LOGI("Loaded Gloo Wall deployable model");
        }
    }
    impl_->player.y=impl_->GroundHeightAt(impl_->player.x,impl_->player.z);
    impl_->SpawnBots();
    impl_->initialized=true;
    FF_LOGI("Game runtime ready. Textures: %zu",impl_->textureCache.size());
    return true;
}
void GameRuntime::Resize(int width,int height) {
    if(!impl_) return;
    impl_->width=std::max(1,width);
    impl_->height=std::max(1,height);
}
void GameRuntime::Update(float deltaSeconds) { if(impl_) impl_->Update(deltaSeconds); }
void GameRuntime::Render() { if(impl_) impl_->Render(); }
void GameRuntime::Touch(int action,int pointerId,float x,float y) {
    if(impl_) impl_->Touch(action,pointerId,x,y);
}
std::string GameRuntime::HudState() const {
    if(!impl_) return "INITIALIZING|";
    char text[160]{};
    std::snprintf(text,sizeof(text),"ALIVE %d|KILLS %d|AK47 %02d/30|HP %d|ZONE %.0f|GLOO %d/3",
        impl_->AliveCount(),impl_->kills,impl_->ammo,
        static_cast<int>(std::max(0.0f,impl_->health)),
        impl_->zone.Radius(),3-static_cast<int>(impl_->placedGloos.size()));
    if(impl_->gameOver) {
        char status[160]{};
        std::snprintf(status,sizeof(status),"%s|%s",
            impl_->health>0?"VICTORY":"ELIMINATED",text);
        std::snprintf(text,sizeof(text),"%s",status);
    }
    std::string output=text;
    for(const auto& popup:impl_->damagePopups) {
        const float x=popup.position.x,y=popup.position.y,z=popup.position.z;
        const float clipX=impl_->viewProjection.v[0]*x+impl_->viewProjection.v[4]*y+
                         impl_->viewProjection.v[8]*z+impl_->viewProjection.v[12];
        const float clipY=impl_->viewProjection.v[1]*x+impl_->viewProjection.v[5]*y+
                         impl_->viewProjection.v[9]*z+impl_->viewProjection.v[13];
        const float clipW=impl_->viewProjection.v[3]*x+impl_->viewProjection.v[7]*y+
                         impl_->viewProjection.v[11]*z+impl_->viewProjection.v[15];
        if(clipW<=0.05f) continue;
        const float sx=(clipX/clipW+1.0f)*0.5f;
        const float sy=(1.0f-clipY/clipW)*0.5f;
        if(sx<0.02f || sx>0.98f || sy<0.05f || sy>0.95f) continue;
        const int alpha=static_cast<int>(255.0f*Clamp(popup.life/0.95f,0.0f,1.0f));
        char hit[96]{};
        std::snprintf(hit,sizeof(hit),"|HIT,%d,%.4f,%.4f,%d,%d",
                      popup.damage,sx,sy,alpha,popup.elimination?1:0);
        output+=hit;
    }
    if(impl_->hitMarkerTimer>0.0f) output+="|HITMARK";
    return output;
}
void GameRuntime::Shutdown() {
    if(!impl_ || !impl_->program) return;
    DestroyMesh(impl_->cube);
    DestroyMesh(impl_->ground);
    DestroyMesh(impl_->playerMesh);
    DestroyMesh(impl_->mapMesh);
    DestroyMesh(impl_->weaponMesh);
    DestroyMesh(impl_->glooMesh);
    DestroyMesh(impl_->zoneLine);
    for(const auto& item:impl_->textureCache) if(item.second) glDeleteTextures(1,&item.second);
    impl_->textureCache.clear();
    glDeleteProgram(impl_->program);
    impl_->program=0;
    impl_->initialized=false;
}
}
