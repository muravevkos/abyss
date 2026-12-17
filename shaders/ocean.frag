#version 450
layout(location=0) in vec3 worldPosition;
layout(location=1) in vec3 worldNormal;
layout(location=2) in vec2 uv;
layout(set=0,binding=0) uniform Camera {
    mat4 viewProjection;
    vec4 cameraPosition;
    vec4 sunDirection;
} camera;
layout(location=0) out vec4 outColor;
void main(){
    vec3 n=normalize(worldNormal);
    vec3 viewDir=normalize(camera.cameraPosition.xyz-worldPosition);
    vec3 lightDir=normalize(camera.sunDirection.xyz);
    float ndv=clamp(dot(n,viewDir),0.0,1.0);
    float fresnel=0.02+0.98*pow(1.0-ndv,5.0);
    vec3 water=vec3(0.008,0.15,0.22);
    vec3 sky=vec3(0.37,0.59,0.77);
    vec3 color=mix(water,sky,fresnel);
    float sparkle=pow(max(dot(reflect(-lightDir,n),viewDir),0.0),192.0);
    color+=sparkle*vec3(1.0,0.88,0.64)*0.8;
    outColor=vec4(color,1.0);
}