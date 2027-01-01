// Trees in flat and hyperbolic space. Joined after project.glsl and
// plant_place.glsl.

layout(location = 0) in vec4 inPosition;  // see tree_model.hpp
layout(location = 1) in vec4 inNormal;

uniform samplerBuffer treeLight;  // see trees.glsl
uniform int firstLight;
uniform bool rigid;           // it keeps its shape while space bends, unlike a plant
uniform vec3 unplugged;       // see TerminalState
uniform mat4 bentModelView;   // its place -> camera in bent space

out vec3 local;
out vec2 uv;
out vec3 localNormal;
out vec4 worldPosition;
out vec4 cameraPosition;
out vec4 worldNormal;
out float lit;

invariant gl_Position;  // the tree is drawn twice and must land on the same spot

void main()
{
    lit = texelFetch(treeLight, firstLight + gl_VertexID).r;
    local = inPosition.xyz;
    uv = vec2(inNormal.w, inPosition.w);
    localNormal = inNormal.xyz;

    vec3 own = inPosition.xyz;
    if (abs(inNormal.w - 24.0) < 0.5 && dot(unplugged, unplugged) > 0.0)
    {
        // The plug of a terminal is somewhere else, and its cable hangs from there.
        own += pow(1.0 - inPosition.w, 1.4) * unplugged;
        own.y = max(own.y, min(inPosition.y, 0.02));
    }
    vec3 position = scale * turned(own);
    vec3 normal = turned(inNormal.xyz);

    // In hyperbolic space the tree's own coordinates are those in which straight
    // lines look straight, so that shadow rays can use the same triangles.
    vec4 point = cornerInSpace(position);
    vec4 direction = facingInSpace(position, normal);
    worldPosition = model * point;
    worldNormal = model * direction;
    cameraPosition = modelView * point;
    gl_Position = projection * cameraPosition;
    if (bentRadius > 0.0)
    {
        vec4 seen = rigid ? flatten(bentModelView * vec4(position / bentRadius, 1.0)) : bend(worldPosition.xyz);
        cameraPosition = bentPlace(seen, cameraPosition);
        gl_Position = projection * seen;
    }
}
