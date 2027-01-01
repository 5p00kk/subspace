// What our hands wear and hold, see hand_things.cpp.

layout(location = 0) in vec4 inPosition;  // and the height
layout(location = 1) in vec4 inNormal;    // and the kind of surface

uniform mat4 place;  // -> the camera's frame
uniform mat4 projection;

out vec3 local;
out vec3 inCamera;
out vec3 facing;
flat out float kind;

void main()
{
    local = inPosition.xyz;
    kind = inNormal.w;
    inCamera = (place * vec4(local, 1.0)).xyz;
    facing = mat3(place) * inNormal.xyz;
    gl_Position = projection * vec4(inCamera, 1.0);
}
