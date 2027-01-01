// Boxes that are made without any vertex data. Joined after physarum_lab.glsl.

uniform mat4 view;
uniform mat4 projection;

out vec3 worldPosition;
flat out vec3 normal;  // into the room

void main()
{
    const vec2 corners[6] = vec2[6](vec2(-1.0, -1.0), vec2(1.0, -1.0), vec2(1.0, 1.0),
                                    vec2(-1.0, -1.0), vec2(1.0, 1.0), vec2(-1.0, 1.0));
    vec2 corner = corners[gl_VertexID % 6];
    int side = gl_VertexID / 6;
    int axis = side / 2;
    float way = side % 2 == 0 ? -1.0 : 1.0;
    vec3 place = axis == 0 ? vec3(way, corner) : axis == 1 ? vec3(corner.x, way, corner.y) : vec3(corner, way);
    vec3 outwards = way * vec3(axis == 0, axis == 1, axis == 2);

    normal = part == 0 ? -outwards : outwards;
    worldPosition = part == 0 ? roomMiddle + roomHalf * place : caseMiddle + caseHalf * place;
    gl_Position = projection * view * vec4(worldPosition, 1.0);
}
