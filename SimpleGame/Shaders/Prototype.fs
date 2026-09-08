#version 330 core
in vec4 v_Color;
in vec2 v_Pixel;
in vec2 v_TexCoord;
out vec4 FragColor;
uniform vec2 u_View;
uniform vec4 u_Lights[3]; // screen x/y, radius, intensity
uniform float u_Time;
uniform bool u_World;
uniform bool u_Atmosphere;
uniform bool u_Textured;
uniform sampler2D u_TextMask;

void main()
{
    vec3 color = v_Color.rgb;
    if (u_World && u_Atmosphere)
    {
        vec3 illumination = vec3(0.62, 0.72, 0.82);
        float warmth = 0.0;
        for (int i = 0; i < 3; ++i)
        {
            vec2 delta = (v_Pixel - u_Lights[i].xy) / vec2(1.0, 0.72);
            float falloff = max(0.0, 1.0 - length(delta) / max(u_Lights[i].z, 1.0));
            float light = falloff * falloff * u_Lights[i].w;
            illumination += vec3(1.9, 1.13, 0.42) * light;
            warmth += light;
        }
        color *= illumination;
        color += vec3(0.065, 0.025, 0.006) * warmth;
        vec2 uv = v_Pixel / u_View;
        float mist = sin(v_Pixel.x * 0.009 + v_Pixel.y * 0.012 + u_Time * 0.12)
                   * sin(v_Pixel.y * 0.007 - u_Time * 0.08);
        float fog = (0.08 + 0.09 * mist) * (1.0 - clamp(warmth, 0.0, 1.0));
        color = mix(color, vec3(0.19, 0.25, 0.27), fog);
        float vignette = smoothstep(0.26, 0.78, length((uv - 0.5) * vec2(1.05, 1.0)));
        color *= 1.0 - vignette * 0.62;
        float grain = fract(sin(dot(floor(v_Pixel), vec2(12.9898, 78.233))) * 43758.5453);
        color += (grain - 0.5) * 0.012;
    }
    float coverage = u_Textured ? texture(u_TextMask, v_TexCoord).r : 1.0;
    FragColor = vec4(color, v_Color.a * coverage);
}
