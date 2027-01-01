// Fairy chimneys, boulders and rubble of the moon look: soft, pale layers of ash, and hard, dark
// stone on top. The big shape is real, and what is smaller than its triangles is added here.
// Joined after moon_air.glsl.

uniform vec3 shift;  // so that no two stones look alike

out vec4 outColor;

void main()
{
    vec4 point = ontoSpace(worldPosition);
    vec3 facing = normalize(localNormal);
    vec4 normal = worldNormal / sqrt(max(product(worldNormal, worldNormal), 1e-12));
    vec3 p = local + shift;
    float pixel = max(length(dFdx(local)), length(dFdy(local)));

    // Rough all over, down to the size of a pixel.
    vec3 slope = vec3(0.0);
    float grit = 0.0;
    float weight = 0.45;
    float size = 0.19;
    for (int i = 0; i < 4; ++i)
    {
        float seen = 1.0 - smoothstep(0.25, 0.70, pixel / size);
        vec4 bump = vec4(0.5, vec3(0.0));
        if (seen > 0.0)
        {
            bump = mix(bump, steepNoise(p / size + 13.0 * float(i)), seen);
        }
        slope += mix(0.26, 0.32, hard) * bump.yzw;
        grit += weight * bump.x;
        weight *= 0.60;
        size *= 0.42;
    }
    grit = grit / 0.98;

    // Thin layers of ash, one on top of the other.
    float wavy = p.y + 0.10 * quickNoise(1.3 * p) + 0.03 * quickNoise(5.0 * p);
    float layers = 0.55 * quickNoise(vec2(2.3 * wavy, 3.0 + shift.x)) + 0.45 * quickNoise(vec2(7.1 * wavy, 9.0 + shift.x));
    float fine = quickNoise(vec2(31.0 * wavy, 5.0)) * (1.0 - smoothstep(0.01, 0.04, pixel));
    slope.y += (1.0 - hard) * 1.3 * (fine - 0.4) * (1.0 - smoothstep(0.01, 0.04, pixel));
    vec3 bumpy = normalize(facing - (slope - facing * dot(slope, facing)));

    vec3 ash = mix(vec3(0.100, 0.096, 0.091), vec3(0.215, 0.204, 0.188), smoothstep(0.25, 0.75, layers));
    ash = mix(ash, vec3(0.128, 0.098, 0.079), 0.60 * smoothstep(0.62, 0.80, quickNoise(vec2(1.1 * wavy, 21.0 + shift.x))));
    ash *= 0.85 + 0.25 * fine;
    vec3 basalt = mix(vec3(0.030, 0.031, 0.034), vec3(0.082, 0.080, 0.078), smoothstep(0.3, 0.7, quickNoise(2.1 * p + 7.0)));
    vec3 color = mix(ash, basalt, hard) * (0.15 + 1.7 * grit);

    // Dark streaks run down below the hard stone, and dust lies wherever it is flat enough.
    float streaks = smoothstep(0.50, 0.75, quickNoise(vec3(4.5 * p.x, 0.35 * p.y, 4.5 * p.z)));
    color *= 1.0 - 0.38 * streaks * (1.0 - hard) * (1.0 - smoothstep(0.5, 0.9, facing.y));
    float dust = smoothstep(0.55, 0.90, bumpy.y + 0.35 * (grit - 0.5));
    color = mix(color, vec3(0.115, 0.112, 0.109) * (0.4 + 1.2 * grit), 0.60 * dust);
    color *= mix(0.55, 1.0, open);  // dirt stays in the cracks

    vec3 toSun = flatSun(point);
    float lit = smoothstep(-0.05, 0.12, dot(facing, toSun));
    lit *= lit > 0.0 ? moonShadow(point, normal) : 1.0;
    vec3 light = lightSurface(color, dot(bumpy, toSun), bumpy.y, lit, open, 0.0);

    // From below, the bright ground lights it a little. And then there is the planet.
    light += color * vec3(0.080, 0.096, 0.120) * open * (0.5 - 0.5 * bumpy.y);
    light += color * vec3(0.150, 0.138, 0.190) * open * max(dot(bumpy, towardPlanet(vec3(0.0, 1.0, 0.0), toSun)), 0.0);
    outColor = vec4(toScreen(addDust(light, point)), 1.0);
}
