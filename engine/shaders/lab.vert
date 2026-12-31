
// One box of the lab, made without any vertex data. Joined after lab_size.glsl.

uniform int box;
uniform mat4 view;
uniform mat4 projection;

out vec3 worldPosition;
flat out vec3 outwards;

void main()
{
    // Six sides of two triangles. Seen from outside, their corners go counterclockwise.
    const vec2 corners[6] = vec2[6](vec2(0.0, 0.0), vec2(1.0, 0.0), vec2(1.0, 1.0),
                                    vec2(0.0, 0.0), vec2(1.0, 1.0), vec2(0.0, 1.0));
    int side = gl_VertexID / 6;
    int axis = side % 3;
    bool high = side >= 3;
    vec2 corner = corners[gl_VertexID % 6];
    corner = high ? corner : corner.yx;

    vec3 place = vec3(0.0);
    place[axis] = high ? 1.0 : 0.0;
    place[(axis + 1) % 3] = corner.x;
    place[(axis + 2) % 3] = corner.y;
    outwards = vec3(0.0);
    outwards[axis] = high ? 1.0 : -1.0;

    worldPosition = mix(lowCornerOf(box), highCornerOf(box), place);
    gl_Position = projection * view * vec4(worldPosition, 1.0);
}
