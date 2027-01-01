// The shape of the cinema. Units; these must match cinema.cpp.

const float slope = 0.22;
const float slopeBegin = -20.0;
const float bend = 300.0;
const float aisleDistance = 24.0;
const float seatZ = -3.0;
const float curtainZ = 9.0;
const vec3 screenMiddle = vec3(0.0, 17.0, -34.0);
const vec2 screenHalf = vec2(23.8, 13.5);
const vec3 photoMiddle = screenMiddle;  // the largest that fits
const vec2 photoHalf = vec2(23.5, 13.2);

// A small device on the arm of our seat shows the data of the photo. Its display faces our eyes.
uniform vec3 captionMiddle;
uniform vec3 captionRight;  // both of length 1
uniform vec3 captionUp;
uniform vec2 captionHalf;

const vec3 projector = vec3(0.0, 21.0, curtainZ - 0.6);

// Which row a place on the floor belongs to. Rows are bent, so this is not just z.
float rowAt(vec2 place)
{
    return place.y + place.x * place.x / bend;
}

float floorHeight(vec2 place)
{
    float up = rowAt(place) - slopeBegin;
    return slope * 0.5 * (up + sqrt(up * up + 4.0));
}
