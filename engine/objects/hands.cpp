#include "engine/objects/hands.hpp"

#include "engine/core/uniforms.hpp"
#include "engine/core/view.hpp"
#include "engine/objects/hand_mesh.hpp"
#include "engine/objects/mold_hands.hpp"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

namespace engine
{

// Pulls a value towards its goal like a spring with some friction. A soft spring lags
// behind and swings past a little, which is what makes a movement look relaxed.
template <typename Value>
static void spring(Value& value, Value& speed, const Value& goal, float stiffness, float friction, float seconds)
{
    const int pieces = 4;
    const float h = seconds / static_cast<float>(pieces);
    for (int i = 0; i < pieces; ++i)
    {
        speed += (stiffness * (goal - value) - friction * speed) * h;
        value += speed * h;
    }
}

Hands::Hands(MoldPainter& newMoldPainter, LinePainter& newLinePainter)
    : programs({"hand_shape.glsl", "hands.vert"}, natureShader({"moon_noise.glsl", "wool.glsl", "hand_shape.glsl", "hands.frag"}),
               {"atRest", "place", "facing", "open", "sunny"}),
      woolPrograms({"hand_shape.glsl", "hands_wool.vert"}, natureShader({"moon_noise.glsl", "wool.glsl", "hand_shape.glsl", "hands.frag"})),
      woolDepthPrograms({"hand_shape.glsl", "hands_wool.vert"}, {"moon_noise.glsl", "wool.glsl", "wool_depth.frag"}),
      moldPainter(newMoldPainter),
      linePainter(newLinePainter),
      newSkin(std::async(std::launch::async, []
      {
          return makeSkin(restingArm());
      }))
{
    // At rest until the first update().
    for (int i = 0; i < 2; ++i)
    {
        poses[i] = makePose(motion, sway, time, i == 0);
    }
}

Hands::~Hands()
{
    destroyMesh(skin);
    destroyMesh(sleeve);
    wool.indexBuffer = 0;  // that one belongs to the skin
    destroyMesh(wool);
    glDeleteTextures(1, &woolNoise);
    destroyMesh(suitSleeve);
}

void Hands::snapFingers(bool left)
{
    // One at a time, but the hand need not go down in between.
    float& since = sinceSnap[left ? 0 : 1];
    if (since > timeToClick + 0.12f)
    {
        since = since < 0.9f ? 0.10f : 0.0f;
    }
}

void Hands::reachForPlug()
{
    sincePlug = 0.0f;
}

void Hands::raiseCamera(bool up)
{
    wantsCamera = up;
}

bool Hands::cameraIsUp() const
{
    return cameraRaised >= 1.0f;
}

bool Hands::cameraIsAway() const
{
    return cameraRaised <= 0.0f;
}

void Hands::openShutter(bool open)
{
    wantsSlit = open;
}

ArmPose Hands::poseOf(bool left) const
{
    ArmPose pose = poses[left ? 0 : 1];
    if (cameraRaised <= 0.0f)
    {
        return pose;
    }
    const float covered = glm::smoothstep(0.0f, 1.0f, cameraRaised);
    if (!left)
    {
        // The other one gets out of the view.
        pose.wrist.y -= 0.24f * covered;
        pose.elbow.y -= 0.20f * covered;
        return pose;
    }

    return blend(pose, coverEyes((thickGloves ? 1.7f : 1.0f) * glm::smoothstep(0.0f, 1.0f, slit)), covered);
}

void Hands::update(const Motion& newMotion, const glm::vec2& look, float seconds)
{
    motion = newMotion;
    time += static_cast<double>(seconds);

    cameraRaised = glm::clamp(cameraRaised + (wantsCamera ? seconds / 0.75f : -seconds / 0.6f), 0.0f, 1.0f);
    slit = glm::clamp(slit + (wantsSlit ? seconds : -seconds) / shutterTime, 0.0f, 1.0f);

    // Whoever stands still for a while lets the arms hang, and lifts them faster than that.
    const bool used = motion.walking > 0.05f || motion.airborne > 0.05f || cameraRaised > 0.0f || sincePlug < plugTime || std::min(sinceSnap[0], sinceSnap[1]) < timeToClick;
    sinceUse = used ? 0.0f : sinceUse + seconds;
    // The one with a cigarette taps the ash off first, unless the hands are down already.
    const float patience = 4.0f;
    const bool taps = smoking && motion.lowered <= 0.0f && resting <= 0.0f;
    sinceAsh = taps && sinceUse > patience && sinceUse < patience + ashTime ? sinceUse - patience : -1.0f;
    resting = glm::clamp(resting + (sinceUse > patience && sinceAsh < 0.0f ? seconds / 1.4f : -seconds / 0.35f), 0.0f, 1.0f);
    motion.lowered = std::max(motion.lowered, 1.5f * glm::smoothstep(0.0f, 1.0f, resting));
    for (float& since : sinceSnap)
    {
        since = std::min(since + seconds, 100.0f);
    }

    sincePlug = std::min(sincePlug + seconds, 100.0f);

    const glm::vec2 speed = look / std::max(seconds, 1e-3f);
    const glm::vec2 goal = motion.swing * glm::clamp(0.012f * speed, glm::vec2(-0.045f), glm::vec2(0.045f));
    sway += (goal - sway) * (1.0f - std::exp(-9.0f * seconds));

    // The movement travels outwards: the elbow leads, then the wrist, the hand and
    // finally the fingers.
    for (int i = 0; i < 2; ++i)
    {
        const bool left = i == 0;
        ArmPose wanted = raiseToSnap(makePose(motion, sway, time, left), sinceSnap[i], timeToClick);
        if (!left && sinceAsh >= 0.0f)
        {
            wanted = tapAsh(wanted, sinceAsh);
        }
        if (!left)
        {
            wanted = pullPlug(wanted, sincePlug);
        }
        ArmPose& pose = poses[i];
        ArmPose& speeds = poseSpeeds[i];
        spring(pose.elbow, speeds.elbow, wanted.elbow, 420.0f, 36.0f, seconds);
        spring(pose.wrist, speeds.wrist, wanted.wrist, 300.0f, 27.0f, seconds);
        spring(pose.pointing, speeds.pointing, wanted.pointing, 130.0f, 17.0f, seconds);
        spring(pose.back, speeds.back, wanted.back, 110.0f, 17.0f, seconds);

        // Air drags the fingers: they close when the hand goes up and open when it drops.
        const float drag = glm::clamp(0.45f * speeds.wrist.y, -0.16f, 0.16f);
        spring(pose.curl, speeds.curl, wanted.curl + drag, 75.0f, 13.0f, seconds);
        spring(pose.spread, speeds.spread, wanted.spread, 60.0f, 13.0f, seconds);
        pose.curl = std::max(pose.curl, 0.02f);
        pose.pinch = wanted.pinch;
        pose.flick = wanted.flick;
    }
}

void Hands::draw(const Nature& nature, Look look, const Light& light, int width, int height)
{
    smoking = HandThings::hasCigarette(look);
    thickGloves = look == Look::Moon || look == Look::Mountain || look == Look::Lab;
    // Always in front of the world, even when we stand in a tree.
    glViewport(0, 0, width, height);
    glDepthMask(GL_TRUE);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);

