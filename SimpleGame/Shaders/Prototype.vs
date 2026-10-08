#version 330 core
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec4 a_Color;
layout(location = 2) in vec2 a_TexCoord;
layout(location = 3) in float a_Depth;
layout(location = 4) in vec3 a_InstancePosition;
layout(location = 5) in vec3 a_InstanceScale;
layout(location = 6) in vec2 a_InstanceRotation; // cosine, sine
layout(location = 7) in float a_InstanceOpacity;
layout(location = 8) in vec4 a_Joints;
layout(location = 9) in vec4 a_Weights;
uniform bool u_PlayerSkinned;
uniform mat4 u_PlayerBones[11];
uniform bool u_RigidEquipment;
uniform mat4 u_EquipmentTransform;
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
        vec3 position = a_Position;
        if (u_PlayerSkinned)
        {
            mat4 skin = u_PlayerBones[int(a_Joints.x)] * a_Weights.x
                      + u_PlayerBones[int(a_Joints.y)] * a_Weights.y
                      + u_PlayerBones[int(a_Joints.z)] * a_Weights.z
                      + u_PlayerBones[int(a_Joints.w)] * a_Weights.w;
            position = (skin * vec4(position, 1.0)).xyz;
        }
        if (u_RigidEquipment)
            position = (u_EquipmentTransform * vec4(position, 1.0)).xyz;

        vec3 local = position * a_InstanceScale;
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
    }
    v_Pixel = pixel;
    gl_Position = vec4(pixel.x / u_View.x * 2.0 - 1.0,
                       1.0 - pixel.y / u_View.y * 2.0, depth, 1.0);
}
