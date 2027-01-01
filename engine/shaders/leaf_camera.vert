// A camera made of leaves, see leaf_camera.cpp.

layout(location = 0) in vec4 inPosition;
layout(location = 1) in vec4 inNormal;

uniform mat4 place;  // -> the camera's frame
uniform mat4 projection;

out vec3 local;
out vec3 inCamera;
out vec3 facing;
out vec2 onSurface;  // for leaves the same as on trees, or the kind of surface in x

void main()
{
    local = inPosition.xyz;
    onSurface = vec2(inNormal.w, inPosition.w);
    inCamera = (place * vec4(local, 1.0)).xyz;
    facing = mat3(place) * inNormal.xyz;
    gl_Position = projection * vec4(inCamera, 1.0);
}
