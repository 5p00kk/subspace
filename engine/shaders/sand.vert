
// Bends the tiles of the desert floor into dunes. Joined after ground.glsl.

layout(location = 0) in vec4 inPosition;
layout(location = 1) in vec3 inTilePosition;

uniform mat4 model;       // tile -> world
uniform mat4 modelView;   // tile -> camera, combined on the CPU in doubles
uniform mat4 projection;  // camera -> screen
uniform bool hyperbolic;
uniform float unitsPerRadius;

out vec2 tilePosition;
out vec2 fromMiddle;      // distance from the middle of the world along x and z, in units
out vec4 worldPosition;
out vec4 cameraPosition;

void main()
{
    tilePosition = inTilePosition.xy;

    fromMiddle = (model * inPosition).xz;
    if (hyperbolic)
    {
        float r = max(length(fromMiddle), 1e-6);
        fromMiddle *= asinh(r) * unitsPerRadius / r;
    }

    // Go straight up from the floor. All tiles agree on which way that is.
    float height = groundAt(fromMiddle).x / unitsPerRadius;
    vec4 raised = hyperbolic ? cosh(height) * inPosition + sinh(height) * vec4(0.0, 1.0, 0.0, 0.0)
                             : inPosition + vec4(0.0, height, 0.0, 0.0);
    worldPosition = model * raised;
    cameraPosition = modelView * raised;
    gl_Position = projection * cameraPosition;
}
