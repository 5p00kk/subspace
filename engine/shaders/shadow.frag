// Works out once how much sunlight reaches each spot of the desert floor. The
// trees and the sun stand still, so the answer can be kept. Joined after space.glsl.

in vec2 screen;

uniform vec3 sunDirection;
uniform float turn;    // different in every pass; the passes are added up
uniform float radius;  // which part of the sun to aim at: 0 is the middle, 1 the rim
uniform float share;   // weight of this pass

out vec4 outLight;

void main()
{
    vec2 position = (screen * 2.0 - 1.0) * shadowReach;

    // Turning the pattern differently for each spot hides the steps between passes.
    float angle = turn + 6.2832 * fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453);
    vec3 sun = aimAtSun(sunDirection, radius * vec2(cos(angle), sin(angle)));
    float height = groundAt(position).x + 0.01;

    // In the cave only this spot is ever in the sun.
    if (cave && holeAt(throughHole(intoSpace(vec3(position.x, height, position.y))), 1.0) <= 0.0)
    {
        outLight = vec4(share);
        return;
    }

    // Dunes throw shadows too. Walk towards the sun until we are above all of them. In
    // hyperbolic space the ground curves away too quickly for that to matter.
    float lit = 1.0;
    vec3 from = vec3(position.x, height, position.y);
    for (float way = 0.15; !cave && !hyperbolic && from.y + way * sun.y < highestGround; way += 0.15)
    {
        vec3 there = from + way * sun;
        if (groundAt(there.xz).x > there.y)
        {
            lit = 0.0;
            break;
        }
    }

    vec4 point = vec4(from, 1.0);
    if (hyperbolic)
    {
        // Go "position" along the floor and then straight up.
        float r = max(length(position), 1e-6);
        height /= unitsPerRadius;
        point = cosh(height) * vec4(sinh(r / unitsPerRadius) / r * vec3(position.x, 0.0, position.y),
                                    cosh(r / unitsPerRadius));
        point.y = sinh(height);
    }
    outLight = vec4(share * lit * sunlightAt(point, vec4(sun, hyperbolic ? 1.0 : 0.0)));
}
