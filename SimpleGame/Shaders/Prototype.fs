#version 330 core
in vec4 v_Color;
in vec2 v_Pixel;
in vec2 v_TexCoord;
in float v_SurfaceMix;
out vec4 FragColor;
uniform vec2 u_View;
uniform vec4 u_Lights[3]; // screen x/y, radius, intensity
uniform vec3 u_LightColors[3];
uniform float u_Time;
uniform bool u_World;
uniform bool u_Atmosphere;
uniform bool u_Textured;
uniform bool u_UiImage;
uniform bool u_ColorTexture;
uniform bool u_RigidEquipment;
uniform bool u_AuthoredPose;
uniform bool u_AuthoredAlphaPass;
uniform vec4 u_ModelTint;
uniform sampler2D u_TextMask;
uniform sampler2DArray u_CaveTiles;
uniform int u_CaveSurface;
uniform vec2 u_CaveRepeats[20];
uniform bool u_HDRScene;
uniform vec3 u_EnvironmentColor;

vec3 toLinear(vec3 c)
{
    return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c));
}

vec4 caveTile(int layer)
{
    return texture(u_CaveTiles, vec3(v_TexCoord / u_CaveRepeats[layer], float(layer)));
}

vec3 regionFloor(int region, float pattern)
{
    int layer = 2 + region * 3;
    float path = 1.0 - smoothstep(3.0, 8.0, v_SurfaceMix + (pattern - 0.5) * 4.0);
    float details = smoothstep(0.55, 0.82, pattern) * (1.0 - path);
    vec3 ground = mix(caveTile(layer).rgb, caveTile(layer+2).rgb, details);
    return mix(ground, caveTile(layer+1).rgb, path);
}

vec3 regionFloor(int region)
{
    return regionFloor(region, caveTile(16 + region).r);
}

vec3 caveFloor()
{
    if (u_CaveSurface == 1)
    {
        vec3 rock = mix(caveTile(0).rgb, caveTile(1).rgb, v_SurfaceMix);
        vec4 slate = caveTile(14), pebbles = caveTile(15);
        rock = mix(rock, slate.rgb, slate.a * (1.0 - v_SurfaceMix) * 0.65);
        return mix(rock, pebbles.rgb, pebbles.a * 0.65);
    }
    // Match the world-region rule, with a narrow two-region transition band.
    vec2 p = v_TexCoord;
    float x = p.x + 17.0*sin(p.y*0.013), z = p.y + 17.0*sin(p.x*0.011);
    int eastWest = x > 0.0 ? 1 : 3, northSouth = z < 0.0 ? 0 : 2;
    float delta = abs(x) - abs(z);
    if (delta > 12.0) return regionFloor(eastWest);
    if (delta < -12.0) return regionFloor(northSouth);
    float nsMask = caveTile(16 + northSouth).r, ewMask = caveTile(16 + eastWest).r;
    float edgeBend = (nsMask + ewMask - 1.0) * 4.0 * (1.0 - abs(delta) / 12.0);
    vec3 ns = regionFloor(northSouth, nsMask), ew = regionFloor(eastWest, ewMask);
    // Blend across the axes at the hub, where three or four materials can meet.
    if (abs(x) < 4.0) ew = mix(regionFloor(3), regionFloor(1), smoothstep(-4.0, 4.0, x));
    if (abs(z) < 4.0) ns = mix(regionFloor(0), regionFloor(2), smoothstep(-4.0, 4.0, z));
    return mix(ns, ew, smoothstep(-12.0, 12.0, delta + edgeBend));
}

void main()
{
    if (u_AuthoredPose && ((v_Color.a < 0.999) != u_AuthoredAlphaPass)) discard;
    if (u_UiImage)
    {
        FragColor = texture(u_TextMask, v_TexCoord) * v_Color;
        return;
    }
    vec3 color = v_Color.rgb;
    if (u_CaveSurface != 0) color *= caveFloor() * 2.0;
    if (u_ColorTexture) color *= texture(u_TextMask, v_TexCoord).rgb * u_ModelTint.rgb;
    else if (u_RigidEquipment) color *= u_ModelTint.rgb;
    if (u_World && u_HDRScene) color = toLinear(max(color, vec3(0.0)));
    if (u_World && u_Atmosphere)
    {
        vec3 illumination = u_EnvironmentColor;
        vec3 lightTint = vec3(0.0);
        for (int i = 0; i < 3; ++i)
        {
            vec2 delta = (v_Pixel - u_Lights[i].xy) / vec2(1.0, 0.72);
            float falloff = max(0.0, 1.0 - length(delta) / max(u_Lights[i].z, 1.0));
            float light = falloff * falloff * u_Lights[i].w;
            illumination += u_LightColors[i] * light;
            lightTint += u_LightColors[i] * light;
        }
        color *= illumination;
        color += lightTint * 0.018;
    }
    float coverage = u_Textured ? texture(u_TextMask, v_TexCoord).r : 1.0;
    FragColor = vec4(color, v_Color.a * coverage);
}
