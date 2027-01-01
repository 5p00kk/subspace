// The lab look: a closed white room with a planter in the middle. How it
// is lit and painted, and what its mirrors show. Joined after trees.glsl and lab_size.glsl.

uniform vec3 eyePosition;
uniform vec3 sunDirection;  // towards the lamps
uniform float pixelAngle;   // radians that one pixel covers
uniform float switchGlow;   // from 0 to 1, for the light switch
uniform float doorOpen;     // the same for the door

struct LabHit
{
    float distance;
    vec3 position;
    vec3 normal;
    bool planter;
};

// 1 on a line "wide" to each side of zero, softened over a pixel.
float lineAt(float away, float wide, float pixel)
{
    return (1.0 - smoothstep(max(wide - pixel, 0.0), wide + pixel, abs(away))) * min(1.0, 2.0 * wide / pixel);
}

// 1 inside a rectangle around zero.
float plateAt(vec2 away, vec2 size, float pixel)
{
    vec2 inside = smoothstep(-pixel, pixel, size - abs(away));
    return inside.x * inside.y;
}

// Distance to the closest multiple of "size".
float toGrid(float place, float size)
{
    return place - size * round(place / size);
}

// Where a ray goes into and out of a box.
vec2 throughBox(vec3 low, vec3 high, vec3 from, vec3 inverseMove)
{
    vec3 a = (low - from) * inverseMove;
    vec3 b = (high - from) * inverseMove;
    vec3 near = min(a, b);
    vec3 far = max(a, b);
    return vec2(max(near.x, max(near.y, near.z)), min(far.x, min(far.y, far.z)));
}

// The side of a box that a point lies on, pointing outwards.
vec3 sideOfBox(vec3 low, vec3 high, vec3 position)
{
    vec3 place = (position - 0.5 * (low + high)) / (0.5 * (high - low));
    vec3 size = abs(place);
    vec3 side = step(size.yzx, size) * step(size.zxy, size);
    return normalize(side * sign(place));
}

LabHit findRoom(vec3 from, vec3 direction)
{
    vec3 inverseMove = invert(direction);
    vec3 low = lowCornerOf(roomBox);
    float far = max(throughBox(low, roomSize, from, inverseMove).y, 0.0);
    vec3 position = from + far * direction;
    LabHit hit = LabHit(far, position, -sideOfBox(low, roomSize, position), false);

    vec3 boxLow = lowCornerOf(planterBox);
    vec3 boxHigh = highCornerOf(planterBox);
    vec2 through = throughBox(boxLow, boxHigh, from, inverseMove);
    if (through.x < through.y && through.x > 0.0 && through.x < far)
    {
        position = from + through.x * direction;
        hit = LabHit(through.x, position, sideOfBox(boxLow, boxHigh, position), true);
    }
    return hit;
}

// Light from the nine lamps in the ceiling, and what the white walls scatter around.
vec3 labLight(vec3 position, vec3 normal, float shadow)
{
    float direct = 0.0;
    for (int i = 0; i < 9; ++i)
    {
        vec3 lamp = vec3(6.0 * float(i % 3 - 1), roomSize.y + 0.1, 5.2 * float(i / 3 - 1));
        vec3 way = lamp - position;
        float square = dot(way, way) + 0.8;
        direct += max(dot(normal, way), 0.0) * max(way.y, 0.0) / (square * square);
    }

    // Corners are a little darker.
    vec3 room = vec3(roomSize.x - abs(position.x), min(position.y, roomSize.y - position.y), roomSize.z - abs(position.z));
    vec3 near = (1.0 - abs(normal)) * 0.30 * exp(-1.5 * max(room, 0.0));
    float open = (1.0 - near.x) * (1.0 - near.y) * (1.0 - near.z);
    return vec3(0.97, 1.0, 1.03) * (8.0 * direct * shadow + 0.50 * open);
}

float fineNoise(vec2 place)
{
    return 0.5 * softNoise(place) + 0.5 * softNoise(place * 2.7 + 5.0);
}

