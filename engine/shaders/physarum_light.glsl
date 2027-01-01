// The light in the room with the slime mold. Joined after physarum_lab.glsl.

uniform sampler2D trail;

const float lampX = 5.2;  // two thin lamps along the ceiling, at both sides
const float lampHalfWidth = 0.05;
const float lampHalfLength = 5.6;
const vec3 lampColor = vec3(0.62, 0.80, 1.0);

// Real ones are yellow.
vec3 moldColor(float amount)
{
    return vec3(0.0025, 0.0040, 0.0045) + vec3(1.0, 0.56, 0.035) * amount * sqrt(amount) + vec3(0.45, 0.55, 0.35) * amount * amount * amount * amount;
}

// "place" is measured from the middle of the screen. Every level is half as sharp as the one before.
vec3 screenAt(vec2 place, float level)
{
    return moldColor(textureLod(trail, 0.5 + 0.5 * place / screenHalf, level).r);
}

// What the screen sends to a place: that of some big patches, so it changes along with the picture.
vec3 screenLight(vec3 place, vec3 facing)
{
    const ivec2 patches = ivec2(4, 3);
    vec3 sum = vec3(0.0);
    for (int i = 0; i < patches.x * patches.y; ++i)
    {
        vec2 middle = (2.0 * (vec2(i % patches.x, i / patches.x) + 0.5) / vec2(patches) - 1.0) * screenHalf;
        vec3 way = screenMiddle + vec3(middle, 0.0) - place;
        float square = dot(way, way);
        way /= sqrt(square);
        sum += screenAt(middle, 7.0) * max(-way.z, 0.0) * max(dot(facing, way), 0.0) / (square + 0.3);
    }
    float area = 4.0 * screenHalf.x * screenHalf.y / float(patches.x * patches.y);
    return sum * area / 3.1416;
}

vec3 lampLight(vec3 place, vec3 facing)
{
    float sum = 0.0;
    for (int i = 0; i < 6; ++i)
    {
        vec3 lamp = vec3(i < 3 ? -lampX : lampX, 2.0 * roomHalf.y, lampHalfLength * float(i % 3 - 1) * 0.7);
        vec3 way = lamp - place;
        float square = dot(way, way);
        way /= sqrt(square);
        sum += max(way.y, 0.0) * max(dot(facing, way), 0.0) / (square + 0.3);
    }
    return 0.27 * lampColor * sum;
}

vec3 roomLight(vec3 place, vec3 facing)
{
    return 9.0 * screenLight(place, facing) + lampLight(place, facing) + 0.035 * lampColor;
}
