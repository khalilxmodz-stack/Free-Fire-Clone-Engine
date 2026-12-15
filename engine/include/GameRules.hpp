#pragma once

namespace ff {
class SafeZone {
public:
    SafeZone(float startRadius=40.0f, float finalRadius=12.0f,
             float delaySeconds=45.0f, float shrinkPerSecond=0.16f);
    void Update(float deltaSeconds);
    bool Contains(float x, float z) const;
    float DamagePerSecond(float x, float z) const;
    float Radius() const { return radius_; }
    float Elapsed() const { return elapsed_; }
    float CenterX() const { return centerX_; }
    float CenterZ() const { return centerZ_; }
private:
    float centerX_{0}, centerZ_{0}, radius_{40}, finalRadius_{12};
    float delaySeconds_{45}, shrinkPerSecond_{0.16f}, elapsed_{0};
};
}