// A small light switch beside the door. "place" is measured from the middle of the door's foot, and its own must match lab.cpp.
void addSwitch(vec2 place, float pixel, inout vec3 color, inout float gloss)
{
    vec2 middle = place - vec2(-2.0, 1.35);
    if (max(abs(middle.x), abs(middle.y)) > 0.3)
    {
        return;
    }
    const vec2 size = vec2(0.070, 0.105);  // half its width and height
    color *= 1.0 - 0.40 * exp(-32.0 * length(max(abs(middle + vec2(0.0, 0.012)) - size, 0.0)));
    float plate = plateAt(middle, size, pixel);
    color = mix(color, vec3(0.70, 0.70, 0.67), plate);
    gloss = mix(gloss, 0.25, plate);

    // The rocker leans out at the top, and catches the light there.
    const vec2 rocker = vec2(0.032, 0.056);
    float inside = plateAt(middle, rocker, pixel);
    color = mix(color, vec3(0.80, 0.80, 0.77) * mix(0.62, 1.08, smoothstep(-0.006, 0.006, middle.y)), inside);
    vec2 toSide = abs(middle) - rocker;
    color *= 1.0 - 0.65 * lineAt(max(toSide.x, toSide.y), 0.004, pixel);

    // A tiny lamp, so that you find it.
    float lamp = 1.0 - smoothstep(0.007 - pixel, 0.007 + pixel, length(middle - vec2(0.0, -0.082)));
    float halo = exp(-34.0 * length(middle - vec2(0.0, -0.082)));
    color = mix(color, vec3(0.95, 0.38, 0.05), lamp) + vec3(1.1, 0.45, 0.06) * switchGlow * (2.0 * lamp + halo);
}

// The door slides open to both sides, and behind it is nothing but the dark. There is another one like it in sliding_door.glsl.
void addDoor(vec2 place, float pixel, inout vec3 color, inout float gloss)
{
    const vec2 size = vec2(1.15, 1.45);  // half its width and height
    vec2 middle = vec2(place.x, place.y - size.y);
    float frame = plateAt(middle - vec2(0.0, 0.06), size + vec2(0.17, 0.11), pixel);
    if (frame > 0.0)
    {
        color = mix(color, vec3(0.20, 0.21, 0.22), frame);
        color *= 1.0 - 0.6 * lineAt(max(abs(middle.x) - size.x - 0.17, abs(middle.y - 0.06) - size.y - 0.11), 0.012, pixel);

        float slid = abs(place.x) - doorOpen * (size.x - 0.04);  // from the edge where the leaves meet

        // Two leaves of brushed gray metal with grooves.
        float leaf = plateAt(middle, size, pixel);
        float brushed = softNoise(vec2(place.x * 9.0, place.y * 260.0));
        vec3 metal = vec3(0.335, 0.350, 0.365) * (0.93 + 0.14 * mix(brushed, 0.5, smoothstep(0.002, 0.012, pixel)));
        metal *= 1.0 - 0.75 * lineAt(slid, 0.008, pixel);
        metal *= 1.0 - 0.35 * lineAt(place.y - 0.75, 0.010, pixel) - 0.35 * lineAt(place.y - 2.45, 0.010, pixel);
        metal *= 1.0 + 0.30 * lineAt(place.y - 0.730, 0.006, pixel) + 0.30 * lineAt(place.y - 2.430, 0.006, pixel);
        metal *= 1.0 - 0.45 * exp(-14.0 * max(size.x - abs(middle.x), 0.0)) - 0.35 * exp(-14.0 * max(size.y - middle.y, 0.0));

        float shut = doorOpen > 0.0 ? smoothstep(-pixel, pixel, slid) : 1.0;
        color = mix(color, metal * shut, leaf);
        gloss = mix(gloss, 0.35 * shut, leaf);
    }
}

