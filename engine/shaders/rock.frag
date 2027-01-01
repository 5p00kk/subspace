// Wet stone with moss on top. Joined after space.glsl.

in vec3 local;
in vec3 localNormal;
in vec4 worldNormal;

out vec4 outColor;

void main()
{
    vec4 point = ontoSpace(worldPosition);
    vec4 normal = worldNormal / sqrt(max(product(worldNormal, worldNormal), 1e-12));
    vec3 up = normalize(localNormal);

    // Look at the noise from the side that the surface faces most.
    vec3 side = abs(up);
    vec2 place = side.y > max(side.x, side.z) ? local.xz : (side.x > side.z ? local.zy : local.xy);
    float grit = 0.45 * softNoise(place * 24.0) + 0.55 * softNoise(place * 67.0);

    float cover = up.y + 0.9 * (mossNoise(place * 2.2 + 11.0) - 0.5);
    float moss = smoothstep(0.55, 0.85, cover);
    vec3 color = mix(stoneColor(place, grit), mossColor(place * 1.7, grit), moss);

    // Little light gets to the foot of the rock.
    float open = mix(0.35, 1.0, smoothstep(-0.05, 0.40, local.y));
    breakLight = jungle ? breakAt(intoFlat(point)) : 0.0;
    color = lightSurface(color, product(normal, directionToSun(point)), up.y, 1.0, open, 0.0);
    color = addMist(color, length(cameraPosition.xyz / cameraPosition.w) * unitsPerRadius,
                    normalize(cameraPosition.xyz), cameraUp, cameraSun);
    color += shafts(normalize(cameraPosition.xyz), length(cameraPosition.xyz / cameraPosition.w) * unitsPerRadius, cameraUp, cameraSun);
    curtainShine = curtainLight > 0.0 ? 1.5 * color * curtainGlow(intoFlat(point), normalize(turnIntoFlat(point, normal))) : vec3(0.0);
    outColor = vec4(toScreen(color), 1.0);
}
