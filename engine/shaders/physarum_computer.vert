// The computer in the room with the slime mold, see terminal.cpp.

layout(location = 0) in vec4 placeAndV;
layout(location = 1) in vec4 normalAndU;

uniform mat4 view;
uniform mat4 projection;
uniform mat4 model;

out vec3 local;
out vec3 worldPosition;
out vec3 normal;
out vec2 uv;

void main()
{
    local = placeAndV.xyz;
    uv = vec2(normalAndU.w, placeAndV.w);
    normal = mat3(model) * normalAndU.xyz;
    vec4 place = model * vec4(local, 1.0);
    worldPosition = place.xyz;
    gl_Position = projection * view * place;
}
