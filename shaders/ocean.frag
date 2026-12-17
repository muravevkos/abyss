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
// Two world-space, incommensurate ripples avoid identical specular details per FFT tile.
vec2 microSlope(vec2 p) {
    vec2 a=normalize(vec2(0.82,0.57));
    vec2 b=normalize(vec2(-0.43,0.90));
    float phaseA=dot(p,a)*2.71;
    float phaseB=dot(p,b)*4.13;
    return a*(0.027*cos(phaseA))+b*(0.016*cos(phaseB));
}
void main(){
    vec2 slope=microSlope(worldPosition.xz);
    vec3 n=normalize(worldNormal+vec3(-slope.x,0.0,-slope.y));
    vec3 viewDir=normalize(camera.cameraPosition.xyz-worldPosition);
    vec3 lightDir=normalize(camera.sunDirection.xyz);
    float ndv=clamp(dot(n,viewDir),0.0,1.0);
    float fresnel=0.02+0.98*pow(1.0-ndv,5.0);
    vec3 water=vec3(0.008,0.075,0.105);
    vec3 sky=vec3(0.27,0.44,0.55);
    vec3 color=mix(water,sky,fresnel);
    float sparkle=pow(max(dot(reflect(-lightDir,n),viewDir),0.0),512.0);
    color+=sparkle*vec3(1.0,0.88,0.64)*0.14;
    float distance=length(camera.cameraPosition.xyz-worldPosition);
    float haze=1.0-exp(-distance*0.00055);
    color=mix(color,vec3(0.34,0.49,0.58),haze);
    outColor=vec4(color,1.0);
}