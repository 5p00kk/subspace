// Wet stone with moss on top. Joined after space.glsl.

in vec3 local;
in vec3 localNormal;

out vec4 outColor;

// A picture laid onto the stone from the top and from two sides, so that it is stretched nowhere. Its bumps turn the
// normal, which is in the rock's own frame like everything here.
vec4 wrapped(sampler2D colors, sampler2D slopes, vec3 place, vec3 stepX, vec3 stepY, vec3 share, inout vec3 normal)
{
    vec4 seen = vec4(0.0);
    vec3 rise = vec3(0.0);
    if (share.y > 0.01)
    {
        seen += share.y * detailAt(colors, place.xz, stepX.xz, stepY.xz);
        rise.xz += share.y * textureGrad(slopes, place.xz, stepX.xz, stepY.xz).rg;
    }
    if (share.x > 0.01)
    {
        seen += share.x * detailAt(colors, place.zy, stepX.zy, stepY.zy);
        rise.zy += share.x * textureGrad(slopes, place.zy, stepX.zy, stepY.zy).rg;
    }
    if (share.z > 0.01)
    {
        seen += share.z * detailAt(colors, place.xy, stepX.xy, stepY.xy);
        rise.xy += share.z * textureGrad(slopes, place.xy, stepX.xy, stepY.xy).rg;
    }
    normal = normalize(normal - 0.9 * (rise - dot(rise, normal) * normal));
    return seen;
}

void main()
{
    vec4 point = ontoSpace(worldPosition);
    vec3 up = normalize(localNormal);
    vec3 share = pow(abs(up), vec3(5.0));
    share = max(share / (share.x + share.y + share.z) - 0.02, 0.0);
    share /= share.x + share.y + share.z;

    // Everything is smaller on a rock than on the ground.
    const float smaller = 0.62;
    vec3 stepX = dFdx(local);
    vec3 stepY = dFdy(local);
    vec3 onStone = up;
    float size = smaller * stoneTile;
    vec4 rough = wrapped(stoneColors, stoneSlopes, local / size, stepX / size, stepY / size, share, onStone);
    vec3 color = stoneColor(local.xz + local.y, 0.5) * rough.rgb;
    vec3 bumpy = onStone;

    // Moss likes the top, and breaks up into small patches farther down.
    float patches = 0.55 * softNoise(local * 6.5 + 11.0) + 0.45 * softNoise(local * 15.0 + 5.0);
    float cover = 0.72 * up.y + 1.7 * (patches - 0.5);
    if (cover > 0.35)
    {
        vec3 onMoss = up;
        size = smaller * mossTile;
        vec4 tufts = wrapped(mossColors, mossSlopes, local / size, stepX / size, stepY / size, share, onMoss);
        float moss = smoothstep(0.52, 0.60, cover + 0.30 * (tufts.a - 0.5));
        color *= 1.0 - 0.45 * smoothstep(0.38, 0.52, cover);  // little light gets to the stone beside it
        color = mix(color, mossColor(1.7 * local.xz + local.y, 0.5) * tufts.rgb, moss);
        bumpy = normalize(mix(onStone, onMoss, moss));
    }

    // Little light gets to the foot of the rock.
    float open = mix(0.35, 1.0, smoothstep(-0.05, 0.40, local.y));
    breakLight = jungle ? breakAt(intoFlat(point)) : 0.0;
    vec4 normal = turnIntoSpace(point, bumpy);  // rocks are not turned
    color = lightSurface(color, product(normal, directionToSun(point)), bumpy.y, 1.0, open, 0.0);
    color = addMist(color, length(cameraPosition.xyz / cameraPosition.w) * unitsPerRadius,
                    normalize(cameraPosition.xyz), cameraUp, cameraSun);
    color += shafts(normalize(cameraPosition.xyz), length(cameraPosition.xyz / cameraPosition.w) * unitsPerRadius, cameraUp, cameraSun);
    outColor = vec4(toScreen(color), 1.0);
}
