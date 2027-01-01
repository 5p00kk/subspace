// A cloudy ball with a kernel inside. Joined after mold.glsl.

in vec2 onBall;
in vec3 middle;
in vec3 worldPlace;
flat in float radius;
flat in float shade;
flat in vec3 seed;

uniform int tree;

out vec4 outColor;

void main()
{
    // Not perfectly round.
    float angle = atan(onBall.y, onBall.x);
    float bumps = 0.06 * sin(2.0 * angle + 6.3 * shade) + 0.035 * sin(3.0 * angle + 17.0 * shade);
    float r = length(onBall) / (1.0 + bumps);
    float soft = max(fwidth(r), 1e-4);
    float alpha = 1.0 - smoothstep(1.0 - soft, 1.0 + 0.5 * soft, r);
    if (alpha <= 0.0)
    {
        discard;
    }
    float depth = sqrt(max(1.0 - r * r, 0.0));
    vec3 normal = vec3(onBall, depth);  // towards the right, up, and us

    // The skin is brightest where we look along it. Inside floats a blurred kernel.
    float skin = pow(1.0 - depth, 1.6);
    vec2 kernelAt = onBall - 0.35 * vec2(sin(40.0 * shade), cos(40.0 * shade));
    float kernel = exp(-5.0 * dot(kernelAt, kernelAt));
    float cloudy = softNoise(seed + 2.6 * normal) * 0.6 + softNoise(seed + 8.0 * normal) * 0.4;
    float veins = 1.0 - smoothstep(0.0, 0.09, abs(softNoise(seed * 1.7 + 3.4 * normal) - 0.5));
    float bright = 0.13 + 0.20 * skin + 0.34 * kernel * (0.5 + cloudy) + 0.20 * cloudy + 0.06 * veins * depth;
    bright *= mix(0.45, 1.25, shade) * (0.75 + 0.25 * onBall.y);

    // Wet: two small highlights.
    float shine = smoothstep(0.965, 0.99, dot(normal, normalize(vec3(-0.45, 0.60, 0.66)))) +
                  0.5 * smoothstep(0.985, 0.996, dot(normal, normalize(vec3(-0.10, 0.75, 0.65))));
    shine *= 0.55;
    if (radius > 1.0)
    {
        // A whole planet: dry, and dark between its threads.
        shine = 0.0;
        bright *= 0.45 * (0.35 + 1.3 * softNoise(7.0 * normal + 3.0));
    }

    vec3 place = middle * (1.0 - radius * depth / max(length(middle), 1e-3));

    // Violet, most of all in the kernel, and some berries more than others.
    float violet = clamp(0.30 + 0.45 * kernel + 0.50 * (fract(shade * 7.0) - 0.4), 0.0, 1.0);
    vec3 tint = mix(vec3(0.94, 0.90, 1.0), vec3(0.62, 0.36, 1.10), violet);
    vec3 color = tint * moldColor(tree, 1.15 * bright, worldPlace, place) + shine * moldLight * nearness(tree, place);
    outColor = vec4(toScreen(color), alpha);  // alpha decides how many samples are covered
}
