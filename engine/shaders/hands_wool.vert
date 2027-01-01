// One layer of the fluff on a woollen glove. hands.vert has bent the hand already, and the layers only
// stand out from it. Joined after hand_shape.glsl.

layout(location = 0) in vec3 inRest;
layout(location = 1) in vec3 inPlace;
layout(location = 2) in vec3 inFacing;
layout(location = 3) in vec2 inLight;

uniform mat4 projection;
uniform float layer;  // 0 on the glove, 1 at the tips of the hair

invariant gl_Position;  // both passes must agree on the depth

out vec3 atRest;
out vec3 place;
out vec3 facing;
out vec2 onCloth;
out float open;
out float sunny;

void main()
{
    // The hair is longer around the wrist, and pressed flat right in front of the eyes.
    float up = dot(inPlace - wrist.xyz, normalize(elbow.xyz - wrist.xyz));
    float size = mix(0.0026, 0.0042, smoothstep(-0.020, 0.005, up)) * mix(0.45, 1.0, smoothstep(0.06, 0.22, length(inPlace)));
    atRest = inRest;
    place = inPlace + layer * size * inFacing;
    facing = inFacing;
    onCloth = vec2(0.0);
    open = inLight.x;
    sunny = inLight.y;
    gl_Position = projection * vec4(place, 1.0);
}
