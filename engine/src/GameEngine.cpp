#include "GameEngine.hpp"
#include "GameRules.hpp"
#include "Math3D.hpp"
#include "ObjLoader.hpp"

#include <GLES3/gl3.h>
#include <android/log.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <vector>

#define FF_LOGI(...) __android_log_print(ANDROID_LOG_INFO,"FreeFireClone",__VA_ARGS__)
#define FF_LOGE(...) __android_log_print(ANDROID_LOG_ERROR,"FreeFireClone",__VA_ARGS__)

namespace ff {
namespace {
struct Vec4 { float x,y,z,w; };
struct GpuMesh { GLuint vao{0},vbo{0}; GLsizei count{0}; };
const char* kVertexShader=R"SHADER(#version 300 es
precision highp float;
layout(location=0) in vec3 aPosition;
layout(location=1) in vec3 aNormal;
uniform mat4 uMvp;
uniform mat4 uModel;
out vec3 vNormal;
out vec3 vWorldPosition;
void main() {
    vec4 world=uModel*vec4(aPosition,1.0);
    vWorldPosition=world.xyz;
    vNormal=normalize(mat3(uModel)*aNormal);
    gl_Position=uMvp*vec4(aPosition,1.0);
}
)SHADER";
const char* kFragmentShader=R"SHADER(#version 300 es
precision mediump float;
in vec3 vNormal;
in vec3 vWorldPosition;
uniform vec4 uColor;
uniform vec3 uLightDirection;
out vec4 fragColor;
void main() {
    float diffuse=max(dot(normalize(vNormal),normalize(-uLightDirection)),0.0);
    float lighting=0.43+0.57*diffuse;
    vec3 color=uColor.rgb*lighting;
    fragColor=vec4(color,uColor.a);
}
)SHADER";

GLuint CompileShader(GLenum type,const char* source) {
    GLuint shader=glCreateShader(type);
    glShaderSource(shader,1,&source,nullptr);
    glCompileShader(shader);
    GLint ok=0; glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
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
    glAttachShader(program,vs); glAttachShader(program,fs); glLinkProgram(program);
    glDeleteShader(vs); glDeleteShader(fs);
    GLint ok=0; glGetProgramiv(program,GL_LINK_STATUS,&ok);
    if(!ok) {
        char log[1024]{};
        glGetProgramInfoLog(program,sizeof(log),nullptr,log);
        FF_LOGE("Program link failed: %s",log);
        glDeleteProgram(program);
        return 0;
    }
    return program;
}
void UploadMesh(GpuMesh& mesh,const std::vector<Vertex>& vertices) {
    if(vertices.empty()) return;
    glGenVertexArrays(1,&mesh.vao);
    glGenBuffers(1,&mesh.vbo);
    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER,mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(Vertex),vertices.data(),GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,position)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,normal)));
    glBindVertexArray(0);
    mesh.count=static_cast<GLsizei>(vertices.size());
}
void DestroyMesh(GpuMesh& mesh) {
    if(mesh.vbo) glDeleteBuffers(1,&mesh.vbo);
    if(mesh.vao) glDeleteVertexArrays(1,&mesh.vao);
    mesh={};
}
void AddTriangle(std::vector<Vertex>& out,Vec3 a,Vec3 b,Vec3 c) {
    const Vec3 n=Normalize(Cross(b-a,c-a));
    out.push_back({a,n}); out.push_back({b,n}); out.push_back({c,n});
}
std::vector<Vertex> MakeCube() {
    std::vector<Vertex> v; v.reserve(36);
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
    AddTriangle(v,a,c,b); AddTriangle(v,a,d,c);
    return v;
}
Mat4 BoxTransform(const Vec3& p,const Vec3& size,float yaw=0.0f) {
    return Multiply(Translation(p.x,p.y,p.z),
           Multiply(RotationY(yaw),Scaling(size.x,size.y,size.z)));
}
struct Bot {
    Vec3 position;
    float health{100.0f};
    float attackTimer{0.0f};
    bool alive{true};
};
}

