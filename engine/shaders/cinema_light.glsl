// What the picture on the screen does to the hall. Joined after cinema.glsl.

uniform sampler2D picture;
uniform float pictureShape;  // width / height
uniform float brightness;    // of the projector
uniform float fade;
uniform vec3 eye;
uniform float spot;          // the lamp above our seat, from 0 to 1

const vec3 lampColor = vec3(1.0, 0.50, 0.18);

// Unevenness of several sizes, mostly between -0.3 and 0.3. "covers" is how much of "place" one pixel
// covers: what is too fine for that is left out.
float roughAt(vec2 place, float covers)
{
    float sum = 0.0;
    float weight = 0.5;
    for (int i = 0; i < 4 && covers < 1.1; ++i)
    {
        sum += weight * (softNoise(place) - 0.5) * (1.0 - smoothstep(0.35, 1.1, covers));
        place = mat2(0.8, -0.6, 0.6, 0.8) * place * 2.17 + 7.3;
        covers *= 2.17;
        weight *= 0.62;
    }
    return sum;
}

// Half of its width and height. All of it is in its place, whatever its shape.
vec2 pictureHalf()
{
    float shape = photoHalf.x / photoHalf.y;
    return pictureShape > shape ? vec2(photoHalf.x, photoHalf.x / pictureShape) : vec2(photoHalf.y * pictureShape, photoHalf.y);
}

// The picture at a place, measured from its middle. Black outside.
vec3 pictureAt(vec2 place, float level)
{
    vec2 way = place / pictureHalf();
    vec2 outside = max(abs(way) - 1.0, 0.0);
    return outside.x + outside.y > 0.0 ? vec3(0.0) : brightness * textureLod(picture, 0.5 + 0.5 * vec2(way.x, -way.y), level).rgb;
}

// One colour for everything.
vec3 wholePicture()
{
    return brightness * textureLod(picture, vec2(0.5), 20.0).rgb;
}

// The lamp high above our seat. "wrap" is how far the light gets around an edge: 0 for hard
// things, and more for what is soft.
vec3 spotLight(vec3 place, vec3 normal, float wrap)
{
    vec3 lamp = vec3(0.0, floorHeight(vec2(0.0, seatZ)) + 8.0, seatZ + 0.6);
    vec3 way = lamp - place;
    float square = dot(way, way);
    way /= sqrt(square);
    float cone = smoothstep(0.950, 0.996, way.y);
    float around = 0.010 / (1.0 + 0.3 * dot(place - lamp + vec3(0.0, 8.0, 0.0), place - lamp + vec3(0.0, 8.0, 0.0)));
    return spot * vec3(1.0, 0.84, 0.62) * (50.0 * cone * max((dot(normal, way) + wrap) / (1.0 + wrap), 0.0) / square + around);
}

// The light that reaches a surface, from six parts of the screen.
vec3 screenLight(vec3 place, vec3 normal, float wrap)
{
    float level = log2(max(float(textureSize(picture, 0).x) / 3.0, 1.0));
    vec2 halfSize = pictureHalf();
    float area = 4.0 * halfSize.x * halfSize.y / 6.0;
    vec3 sum = vec3(0.0);
    for (int i = 0; i < 6; ++i)
    {
        vec2 part = vec2(float(i % 3 - 1) * 0.667, i < 3 ? -0.5 : 0.5) * halfSize;
        vec3 way = photoMiddle + vec3(part, 0.0) - place;
        float square = dot(way, way);
        way /= sqrt(square);
        float facing = max((dot(normal, way) + wrap) / (1.0 + wrap), 0.0) * max(-way.z, 0.0);
        sum += pictureAt(part, level) * facing * area / (3.14 * square + area);
    }

    // And what all of the hall sends back. Our eyes get used to dark pictures.
    vec3 whole = wholePicture();
    float used = 6.0 / (0.35 + dot(whole, vec3(0.3, 0.6, 0.1)));
    return used * (sum + 0.022 * whole) + (0.0006 + 0.0050 * brightness) * vec3(1.0, 0.8, 0.8) + spotLight(place, normal, wrap);
}

vec3 screenLight(vec3 place, vec3 normal)
{
    return screenLight(place, normal, 0.15);
}

vec3 finish(vec3 color, vec3 place)
{
    return fade * toScreen(color * exp(-length(place - eye) / 75.0));
}
