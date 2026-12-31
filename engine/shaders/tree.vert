layout(location = 0) in vec4 inPosition;  // see tree_model.hpp
layout(location = 1) in vec4 inNormal;

uniform mat4 model;       // place of the tree -> world
uniform mat4 modelView;
uniform mat4 projection;
uniform bool hyperbolic;
uniform float unitsPerRadius;
uniform float scale;
uniform float yaw;
uniform samplerBuffer treeLight;  // see trees.glsl
uniform int firstLight;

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

    float c = cos(yaw);
    float s = sin(yaw);
    mat3 turn = mat3(c, 0.0, -s, 0.0, 1.0, 0.0, s, 0.0, c);
    vec3 position = scale * (turn * inPosition.xyz) / unitsPerRadius;
    vec3 normal = turn * inNormal.xyz;

    // In hyperbolic space the tree's own coordinates are those in which straight
    // lines look straight, so that shadow rays can use the same triangles.
    vec4 point = vec4(position, 1.0);
    vec4 direction = vec4(normal, hyperbolic ? dot(normal, position) : 0.0);
    worldPosition = model * point;
    worldNormal = model * direction;
    cameraPosition = modelView * point;
    gl_Position = projection * cameraPosition;
}