struct GameRuntime::Impl {
    GLuint program{0};
    GLint mvpLocation{-1},modelLocation{-1},colorLocation{-1},lightLocation{-1};
    GpuMesh cube,ground,playerObj,mapObj,zoneLine;
    ModelData playerData,mapData;
    Mat4 viewProjection{Mat4::Identity()};
    int width{1},height{1};
    Vec3 player{0,0,0},velocity{0,0,0};
    float playerYaw{0},moveX{0},moveY{0},fireTimer{0},reloadTimer{0};
    float cameraPitch{0.28f};
    float health{200.0f};
    int ammo{30},kills{0};
    bool grounded{true},fireHeld{false},jumpRequested{false},gameOver{false};
    int leftPointer{-1},lookPointer{-1},firePointer{-1};
    float leftStartX{0},leftStartY{0},lastLookX{0},lastLookY{0};
    SafeZone zone{40.0f,12.0f,45.0f,0.16f};
    std::vector<Bot> bots;
    bool initialized{false};

    void Draw(const GpuMesh& mesh,const Mat4& model,const Vec4& color,GLenum mode=GL_TRIANGLES);
    void DrawBox(const Vec3& p,const Vec3& size,const Vec4& color,float yaw=0.0f);
    void DrawWorld();
    void DrawCharacter(const Vec3& p,float yaw,bool enemy);
    void BuildZoneLine();
    void Update(float dt);
    void Render();
    void Fire();
    void Reload();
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
    glBindVertexArray(mesh.vao);
    glDrawArrays(mode,0,mesh.count);
    glBindVertexArray(0);
}
void GameRuntime::Impl::DrawBox(const Vec3& p,const Vec3& size,const Vec4& color,float yaw) {
    Draw(cube,BoxTransform(p,size,yaw),color);
}
void GameRuntime::Impl::DrawCharacter(const Vec3& p,float yaw,bool enemy) {
    const Vec4 shirt=enemy?Vec4{0.67f,0.19f,0.16f,1}:Vec4{0.12f,0.29f,0.42f,1};
    const Vec4 pants=enemy?Vec4{0.20f,0.23f,0.26f,1}:Vec4{0.16f,0.19f,0.22f,1};
    if(!enemy && playerObj.vao) {
        const float h=std::max(0.01f,playerData.maximum.y-playerData.minimum.y);
        const float scale=1.8f/h;
        const float cx=(playerData.minimum.x+playerData.maximum.x)*0.5f;
        const float cz=(playerData.minimum.z+playerData.maximum.z)*0.5f;
        Mat4 model=Multiply(Translation(p.x,p.y,p.z),
                    Multiply(RotationY(yaw),Multiply(Scaling(scale,scale,scale),
                    Translation(-cx,-playerData.minimum.y,-cz))));
        Draw(playerObj,model,{0.82f,0.82f,0.82f,1});
        return;
    }
    DrawBox({p.x,p.y+1.10f,p.z},{0.58f,0.82f,0.34f},shirt,yaw);
    DrawBox({p.x,p.y+1.78f,p.z},{0.34f,0.34f,0.34f},{0.72f,0.55f,0.40f,1},yaw);
    const Vec3 forward{std::sin(yaw),0,-std::cos(yaw)};
    const Vec3 right{std::cos(yaw),0,std::sin(yaw)};
    for(int side=-1;side<=1;side+=2) {
        Vec3 leg=p+right*(0.17f*side)+Vec3{0,0.48f,0};
        DrawBox(leg,{0.20f,0.70f,0.22f},pants,yaw);
        Vec3 arm=p+right*(0.39f*side)+Vec3{0,1.12f,0};
        DrawBox(arm,{0.18f,0.66f,0.19f},shirt,yaw);
    }
    DrawBox(p+forward*0.34f+Vec3{0,1.28f,0},{0.16f,0.15f,0.68f},{0.12f,0.13f,0.15f,1},yaw);
}
void GameRuntime::Impl::DrawWorld() {
    Draw(ground,Mat4::Identity(),{0.24f,0.43f,0.21f,1});
    if(mapObj.vao) {
        const float sx=mapData.maximum.x-mapData.minimum.x;
        const float sz=mapData.maximum.z-mapData.minimum.z;
        const float extent=std::max(1.0f,std::max(sx,sz));
        const float scale=90.0f/extent;
        const float cx=(mapData.minimum.x+mapData.maximum.x)*0.5f;
        const float cz=(mapData.minimum.z+mapData.maximum.z)*0.5f;
        Mat4 model=Multiply(Translation(0.0f,-mapData.minimum.y*scale,0.0f),
                    Multiply(Scaling(scale,scale,scale),Translation(-cx,0,-cz)));
        Draw(mapObj,model,{0.30f,0.42f,0.25f,1});
    } else {
        const Vec4 wall{0.62f,0.55f,0.43f,1}, roof{0.40f,0.27f,0.21f,1};
        DrawBox({-12,1.5f,-10},{7,3,6},wall);
        DrawBox({-12,3.25f,-10},{7.4f,0.5f,6.4f},roof);
        DrawBox({13,1.3f,-16},{6,2.6f,7}, {0.70f,0.62f,0.47f,1});
        DrawBox({13,2.8f,-16},{6.4f,0.4f,7.4f},roof);
        DrawBox({17,1.2f,12},{8,2.4f,5},{0.58f,0.60f,0.53f,1});
        DrawBox({17,2.55f,12},{8.4f,0.4f,5.4f},roof);
        const Vec3 trees[]={{-25,0,-22},{-30,0,8},{-22,0,27},{26,0,-25},{31,0,4},{-3,0,30},{28,0,27}};
        for(const auto& t:trees) {
            DrawBox(t+Vec3{0,1.1f,0},{0.55f,2.2f,0.55f},{0.30f,0.20f,0.12f,1});
            DrawBox(t+Vec3{0,2.8f,0},{2.0f,2.3f,2.0f},{0.16f,0.39f,0.18f,1});
        }
        for(int i=-2;i<=2;++i) {
            DrawBox({i*8.0f,0.12f,4.0f},{0.45f,0.24f,3.8f},{0.48f,0.49f,0.42f,1});
        }
    }
}
void GameRuntime::Impl::BuildZoneLine() {
    std::vector<Vertex> ring;
    constexpr int segments=96;
    for(int i=0;i<segments;++i) {
        const float a=2.0f*kPi*static_cast<float>(i)/segments;
        ring.push_back({{std::cos(a),0.025f,std::sin(a)},{0,1,0}});
    }
    UploadMesh(zoneLine,ring);
}
void GameRuntime::Impl::SpawnBots() {
    bots.clear();
    const Vec3 points[]={{12,0,7},{-16,0,-12},{20,0,-18},{-22,0,15},{3,0,23},{-28,0,-25}};
    for(const auto& p:points) bots.push_back({p,100.0f,0.0f,true});
}
int GameRuntime::Impl::AliveCount() const {
    int count=1;
    for(const auto& bot:bots) if(bot.alive) ++count;
    return count;
}
void GameRuntime::Impl::Reload() {
    if(ammo<30 && reloadTimer<=0.0f) reloadTimer=1.25f;
}
void GameRuntime::Impl::Fire() {
    if(gameOver || reloadTimer>0.0f || ammo<=0) return;
    --ammo;
    const Vec3 forward{std::sin(playerYaw),0,-std::cos(playerYaw)};
    int best=-1; float bestDistance=65.0f;
    for(size_t i=0;i<bots.size();++i) {
        if(!bots[i].alive) continue;
        Vec3 to=bots[i].position+Vec3{0,1.0f,0}-(player+Vec3{0,1.35f,0});
        const float distance=Length(to);
        if(distance>bestDistance || distance<0.01f) continue;
        const float alignment=Dot(Normalize(to),forward);
        if(alignment>0.992f) { best=static_cast<int>(i); bestDistance=distance; }
    }
    if(best>=0) {
        bots[best].health-=34.0f;
        if(bots[best].health<=0.0f) {
            bots[best].alive=false;
            ++kills;
        }
    }
}
void GameRuntime::Impl::Update(float dt) {
    if(!initialized) return;
    dt=Clamp(dt,0.0f,0.05f);
    zone.Update(dt);
    if(reloadTimer>0.0f) {
        reloadTimer-=dt;
        if(reloadTimer<=0.0f) ammo=30;
    }
    if(jumpRequested && grounded && !gameOver) {
        velocity.y=5.1f; grounded=false;
    }
    jumpRequested=false;

    const Vec3 forward{std::sin(playerYaw),0,-std::cos(playerYaw)};
    const Vec3 right{std::cos(playerYaw),0,std::sin(playerYaw)};
    Vec3 desired=right*moveX+forward*moveY;
    if(Length(desired)>1.0f) desired=Normalize(desired);
    const Vec3 target=desired*4.5f;
    const float accel=desired.x*desired.x+desired.z*desired.z>0.001f?16.0f:9.0f;
    velocity.x+=Clamp(target.x-velocity.x,-accel*dt,accel*dt);
    velocity.z+=Clamp(target.z-velocity.z,-accel*dt,accel*dt);
    if(!gameOver) {
        player.x=Clamp(player.x+velocity.x*dt,-48.0f,48.0f);
        player.z=Clamp(player.z+velocity.z*dt,-48.0f,48.0f);
        if(!grounded) {
            velocity.y-=14.0f*dt;
            player.y+=velocity.y*dt;
            if(player.y<=0.0f) { player.y=0.0f; velocity.y=0.0f; grounded=true; }
        }
    }
    if(!zone.Contains(player.x,player.z)) health-=zone.DamagePerSecond(player.x,player.z)*dt;

    for(auto& bot:bots) {
        if(!bot.alive || gameOver) continue;
        Vec3 toward=player-bot.position; toward.y=0;
        const float distance=Length(toward);
        if(distance>2.6f && distance<48.0f) {
            const Vec3 direction=Normalize(toward);
            bot.position=bot.position+direction*(1.05f*dt);
        }
        bot.attackTimer-=dt;
        if(distance<2.7f && bot.attackTimer<=0.0f) {
            health-=5.0f;
            bot.attackTimer=0.55f;
        }
    }
    if(fireHeld) {
        fireTimer-=dt;
        if(fireTimer<=0.0f) {
            if(ammo==0) Reload();
            else { Fire(); fireTimer=0.16f; }
        }
    }
    if(health<=0.0f || AliveCount()==1) gameOver=true;
}
void GameRuntime::Impl::Touch(int action,int id,float x,float y) {
    const bool down=(action==0 || action==5);
    const bool up=(action==1 || action==3 || action==6);
    if(down) {
        if(x<0.43f && y>0.54f && leftPointer<0) {
            leftPointer=id; leftStartX=x; leftStartY=y; moveX=0; moveY=0;
        } else if(x>0.78f && y>0.68f && firePointer<0) {
            firePointer=id; fireHeld=true;
        } else if(x>0.78f && y>0.42f && y<=0.68f) {
            jumpRequested=true;
        } else if(x>0.60f && x<0.78f && y>0.70f) {
            Reload();
        } else if(x>0.42f && lookPointer<0) {
            lookPointer=id; lastLookX=x; lastLookY=y;
        }
    } else if(action==2) {
        if(id==leftPointer) {
            moveX=Clamp((x-leftStartX)*3.2f,-1.0f,1.0f);
            moveY=Clamp((leftStartY-y)*3.2f,-1.0f,1.0f);
        } else if(id==lookPointer) {
            playerYaw-=Clamp(x-lastLookX,-0.15f,0.15f)*4.4f;
            cameraPitch=Clamp(cameraPitch+(y-lastLookY)*1.1f,0.12f,0.48f);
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
    glClearColor(0.43f,0.68f,0.86f,1.0f);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);

    const Vec3 forward{std::sin(playerYaw),0,-std::cos(playerYaw)};
    const Vec3 eye=player-forward*6.4f+Vec3{0,3.0f+cameraPitch*1.2f,0};
    const Vec3 target=player+Vec3{0,1.15f,0}+forward*0.6f;
    const Mat4 projection=Perspective(Radians(62.0f),static_cast<float>(width)/std::max(1,height),0.1f,150.0f);
    const Mat4 view=LookAt(eye,target,{0,1,0});
    viewProjection=Multiply(projection,view);

    DrawWorld();
    for(const auto& bot:bots) if(bot.alive) DrawCharacter(bot.position,0.0f,true);
    DrawCharacter(player,playerYaw,false);

    if(zoneLine.vao) {
        const Mat4 ringModel=Multiply(Translation(zone.CenterX(),0.05f,zone.CenterZ()),Scaling(zone.Radius(),1.0f,zone.Radius()));
        Draw(zoneLine,ringModel,{0.10f,0.75f,1.0f,1.0f},GL_LINE_LOOP);
    }
}
GameRuntime::GameRuntime() : impl_(new Impl()) {}
GameRuntime::~GameRuntime() { Shutdown(); delete impl_; }
bool GameRuntime::Initialize(AAssetManager* assets) {
    if(!impl_) return false;
    impl_->program=CreateProgram();
    if(!impl_->program) return false;
    impl_->mvpLocation=glGetUniformLocation(impl_->program,"uMvp");
    impl_->modelLocation=glGetUniformLocation(impl_->program,"uModel");
    impl_->colorLocation=glGetUniformLocation(impl_->program,"uColor");
    impl_->lightLocation=glGetUniformLocation(impl_->program,"uLightDirection");
    UploadMesh(impl_->cube,MakeCube());
    UploadMesh(impl_->ground,MakeGround());
    impl_->BuildZoneLine();
    if(assets) {
        if(LoadObj(assets,"models/player.obj",impl_->playerData))
            UploadMesh(impl_->playerObj,impl_->playerData.vertices);
        if(LoadObj(assets,"models/map.obj",impl_->mapData))
            UploadMesh(impl_->mapObj,impl_->mapData.vertices);
    }
    impl_->SpawnBots();
    impl_->initialized=true;
    FF_LOGI("Engine ready. Player OBJ: %s, Map OBJ: %s",
            impl_->playerObj.vao?"loaded":"fallback",
            impl_->mapObj.vao?"loaded":"training map");
    return true;
}
void GameRuntime::Resize(int width,int height) {
    if(!impl_) return;
    impl_->width=std::max(1,width); impl_->height=std::max(1,height);
}
void GameRuntime::Update(float deltaSeconds) { if(impl_) impl_->Update(deltaSeconds); }
void GameRuntime::Render() { if(impl_) impl_->Render(); }
void GameRuntime::Touch(int action,int pointerId,float x,float y) {
    if(impl_) impl_->Touch(action,pointerId,x,y);
}
std::string GameRuntime::HudState() const {
    if(!impl_) return "INITIALIZING|";
    char text[128]{};
    std::snprintf(text,sizeof(text),"ALIVE %d|KILLS %d|%02d/30|HP %d|ZONE %.0f",
        impl_->AliveCount(),impl_->kills,impl_->ammo,static_cast<int>(std::max(0.0f,impl_->health)),impl_->zone.Radius());
    if(impl_->gameOver) {
        char status[128]{};
        std::snprintf(status,sizeof(status),"%s|%s",impl_->health>0?"VICTORY":"ELIMINATED",text);
        std::snprintf(text,sizeof(text),"%s",status);
    }
    return text;
}
void GameRuntime::Shutdown() {
    if(!impl_ || !impl_->program) return;
    DestroyMesh(impl_->cube); DestroyMesh(impl_->ground);
    DestroyMesh(impl_->playerObj); DestroyMesh(impl_->mapObj); DestroyMesh(impl_->zoneLine);
    glDeleteProgram(impl_->program);
    impl_->program=0; impl_->initialized=false;
}
}