// "place" is along the wall and up. "panel" is how far the closest gaps between the panels are,
// and "number" is a random one for each panel.
void paintWall(vec2 place, vec2 panel, float number, bool door, float pixel, inout vec3 color, inout float gloss)
{
    // White panels with thin gaps, worn edges and a screw in every corner.
    color = vec3(0.80, 0.81, 0.82) * (0.975 + 0.05 * number) * (0.985 + 0.03 * fineNoise(place * 38.0));
    float gap = max(lineAt(panel.x, 0.006, pixel), lineAt(panel.y, 0.006, pixel));
    float edge = max(lineAt(panel.x - 0.012, 0.005, pixel), lineAt(panel.y + 0.012, 0.005, pixel));
    color *= (1.0 - 0.72 * gap) * (1.0 + 0.10 * edge);
    float screw = length(abs(panel) - vec2(0.075));
    color *= 1.0 - 0.45 * lineAt(screw - 0.014, 0.003, pixel) - 0.20 * (1.0 - smoothstep(0.011 - pixel, 0.011 + pixel, screw));
    gloss = 0.10;

    // A gray skirting board, and otherwise nothing but white.
    color = mix(color, vec3(0.30, 0.31, 0.32), smoothstep(-pixel, pixel, 0.20 - place.y));
    color *= 1.0 - 0.5 * lineAt(place.y - 0.20, 0.006, pixel);

    // A single door, in the wall we face at the start, and the light switch.
    if (door)
    {
        addDoor(place, pixel, color, gloss);
        addSwitch(place, pixel, color, gloss);
    }
}

void wallAt(vec3 position, vec3 normal, float pixel, inout vec3 color, inout float gloss)
{
    bool side = abs(normal.x) > 0.5;
    vec2 place = vec2(side ? position.z * sign(normal.x) : -position.x * sign(normal.z), position.y);
    vec2 panel = vec2(toGrid(place.x - 0.8, 1.6), toGrid(place.y - 0.25, 1.55));
    float number = randomIn(round((place - vec2(0.8, 0.25)) / vec2(1.6, 1.55) + 0.5) + 3.0 * normal.xz + 9.0);
    paintWall(place, panel, number, normal.z > 0.5, pixel, color, gloss);
}

// "gap" is how far the closest gaps between the panels are, and "lamp" the middle of the
// closest lamp.
void paintCeiling(vec2 place, vec2 gap, vec2 lamp, float pixel, inout vec3 color, inout vec3 glow)
{
    color = vec3(0.74, 0.75, 0.76) * (0.97 + 0.06 * fineNoise(place * 60.0));
    color *= 1.0 - 0.55 * max(lineAt(gap.x, 0.008, pixel), lineAt(gap.y, 0.008, pixel));

    // The lamps: bright panes behind a fine grid.
    float pane = plateAt(lamp, vec2(1.42, 0.52), pixel);
    color = mix(color, vec3(0.22), plateAt(lamp, vec2(1.50, 0.60), pixel));
    float bars = max(lineAt(toGrid(lamp.x, 0.142), 0.005, pixel), lineAt(toGrid(lamp.y, 0.130), 0.005, pixel));
    glow += vec3(5.6, 5.9, 6.2) * pane * (1.0 - 0.45 * bars) * (1.0 - 0.35 * lineAt(lamp.x, 0.025, pixel));
}

void ceilingAt(vec2 place, float pixel, inout vec3 color, inout vec3 glow)
{
    vec2 gap = vec2(toGrid(place.x - 0.5, 1.0), toGrid(place.y - 0.6, 1.0));
    vec2 lamp = vec2(place.x - 6.0 * clamp(round(place.x / 6.0), -1.0, 1.0), place.y - 5.2 * clamp(round(place.y / 5.2), -1.0, 1.0));
    paintCeiling(place, gap, lamp, pixel, color, glow);
}

// "gap" is how far the closest gaps between the tiles are, and "number" a random one for each.
void paintFloor(vec2 place, vec2 gap, float number, float pixel, inout vec3 color, inout float gloss)
{
    // Polished tiles with tiny specks.
    float specks = fineNoise(place * 130.0);
    color = vec3(0.50, 0.515, 0.53) * mix(0.90 + 0.20 * specks, 1.0, smoothstep(0.004, 0.03, pixel));
    color *= 0.975 + 0.05 * number;
    color *= 1.0 - 0.45 * max(lineAt(gap.x, 0.005, pixel), lineAt(gap.y, 0.005, pixel));
    gloss = 1.0;

    // It is dark where the planter meets the floor.
    vec2 beyond = abs(place) - planterSize - planterRim;
    float away = max(beyond.x, beyond.y);
    color *= 1.0 - 0.45 * exp(-7.0 * max(away, 0.0));
}

