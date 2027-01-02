uniform float whiteness;  // 0 for the black edge that lifts our hands off what is behind them

noperspective in float across;
noperspective in float halfWide;
in float light;

out vec4 outColor;

void main()
{
    float covers = light * clamp(halfWide + 0.5 - abs(across), 0.0, 1.0);
    outColor = vec4(vec3(whiteness * covers), covers);
}