    const float aspect = static_cast<float>(width) / static_cast<float>(height);
    const glm::mat4 projection = glm::perspective(verticalFieldOfView, aspect, 0.02f, 3.0f);
    if (look == Look::Dark || look == Look::Glitch)
    {
        if (cameraRaised > 0.0f)
        {
            // One could see through the mold or the bones, so there is a black hand in it.
            glEnable(GL_BLEND);
            glBlendFunc(GL_ZERO, GL_CONSTANT_ALPHA);
            glBlendColor(0.0f, 0.0f, 0.0f, 1.0f - glm::smoothstep(0.5f, 0.9f, cameraRaised));
            glDepthMask(GL_FALSE);
            drawSkin(nature, look, light, projection, height);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
            glEnable(GL_DEPTH_TEST);
        }
        if (look == Look::Glitch)
        {
            drawBones(projection, width, height);
        }
        else
        {
            drawMold(nature, light, projection, height);
        }
    }
    else
    {
        drawSkin(nature, look, light, projection, height);
    }
    glDisable(GL_DEPTH_TEST);
}

std::function<void(GLuint)> Hands::preparing(const Nature& nature, Look look, const Light& light, const glm::mat4& projection, int height) const
{
    return [&nature, look, light, projection, height](GLuint program)
    {
        nature.use(program, look == Look::Moon || look == Look::Mountain ? light.geometry : Geometry::Flat);
        setUniform(program, "projection", projection);
        setUniform(program, "pixelSize", pixelSize(height));
        setUniform(program, "worldFromCamera", light.world.worldFromCamera);
        setUniform(program, "sunDirection", lightDirection(look));
        setUniform(program, "cameraSun", light.world.cameraSun);
        setUniform(program, "cameraUp", light.world.cameraUp);
        setUniform(program, "treeShadows", light.treeShadows);
        setUniform(program, "moldGlow", light.moldGlow);
    };
}

