#version 330 core
in vec2 v_UV;
out vec4 FragColor;
uniform sampler2D u_Scene;
uniform sampler2D u_Blur;
uniform sampler2D u_Bloom;
uniform bool u_Enabled;
uniform float u_BloomStrength;
uniform float u_VignetteStrength;
uniform float u_EdgeBlurStrength;
uniform vec2 u_EdgeRange;
uniform float u_Exposure;
uniform float u_Time;

vec3 toDisplay(vec3 c)
{
    return mix(c * 12.92, 1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), c));
}
void main()
{
    vec3 color = texture(u_Scene, v_UV).rgb;
    // Normalized elliptical mask: every edge softens, independent of window aspect ratio.
    float radius = length((v_UV - 0.5) * 2.0);
    float edge = smoothstep(u_EdgeRange.x, u_EdgeRange.y, radius);
    if (u_Enabled)
    {
        color = mix(color, texture(u_Blur, v_UV).rgb, edge * u_EdgeBlurStrength);
        color += texture(u_Bloom, v_UV).rgb * u_BloomStrength;
        vec2 pixel = vec2(v_UV.x, 1.0 - v_UV.y) * vec2(textureSize(u_Scene, 0));
        float mist = sin(pixel.x * 0.009 + pixel.y * 0.012 + u_Time * 0.12)
                   * sin(pixel.y * 0.007 - u_Time * 0.08);
        color = mix(color, vec3(0.030, 0.051, 0.059), (0.045 + 0.035 * mist));
        color *= 1.0 - edge * u_VignetteStrength;
    }
    // ACES fitted curve; tone mapping/display encoding stay active when artistic FX are off.
    color = max(color * u_Exposure, vec3(0.0));
    color = clamp((color * (2.51 * color + 0.03)) / (color * (2.43 * color + 0.59) + 0.14), 0.0, 1.0);
    color = toDisplay(color);
    if (u_Enabled)
    {
        float grain = fract(sin(dot(floor(gl_FragCoord.xy), vec2(12.9898, 78.233))) * 43758.5453);
        color += (grain - 0.5) * 0.008;
    }
    FragColor = vec4(clamp(color, 0.0, 1.0), 1.0);
}
