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
layout(location = 10) in vec4 a_MonsterBody; // lean, crouch, twist, stride
layout(location = 11) in vec4 a_MonsterArms; // left/right pitch, left/right roll
layout(location = 12) in vec4 a_MonsterEffects; // brightness, flash, recoil, jaw
layout(location = 13) in vec3 a_MonsterHitAndWindup;
layout(location = 14) in vec4 a_PoseFrames;
uniform bool u_CombatMonster;
uniform bool u_AuthoredPose;
uniform samplerBuffer u_PoseRows;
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
out float v_SurfaceMix;

vec3 rotatePart(vec3 p, vec3 pivot, float pitch, float roll)
{
    if (pitch == 0.0 && roll == 0.0) return p;
    vec3 v = p - pivot;
    float cp = cos(pitch), sp = sin(pitch), cr = cos(roll), sr = sin(roll);
    float y = v.y * cp - v.z * sp;
    return pivot + vec3(v.x * cr - y * sr, v.x * sr + y * cr, v.y * sp + v.z * cp);
}

vec3 poseMonster(vec3 position)
{
    // The shared vertex attributes store a rigid motion pivot and group for combat meshes.
    int group = int(a_Joints.w);
    if (group == 1)
        position = rotatePart(position, a_Joints.xyz, a_MonsterArms.x, a_MonsterArms.z);
    else if (group == 2)
        position = rotatePart(position, a_Joints.xyz, a_MonsterArms.y, a_MonsterArms.w);
    else if (group == 3 || group == 4)
        position = rotatePart(position, a_Joints.xyz, group == 3 ? a_MonsterBody.w : -a_MonsterBody.w, 0.0);
    else if (group == 5 || group == 6)
    {
        if (group == 6)
            position = rotatePart(position, a_Joints.xyz, a_MonsterEffects.w * 0.56, 0.0);
        position = rotatePart(position, a_Weights.xyz, a_MonsterArms.y, 0.0);
    }
    float c = cos(a_MonsterBody.z), s = sin(a_MonsterBody.z);
    position.xz = mix(position.xz, vec2(position.x*c-position.z*s, position.x*s+position.z*c),
                      clamp(position.y / 0.65, 0.0, 1.0));
    position.z += max(0.0, position.y) * a_MonsterBody.x;
    position.y *= 1.0 - a_MonsterBody.y;
    return position;
}

vec3 authoredPose(vec3 position)
{
    int slot = int(a_Joints.w) * 3;
    int a = int(a_PoseFrames.x * a_PoseFrames.w) + slot;
    int b = int(a_PoseFrames.y * a_PoseFrames.w) + slot;
    vec4 p = vec4(position, 1.0);
    vec3 first = vec3(dot(texelFetch(u_PoseRows, a), p), dot(texelFetch(u_PoseRows, a+1), p),
                      dot(texelFetch(u_PoseRows, a+2), p));
    vec3 second = vec3(dot(texelFetch(u_PoseRows, b), p), dot(texelFetch(u_PoseRows, b+1), p),
                       dot(texelFetch(u_PoseRows, b+2), p));
    return mix(first, second, a_PoseFrames.z);
}

void main()
{
    v_Color = a_Color;
    v_TexCoord = a_TexCoord;
    v_SurfaceMix = a_InstanceOpacity;
    vec2 pixel = a_Position.xy;
    float depth = a_Depth;
    if (u_Instanced)
    {
        vec3 position = a_Position;
        if (u_CombatMonster)
            position = u_AuthoredPose ? authoredPose(position) : poseMonster(position);
        else if (u_PlayerSkinned)
        {
            mat4 skin = u_PlayerBones[int(a_Joints.x)] * a_Weights.x
                      + u_PlayerBones[int(a_Joints.y)] * a_Weights.y
                      + u_PlayerBones[int(a_Joints.z)] * a_Weights.z
                      + u_PlayerBones[int(a_Joints.w)] * a_Weights.w;
            position = (skin * vec4(position, 1.0)).xyz;
        }
        if (u_RigidEquipment)
            position = (u_EquipmentTransform * vec4(position, 1.0)).xyz;

        vec3 local = position * (u_CombatMonster ? vec3(a_InstanceScale.x) : a_InstanceScale);
        float c = a_InstanceRotation.x, s = a_InstanceRotation.y;
        vec3 world = a_InstancePosition + vec3(local.x*c-local.z*s, local.y, local.x*s+local.z*c);
        if (u_CombatMonster)
        {
            float recoil = max(0.0, local.y) * a_MonsterEffects.z;
            world.xz += a_MonsterHitAndWindup.xy * recoil * 0.18;
            world.y -= recoil * 0.05;
            vec3 lit = a_Color.rgb * a_MonsterEffects.x * vec3(0.82, 0.95, 1.08);
            lit *= mix(vec3(1.0), vec3(1.28, 0.74, 0.63), a_MonsterHitAndWindup.z);
            v_Color.rgb = mix(lit,
                              vec3(1.0, 0.88, 0.62), a_MonsterEffects.y);
        }
        else
            v_Color.a *= a_InstanceOpacity;
        vec3 p = world - u_BuildingCamera;
        float right = p.x*u_BuildingBasis.x-p.z*u_BuildingBasis.y;
        float forward = p.x*u_BuildingBasis.y+p.z*u_BuildingBasis.x;
        float down = forward*u_BuildingBasis.w-p.y*u_BuildingBasis.z;
        float nearDepth = forward*u_BuildingBasis.z+p.y*u_BuildingBasis.w;
        pixel = u_View*0.5 + vec2(right,down)*u_BuildingScale;
        depth = -nearDepth/1200.0;
    }
    v_Pixel = pixel;
    gl_Position = vec4(pixel.x / u_View.x * 2.0 - 1.0,
                       1.0 - pixel.y / u_View.y * 2.0, depth, 1.0);
}
