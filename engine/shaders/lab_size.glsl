
// How big the things in the lab are, in units.

const vec3 roomSize = vec3(9.0, 6.6, 8.0);  // half the width, the height, and half the depth
const float planterSize = 1.5;              // half the width of the soil
const float planterRim = 0.12;
const float planterTop = 0.35;              // must match lab.hpp

// The lab is made of two boxes.
const int roomBox = 0;
const int planterBox = 1;

vec3 lowCornerOf(int box)
{
    return box == roomBox ? vec3(-roomSize.x, 0.0, -roomSize.z)
                          : vec3(-planterSize - planterRim, -0.1, -planterSize - planterRim);
}

vec3 highCornerOf(int box)
{
    return box == roomBox ? roomSize : vec3(planterSize + planterRim, planterTop, planterSize + planterRim);
}
