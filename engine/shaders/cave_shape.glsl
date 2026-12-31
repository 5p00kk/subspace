// The shape of the cave's floor and of the light in it. See cave.cpp, which this must match.

const vec3 caveSun = vec3(-0.277258, 0.693145, -0.665419);
const vec2 caveSlant = caveSun.xz / caveSun.y;  // how far the light goes aside for each unit down
const float roofHeight = 10.0;
const float aimHeight = 2.0;
const float holeSize = 3.3;

float caveGroundHeight(vec2 p)
{
    float r = length(p);
    return 0.10 * sin(0.8 * p.x + 0.5 * p.y + 1.0) + 0.08 * sin(-0.6 * p.x + 1.1 * p.y) + 0.04 * sin(2.3 * p.x - 1.7 * p.y + 2.0) +
           0.35 * exp(-r * r / 7.0) + 0.035 * pow(max(r - 9.0, 0.0), 1.5);
}

vec3 caveGroundAt(vec2 p)
{
    const vec2 e = vec2(0.02, 0.0);
    float here = caveGroundHeight(p);
    return vec3(here, (vec2(caveGroundHeight(p + e.xy), caveGroundHeight(p + e.yx)) - here) / e.x);
}
