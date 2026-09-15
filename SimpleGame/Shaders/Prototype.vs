#version 330 core
layout(location = 0) in vec2 a_Position;
layout(location = 1) in vec4 a_Color;
layout(location = 2) in vec2 a_TexCoord;
layout(location = 3) in float a_Depth;
uniform vec2 u_View;
out vec4 v_Color;
out vec2 v_Pixel;
out vec2 v_TexCoord;
void main()
{
    v_Color = a_Color;
    v_TexCoord = a_TexCoord;
    v_Pixel = a_Position;
    gl_Position = vec4(a_Position.x / u_View.x * 2.0 - 1.0,
                       1.0 - a_Position.y / u_View.y * 2.0, a_Depth, 1.0);
}
