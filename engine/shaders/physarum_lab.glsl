// The shape of the room with the slime mold. Units; the room must match physarum_lab.cpp.

uniform int part;  // 0 for the room, and 1 for the case of the screen

const vec3 roomHalf = vec3(7.0, 3.0, 7.0);
const vec3 roomMiddle = vec3(0.0, 3.0, 0.0);
const vec2 screenHalf = vec2(4.0, 2.5);  // as wide as PhysarumLab::screenWidth for its height
const vec3 caseHalf = vec3(screenHalf + 0.10, 0.09);
const vec3 caseMiddle = vec3(0.0, 3.05, -roomHalf.z + caseHalf.z);
const vec3 screenMiddle = caseMiddle + vec3(0.0, 0.0, caseHalf.z);
