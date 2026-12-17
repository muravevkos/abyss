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
 vec3 sun=normalize(camera.sunDirection.xyz);
 float diffuse=max(dot(n,sun),0.0);
 float ambient=0.28+0.12*max(n.y,0.0);
 vec3 albedo=vec3(0.52,0.48,0.37);
 float stripe=step(0.84,fract(worldPosition.y*0.075));
 albedo=mix(albedo,vec3(0.85,0.72,0.46),stripe*0.24);
 vec3 color=albedo*(ambient+diffuse*0.78);
 float distance=length(camera.cameraPosition.xyz-worldPosition);
 color=mix(color,vec3(0.34,0.49,0.58),1.0-exp(-distance*0.00055));
 outColor=vec4(color,1.0);
}