void Hands::drawMold(const Nature& nature, const Light& light, const glm::mat4& projection, int height)
{
    // Woven again in every frame, along the bent fingers.
    Mold mold;
    for (const bool left : {true, false})
    {
        addMoldArm(makeArm(poseOf(left), time, left), left, mold);
    }
    moldMesh.upload(mold, GL_STREAM_DRAW);

    MoldPainter::Place place;
    place.projection = projection;
    place.model = light.world.worldFromCamera;  // the arms are in the camera's frame
    place.eye = light.world.worldFromCamera[3];
    place.scale = 1.0f / moldHandScale;
    moldPainter.draw(moldMesh, nature, place, light.moldGlow, height);
}

void Hands::drawBones(const glm::mat4& projection, int width, int height)
{
    LineDrawing drawing;
    for (const bool left : {true, false})
    {
        const Arm arm = makeArm(poseOf(left), time, left);
        const auto addBone = [&drawing](const glm::vec4& from, const glm::vec4& to)
        {
            drawing.lines.push_back({glm::vec4(glm::vec3(from), 1.0f), glm::vec4(glm::vec3(to), 1.0f)});
        };
        addBone(arm.elbow, arm.wrist);
        for (int finger = 0; finger < fingerCount; ++finger)
        {
            // The first joint of a finger is in the wrist. The thumb has one more on the same bone.
            const glm::vec4* joints = arm.joints + finger * jointCount;
            const int first = finger == fingerCount - 1 ? 2 : 1;
            addBone(arm.wrist, joints[first]);
            for (int i = first; i + 1 < jointCount; ++i)
            {
                addBone(joints[i], joints[i + 1]);
            }
        }
    }
    bones.upload(drawing, GL_STREAM_DRAW);

    LinePainter::Place place;
    place.projection = projection;  // the arms are in the camera's frame
    place.size = glm::vec2(static_cast<float>(width), static_cast<float>(height));
    linePainter.drawInFront(bones, place, 0.0024f);
}

// The thick gloves of a space suit. The shader pulls the skin out to them.
static void wearGlove(Arm& arm)
{
    for (int i = 0; i < fingerCount * jointCount; ++i)
    {
        arm.joints[i].w += i % jointCount == 0 ? 0.0050f : i % jointCount == 1 ? 0.0036f : 0.0027f;
    }
    arm.wrist.w = 0.0290f;
    arm.elbow.w = 0.0330f;
}

// The rubber gloves of the labs are nearly as thick.
static void wearRubber(Arm& arm)
{
    for (int i = 0; i < fingerCount * jointCount; ++i)
    {
        arm.joints[i].w += i % jointCount == 0 ? 0.0050f : i % jointCount == 1 ? 0.0040f : 0.0030f;
    }
    arm.wrist.w = 0.0300f;
    arm.elbow.w = 0.0330f;
}

// Woollen gloves are thinner, but there is fluff on them: see hands_wool.vert.
static void wearWool(Arm& arm)
{
    for (glm::vec4& joint : arm.joints)
    {
        joint.w += 0.0012f;
    }
    arm.wrist.w += 0.0015f;
    arm.elbow.w += 0.0010f;
}

// Random numbers in a cube that repeats.
static GLuint makeWoolNoise()
{
    const int size = 32;  // must match wool.glsl
    std::mt19937 random(5);
    std::vector<std::uint8_t> numbers(static_cast<std::size_t>(size * size * size));
    for (std::uint8_t& number : numbers)
    {
        number = static_cast<std::uint8_t>(random() >> 24);
    }
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_3D, texture);
    glTexImage3D(GL_TEXTURE_3D, 0, GL_R8, size, size, size, 0, GL_RED, GL_UNSIGNED_BYTE, numbers.data());
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return texture;
}

