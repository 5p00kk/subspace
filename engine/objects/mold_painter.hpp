#pragma once

#include "engine/core/look.hpp"
#include "engine/objects/mold_mesh.hpp"
#include "engine/objects/nature.hpp"

#include <glm/glm.hpp>

namespace engine
{

// Draws mold, in flat space and in the dark look.
class MoldPainter
{
public:
    MoldPainter();

    // Where the mold is, and where we see it from.
    struct Place
    {
        glm::mat4 projection{1.0f};
        glm::mat4 model{1.0f};      // the mold's own place -> world
        glm::mat4 modelView{1.0f};  // and -> camera
        glm::vec4 eye{0.0f, 0.0f, 0.0f, 1.0f};  // in the world
        float scale = 1.0f;
        float yaw = 0.0f;
        int tree = -1;  // which one of nature's, or -1 if it is not a tree
    };

    // Everything else must be finished: soft edges need the picture behind them. "glow" is
    // the one from RenderSettings.
    void draw(const MoldMesh& mesh, const Nature& nature, const Place& place, float glow, int height);

private:
    LookProgram threadPrograms;
    LookProgram berryPrograms;
};

} // namespace engine
