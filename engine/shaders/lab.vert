// One box of the lab, made without any vertex data. Joined after project.glsl and
// lab_size.glsl.

uniform int box;
uniform int pieces;  // along each edge, so that the walls can bend
uniform mat4 view;
uniform mat4 projection;

out vec3 worldPosition;
flat out vec3 outwards;

void main()
{
    // Six sides of two triangles. Seen from outside, their corners go counterclockwise.
    const vec2 corners[6] = vec2[6](vec2(0.0, 0.0), vec2(1.0, 0.0), vec2(1.0, 1.0),
                                    vec2(0.0, 0.0), vec2(1.0, 1.0), vec2(0.0, 1.0));
    int inSide = gl_VertexID % (6 * pieces * pieces);
    int side = gl_VertexID / (6 * pieces * pieces);
    int axis = side % 3;
    bool high = side >= 3;
    int piece = inSide / 6;
    vec2 corner = (vec2(piece % pieces, piece / pieces) + corners[inSide % 6]) / float(pieces);
    corner = high ? corner : corner.yx;

    vec3 place = vec3(0.0);
    place[axis] = high ? 1.0 : 0.0;
    place[(axis + 1) % 3] = corner.x;
    place[(axis + 2) % 3] = corner.y;
    outwards = vec3(0.0);
    outwards[axis] = high ? 1.0 : -1.0;

    worldPosition = mix(lowCornerOf(box), highCornerOf(box), place);
    gl_Position = projection * (bentRadius > 0.0 ? bend(worldPosition) : view * vec4(worldPosition, 1.0));
}
