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
const float PI=3.14159265359;
vec3 atmosphere(vec3 direction,vec3 sun) {
    float altitude=clamp(direction.y*0.5+0.5,0.0,1.0);
    vec3 horizon=vec3(0.48,0.62,0.70);
    vec3 zenith=vec3(0.12,0.30,0.51);
    vec3 sky=mix(horizon,zenith,pow(altitude,0.65));
    float glow=pow(max(dot(direction,sun),0.0),24.0);
    sky+=vec3(0.36,0.27,0.16)*glow;
    return sky;
}
vec2 microSlope(vec2 p) {
    vec2 a=normalize(vec2(0.82,0.57));
    vec2 b=normalize(vec2(-0.43,0.90));
    return a*(0.022*cos(dot(p,a)*2.71))
         +b*(0.014*cos(dot(p,b)*4.13));
}
void main() {
    vec3 n=normalize(worldNormal+vec3(-microSlope(worldPosition.xz).x,0.0,
                                      -microSlope(worldPosition.xz).y));
    vec3 v=normalize(camera.cameraPosition.xyz-worldPosition);
    vec3 sun=normalize(camera.sunDirection.xyz);
    float ndv=clamp(dot(n,v),0.001,1.0);
    float fresnel=0.0204+(1.0-0.0204)*pow(1.0-ndv,5.0);
    vec3 reflection=reflect(-v,n);
    vec3 sky=atmosphere(reflection,sun);
    float ndl=max(dot(n,sun),0.0);
    // Absorption in deep water. Fresnel controls reflected skylight.
    vec3 subsurface=vec3(0.008,0.071,0.096)*(0.55+0.45*ndl);
    vec3 color=mix(subsurface,sky,fresnel);
    // GGX microfacet sun reflection, with a deliberately finite roughness.
    vec3 h=normalize(v+sun);
    float ndh=max(dot(n,h),0.0);
    float vdh=max(dot(v,h),0.0);
    float alpha=0.11*0.11;
    float d=ndh*ndh*(alpha*alpha-1.0)+1.0;
    float D=alpha*alpha/(PI*d*d+0.00001);
    float k=(0.11+1.0)*(0.11+1.0)/8.0;
    float Gv=ndv/(ndv*(1.0-k)+k);
    float Gl=ndl/(ndl*(1.0-k)+k);
    float F=0.0204+0.9796*pow(1.0-vdh,5.0);
    float spec=min(2.0,D*Gv*Gl*F/(4.0*ndv+0.0001))*ndl;
    color+=vec3(1.0,0.91,0.75)*spec*0.32;
    float distance=length(camera.cameraPosition.xyz-worldPosition);
    float haze=1.0-exp(-distance*0.00048);
    color=mix(color,atmosphere(vec3(0.0,0.0,1.0),sun),haze);
    // Tonemap HDR highlights into the LDR swapchain.
    color=color/(1.0+color);
    outColor=vec4(pow(max(color,vec3(0.0)),vec3(1.0/2.2)),1.0);
}
