#pragma once

#include "engine/core/look.hpp"
#include "engine/core/mesh.hpp"
#include "engine/objects/arm.hpp"
#include "engine/objects/mold_mesh.hpp"

#include <glm/glm.hpp>

#include <functional>

namespace engine
{

// An old camera made of leaves and twigs. The hands lift it to the eye, and we look through the
// hole of its viewfinder. In the dark look it is woven from mold instead.
class LeafCamera
{
public:
    LeafCamera();
    ~LeafCamera();
    LeafCamera(const LeafCamera&) = delete;
    LeafCamera& operator=(const LeafCamera&) = delete;

    // Where it is, in the camera's frame. "raised" goes from 0, out of sight, to 1 at the eye.
    static glm::mat4 placeAt(float raised);

    // How an arm holds it there.
    static ArmPose gripAt(const glm::mat4& place, bool left);

    // "prepare" gives a program what the hands get as well.
    void draw(Look look, const glm::mat4& place, bool shutterClosed, const std::function<void(GLuint)>& prepare);

    // What to draw on top of that in the dark look, moldHandScale times bigger.
    const MoldMesh& mold();

private:
    LookProgram programs;
    Mesh body;
    Mesh bareBody;
    MoldMesh moldMesh;
    Mesh shutter;
};

} // namespace engine
