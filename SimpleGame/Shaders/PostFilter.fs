#version 330 core
in vec2 v_UV;
out vec4 FragColor;
uniform sampler2D u_Source;
uniform vec2 u_Direction;
uniform bool u_Extract;
uniform float u_Threshold;

vec3 readSource(vec2 uv)
{
    vec3 c = texture(u_Source, uv).rgb;
    if (u_Extract)
    {
        float brightness = max(c.r, max(c.g, c.b));
        // Soft threshold keeps lights from popping as their brightness fluctuates.
        float knee = max(u_Threshold * 0.5, 0.001);
        float soft = clamp(brightness - u_Threshold + knee, 0.0, 2.0 * knee);
        soft = soft * soft / (4.0 * knee);
        c *= max(soft, brightness - u_Threshold) / max(brightness, 0.0001);
    }
    return c;
}
void main()
{
    vec2 texel = 1.0 / vec2(textureSize(u_Source, 0));
    vec3 color;
    if (dot(u_Direction, u_Direction) == 0.0)
    {
        // Four taps for the full-to-half-resolution reduction.
        color = (readSource(v_UV + texel * vec2(-0.5, -0.5))
               + readSource(v_UV + texel * vec2( 0.5, -0.5))
               + readSource(v_UV + texel * vec2(-0.5,  0.5))
               + readSource(v_UV + texel * vec2( 0.5,  0.5))) * 0.25;
    }
    else
    {
        vec2 d = u_Direction * texel;
        color = readSource(v_UV) * 0.227027;
        color += (readSource(v_UV + d * 1.384615) + readSource(v_UV - d * 1.384615)) * 0.316216;
        color += (readSource(v_UV + d * 3.230769) + readSource(v_UV - d * 3.230769)) * 0.070270;
    }
    FragColor = vec4(color, 1.0);
}
