#version 330 core
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec4 a_Color;
layout(location = 2) in vec2 a_TexCoord;
layout(location = 3) in float a_Depth;
layout(location = 4) in vec3 a_InstancePosition;
layout(location = 5) in vec3 a_InstanceScale;
layout(location = 6) in vec2 a_InstanceRotation; // cosine, sine
layout(location = 7) in float a_InstanceOpacity;
uniform vec2 u_View;
uniform bool u_Instanced;
uniform vec3 u_BuildingCamera;
uniform vec4 u_BuildingBasis; // yaw cosine/sine, pitch cosine/sine
uniform float u_BuildingScale;
out vec4 v_Color;
out vec2 v_Pixel;
out vec2 v_TexCoord;
void main()
{
    v_Color = a_Color;
    v_TexCoord = a_TexCoord;
    vec2 pixel = a_Position.xy;
    float depth = a_Depth;
    if (u_Instanced)
    {
        vec3 local = a_Position * a_InstanceScale;
        float c = a_InstanceRotation.x, s = a_InstanceRotation.y;
        vec3 world = a_InstancePosition + vec3(local.x*c-local.z*s, local.y, local.x*s+local.z*c);
        vec3 p = world - u_BuildingCamera;
        float right = p.x*u_BuildingBasis.x-p.z*u_BuildingBasis.y;
        float forward = p.x*u_BuildingBasis.y+p.z*u_BuildingBasis.x;
        float down = forward*u_BuildingBasis.w-p.y*u_BuildingBasis.z;
        float nearDepth = forward*u_BuildingBasis.z+p.y*u_BuildingBasis.w;
        pixel = u_View*0.5 + vec2(right,down)*u_BuildingScale;
        depth = -nearDepth/1200.0;
        v_Color.a *= a_InstanceOpacity;
        v_TexCoord = vec2(0.0);
    }
    v_Pixel = pixel;
    gl_Position = vec4(pixel.x / u_View.x * 2.0 - 1.0,
                       1.0 - pixel.y / u_View.y * 2.0, depth, 1.0);
}
