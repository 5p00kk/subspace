// The walls, the floor, the ceiling and the planter. Joined after lab.glsl.

uniform int box;

in vec3 worldPosition;
flat in vec3 outwards;

out vec4 outColor;

void main()
{
    vec3 way = worldPosition - eyePosition;
    float distance = length(way);
    vec3 direction = way / distance;
    bool planter = box == planterBox;
    LabHit hit = LabHit(distance, worldPosition, planter ? outwards : -outwards, planter);

    float gloss;
    vec3 color = shadeRoom(hit, direction, distance, gloss);
    float beyond = beyondDoor;
    if (beyond >= 1.0)
    {
        discard;
    }
    float share = gloss * 0.75 * mirrorShare(-dot(direction, hit.normal));
    if (share > 0.004)
    {
        vec3 bounced = reflect(direction, hit.normal);
        color = mix(color, seeReflected(hit.position + 0.002 * hit.normal, bounced, distance), share);
    }
    outColor = vec4(toScreen(color), 1.0 - beyond);
}