void floorAt(vec2 place, float pixel, inout vec3 color, inout float gloss)
{
    vec2 gap = vec2(toGrid(place.x, 1.2), toGrid(place.y, 1.2));
    paintFloor(place, gap, randomIn(round(place / 1.2 - 0.5) + 40.0), pixel, color, gloss);
}

void planterAt(vec3 position, vec3 normal, float pixel, inout vec3 color, inout float gloss)
{
    gloss = 0.25;
    if (normal.y < 0.5)
    {
        color = vec3(0.42, 0.435, 0.45) * (1.0 - 0.5 * exp(-16.0 * position.y));  // steel
        return;
    }

    // Dark soil with moss on it, and a white rim around it.
    vec2 place = position.xz;
    float grit = 0.45 * softNoise(place * 24.0) + 0.55 * softNoise(place * 67.0);
    float moss = smoothstep(0.40, 0.62, mossNoise(place * 1.6 + 4.0));
    vec3 soil = mix(vec3(0.060, 0.042, 0.030) * (0.4 + 1.2 * grit), 1.5 * mossColor(place * 2.0, grit), moss);
    vec2 toRim = planterSize - abs(place);
    float inside = min(toRim.x, toRim.y);
    soil *= 1.0 - 0.55 * exp(-9.0 * max(inside, 0.0));
    float share = smoothstep(-pixel, pixel, inside);
    color = mix(vec3(0.72, 0.73, 0.74), soil, share);
    gloss *= 1.0 - share;
}

// The light that a surface sends back, without reflections.
vec3 shadeRoom(LabHit hit, vec3 direction, float far, out float gloss)
{
    float pixel = max(pixelAngle * far / max(abs(dot(hit.normal, direction)), 0.12), 1e-4);
    vec3 color = vec3(0.0);
    vec3 glow = vec3(0.0);
    gloss = 0.0;
    float shadow = 1.0;
    if (hit.normal.y > 0.5)
    {
        float size = 2.0 * shadowReach;
        float level = max(log2(pixel * float(textureSize(sandShadow, 0).x) / size), 0.0);
        shadow = mix(0.35, 1.0, textureLod(sandShadow, hit.position.xz / size + 0.5, level).r);
    }
    if (hit.planter)
    {
        planterAt(hit.position, hit.normal, pixel, color, gloss);
    }
    else if (hit.normal.y > 0.5)
    {
        floorAt(hit.position.xz, pixel, color, gloss);
    }
    else if (hit.normal.y < -0.5)
    {
        ceilingAt(hit.position.xz, pixel, color, glow);
    }
    else
    {
        wallAt(hit.position, hit.normal, pixel, color, gloss);
    }
    return color * labLight(hit.position, hit.normal, shadow) + glow;
}

// What a ray sees: the room, and the plant if it is in the way.
vec3 seeReflected(vec3 from, vec3 direction, float travelled)
{
    float gloss;
    LabHit hit = findRoom(from, direction);
    TreeHit found = TreeHit(-1, 0, vec2(0.0));
    float nearest = hit.distance;
    for (int tree = 0; tree < treeCount; ++tree)
    {
        searchTree(tree, toTree(tree, from), turnToTree(tree, direction) / treePlace[tree].w, false, nearest, found);
    }
    if (found.tree >= 0)
    {
        TreeSurface surface = treeSurfaceAt(found);
        vec3 normal = turnFromTree(found.tree, surface.normal);
        return treeColor(found.tree, surface.local, surface.uv, dot(normal, sunDirection), normal.y,
                         -dot(normal, direction), dot(direction, sunDirection), surface.lit);
    }
    return shadeRoom(hit, direction, travelled + hit.distance, gloss);
}

float mirrorShare(float facing)
{
    return 0.04 + 0.96 * pow(1.0 - clamp(facing, 0.0, 1.0), 5.0);
}