// Keeps what hands.vert makes of the skin, instead of drawing it. Its program must be in use.
void Hands::bendWool()
{
    const int floats = 11;  // as many as the outputs in the constructor have
    const GLsizei stride = floats * sizeof(float);
    if (wool.vertexArray == 0)
    {
        woolNoise = makeWoolNoise();
        glGenVertexArrays(1, &wool.vertexArray);
        glGenBuffers(1, &wool.vertexBuffer);
        glBindVertexArray(wool.vertexArray);
        glBindBuffer(GL_ARRAY_BUFFER, wool.vertexBuffer);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(skinVertices) * stride, nullptr, GL_DYNAMIC_COPY);
        const int sizes[] = {3, 3, 3, 2};
        std::size_t start = 0;
        for (GLuint i = 0; i < 4; ++i)
        {
            glEnableVertexAttribArray(i);
            glVertexAttribPointer(i, sizes[i], GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(start * sizeof(float)));
            start += static_cast<std::size_t>(sizes[i]);
        }
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, skin.indexBuffer);
        wool.indexBuffer = skin.indexBuffer;
        wool.vertexCount = skin.vertexCount;
    }
    glBindVertexArray(skin.vertexArray);
    glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, wool.vertexBuffer);
    glEnable(GL_RASTERIZER_DISCARD);
    glBeginTransformFeedback(GL_POINTS);
    glDrawArrays(GL_POINTS, 0, skinVertices);
    glEndTransformFeedback();
    glDisable(GL_RASTERIZER_DISCARD);
    glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, 0);
}

void Hands::drawWool(Look look, const Arm& arm, const std::function<void(GLuint)>& prepare)
{
    const int layers = 6;
    const auto drawLayers = [&](LookProgram& programsToUse)
    {
        const GLuint program = programsToUse.use(look);
        prepare(program);
        setTexture(program, "woolNoise", 14, GL_TEXTURE_3D, woolNoise);  // nature has the ones before
        setUniform(program, "wrist", arm.wrist);
        setUniform(program, "elbow", arm.elbow);
        setUniform(program, "cloth", false);
        for (int i = layers; i >= 0; --i)
        {
            setUniform(program, "layer", static_cast<float>(i) / static_cast<float>(layers));
            wool.draw();
        }
    };

    // First find out which hair is in front, and then light only that.
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    drawLayers(woolDepthPrograms);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthFunc(GL_EQUAL);
    glDepthMask(GL_FALSE);
    drawLayers(woolPrograms);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
}

void Hands::drawSkin(const Nature& nature, Look look, const Light& light, const glm::mat4& projection, int height)
{
    if (skin.vertexArray == 0)
    {
        const MeshData data = newSkin.get();
        skinVertices = static_cast<GLsizei>(data.vertices.size());
        skin = uploadMesh(data);
        sleeve = uploadMesh(makeSleeve(restingArm()));
        suitSleeve = uploadMesh(makeSuitSleeve(restingArm()));
    }

    glEnable(GL_CULL_FACE);
    const std::function<void(GLuint)> prepare = preparing(nature, look, light, projection, height);
    const GLuint program = programs.use(look);
    prepare(program);

    glm::mat4 toBones[boneCount];  // from the pose the mesh was made in
    const Arm resting = restingArm();
    for (int i = 0; i < boneCount; ++i)
    {
        toBones[i] = glm::inverse(resting.bones[i]);
    }
    for (const bool left : {true, false})
    {
        Arm arm = makeArm(poseOf(left), time, left);
        if (look == Look::Moon)
        {
            wearGlove(arm);
        }
        else if (look == Look::Lab)
        {
            wearRubber(arm);
        }
        else if (look == Look::Mountain)
        {
            wearWool(arm);
        }
        setUniforms(program, "joints", arm.joints);
        setUniforms(program, "nails", arm.nails);
        setUniform(program, "wrist", arm.wrist);
        setUniform(program, "elbow", arm.elbow);
        setUniform(program, "handBack", arm.back);

        glm::mat4 bones[boneCount];
        for (int i = 0; i < boneCount; ++i)
        {
            bones[i] = arm.bones[i] * toBones[i];
        }
        setUniforms(program, "bones", bones);

        glFrontFace(left ? GL_CW : GL_CCW);  // a mirror image turns its triangles around
        setUniform(program, "cloth", false);
        if (look == Look::Mountain)
        {
            bendWool();
            drawWool(look, arm, prepare);
            glUseProgram(program);
        }
        else
        {
            skin.draw();
        }
        setUniform(program, "cloth", true);
        (look == Look::Moon ? suitSleeve : sleeve).draw();
    }
    glFrontFace(GL_CCW);
    glDisable(GL_CULL_FACE);
    things.draw(look, makeArm(poseOf(true), time, true), makeArm(poseOf(false), time, false), time, sinceAsh, prepare);
}

} // namespace engine
