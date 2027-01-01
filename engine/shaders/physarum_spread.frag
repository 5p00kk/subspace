// The trails of the slime mold: what the agents leave behind is added, each cell becomes the average of
// itself and the eight around it, and all of it fades.

uniform vec2 size;
uniform sampler2D trail;
uniform sampler2D marks;
uniform float deposit;
uniform float kept;
uniform float loss;
uniform float blur;
uniform float exposure;

in vec2 screen;

out vec4 outTrail;  // green follows red slowly, and is what is shown

void main()
{
    // Between the cells the graphics card mixes them by itself. At these four places that gives all nine
    // the same weight.
    vec2 aside = (2.0 / 3.0) / size;
    float sum = 0.0;
    for (int i = 0; i < 4; ++i)
    {
        vec2 place = screen + aside * vec2(i % 2 == 0 ? -1.0 : 1.0, i < 2 ? -1.0 : 1.0);
        sum += texture(trail, place).r + 255.0 * deposit * texture(marks, place).g;
    }
    ivec2 cell = ivec2(gl_FragCoord.xy);
    vec2 before = texelFetch(trail, cell, 0).rg;
    float here = before.r + 255.0 * deposit * texelFetch(marks, cell, 0).g;
    float now = max(mix(here, 0.25 * sum, blur) * kept - loss, 0.0);
    outTrail = vec4(now, mix(before.g, now, exposure), 0.0, 0.0);
}
