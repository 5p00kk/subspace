#pragma once

#include "engine/core/gl.hpp"
#include "engine/core/look.hpp"
#include "engine/core/mesh.hpp"
#include "engine/core/view.hpp"
#include "engine/core/walker.hpp"
#include "engine/objects/arm.hpp"
#include "engine/objects/hand_things.hpp"
#include "engine/objects/line_painter.hpp"
#include "engine/objects/mold_painter.hpp"
#include "engine/objects/nature.hpp"

#include <glm/glm.hpp>

#include <functional>
#include <future>

namespace engine
{

// Our own two hands in front of the camera, in all but the simple look. One mesh, made
// once from a formula and then bent by its bones; the left hand is its mirror image. In the
// dark look they are woven from mold, and in the glitch look they are a line for every bone.
class Hands
{
public:
    // Keeps references to both.
    Hands(MoldPainter& moldPainter, LinePainter& linePainter);
    ~Hands();
    Hands(const Hands&) = delete;
    Hands& operator=(const Hands&) = delete;

    // Snaps the fingers of one hand. The click comes this many seconds later.
    void snapFingers(bool left = false);
    static constexpr float timeToClick = 0.34f;

    // Our right hand grabs a plug in the middle of the view and pulls it out, see pullPlug() in arm.hpp.
    void reachForPlug();

    // Our left hand is the camera: it covers the eyes, and then two fingers can open a small slit to look
    // through, which is the shutter.
    void raiseCamera(bool up);
    bool cameraIsUp() const;  // and we see nothing else
    bool cameraIsAway() const;
    void openShutter(bool open);
    static constexpr float shutterTime = 0.08f;  // seconds until the fingers are there

    // "look" is how far we turned in this frame, in radians: left and up.
    void update(const Motion& motion, const glm::vec2& look, float seconds);

    struct Light
    {
        ViewInWorld world;
        bool treeShadows = false;  // needs ordinary flat positions
        Geometry geometry = Geometry::Flat;  // of the world around them, for shadows on the moon
        float moldGlow = 1.0f;     // see RenderSettings
    };
    void draw(const Nature& nature, Look look, const Light& light, int width, int height);

private:
    ArmPose poseOf(bool left) const;  // with the camera, if there is one
    std::function<void(GLuint)> preparing(const Nature& nature, Look look, const Light& light, const glm::mat4& projection, int height) const;
    void drawMold(const Nature& nature, const Light& light, const glm::mat4& projection, int height);
    void drawBones(const glm::mat4& projection, int width, int height);
    void bendWool();
    void drawWool(Look look, const Arm& arm, const std::function<void(GLuint)>& prepare);
    void drawSkin(const Nature& nature, Look look, const Light& light, const glm::mat4& projection, int height);

    LookProgram programs;
    LookProgram woolPrograms;
    LookProgram woolDepthPrograms;
    HandThings things;
    MoldPainter& moldPainter;
    MoldMesh moldMesh;
    LinePainter& linePainter;
    LineMesh bones;
    std::future<MeshData> newSkin;  // being made on another thread
    Mesh skin;
    Mesh sleeve;
    Mesh wool;  // the skin after its bones have bent it, for the many layers of a fluffy glove
    GLsizei skinVertices = 0;
    GLuint woolNoise = 0;
    Mesh suitSleeve;  // for the moon
    Motion motion;
    glm::vec2 sway{0.0f};  // the hands lag behind when we look around
    double time = 0.0;
    float sinceUse = 0.0f;  // seconds since we walked or snapped
    bool smoking = false;   // there is a cigarette in the right hand
    bool thickGloves = false;
    float resting = 0.0f;   // 1 when the hands hang down because of that
    float sinceSnap[2] = {100.0f, 100.0f};  // seconds since that movement began: left, right
    float sinceAsh = -1.0f;  // seconds since we began to tap the ash off, or below 0
    float sincePlug = 100.0f;  // the same for the plug that we pull out
    bool wantsCamera = false;
    float cameraRaised = 0.0f;  // from 0, hanging down, to 1 at the eyes
    bool wantsSlit = false;
    float slit = 0.0f;          // from 0, shut, to 1
    ArmPose poses[2];       // left, right
    ArmPose poseSpeeds[2];  // how fast each part of them changes
};

} // namespace engine
