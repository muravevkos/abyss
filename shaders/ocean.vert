#version 450
layout(location=0) in vec3 inPosition;
layout(location=1) in vec3 inNormal;
layout(location=2) in vec2 inUv;
layout(set=0,binding=0) uniform Camera {
    mat4 viewProjection;
    vec4 cameraPosition;
    vec4 sunDirection;
} camera;
layout(location=0) out vec3 worldPosition;
layout(location=1) out vec3 worldNormal;
layout(location=2) out vec2 uv;
void main(){
    int tileX=gl_InstanceIndex % 15 - 7;
    int tileZ=gl_InstanceIndex / 15 - 7;
    // Keep the 15x15 patch grid centered on the moving camera.\n    vec2 center=floor(camera.cameraPosition.xz/256.0)*256.0;\n    worldPosition=inPosition+vec3(center.x+float(tileX)*256.0,0.0,center.y+float(tileZ)*256.0);
    worldNormal=normalize(inNormal);
    uv=inUv;
    gl_Position=camera.viewProjection*vec4(worldPosition,1.0);
}