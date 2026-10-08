#version 330 core
in vec4 v_Color;
in vec2 v_Pixel;
in vec2 v_TexCoord;
out vec4 FragColor;
uniform vec2 u_View;
uniform vec4 u_Lights[3]; // screen x/y, radius, intensity
uniform vec3 u_LightColors[3];
uniform float u_Time;
uniform bool u_World;
uniform bool u_Atmosphere;
uniform bool u_Textured;
uniform bool u_ColorTexture;
uniform bool u_PlayerSprite;
uniform vec4 u_ModelTint;
uniform sampler2D u_TextMask;
uniform bool u_HDRScene;
uniform vec3 u_EnvironmentColor;

vec3 toLinear(vec3 c)
{
    return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c));
}

void main()
{
    vec3 color = v_Color.rgb;
    if (u_PlayerSprite)
    {
        vec4 sprite = texture(u_TextMask, v_TexCoord);
        // Cutout pixels must not write depth over the floor/actors behind the quad.
        if (sprite.a < 0.5) discard;
        color *= sprite.rgb;
    }
    if (u_ColorTexture) color *= texture(u_TextMask, v_TexCoord).rgb * u_ModelTint.rgb;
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
