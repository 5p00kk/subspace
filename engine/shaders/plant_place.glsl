// Where a plant stands, for the vertex shaders of everything that belongs to it.

uniform mat4 model;       // place of the plant -> world
uniform mat4 modelView;
uniform mat4 projection;
uniform float scale;
uniform float yaw;

vec3 turned(vec3 v)
{
    float c = cos(yaw);
    float s = sin(yaw);
    return vec3(c * v.x + s * v.z, v.y, -s * v.x + c * v.z);
}
