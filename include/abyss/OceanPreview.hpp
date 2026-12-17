#pragma once
#include "abyss/FftOcean.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
namespace abyss {
// Deterministic software reference renderer. Used for visual regression and
// as a target for Vulkan compute/graphics parity; it does not use a GPU.
struct PreviewImage {
 int width{},height{};
 std::vector<std::uint8_t> rgb;
};
class OceanPreview {
 static double clamp01(double x){return std::clamp(x,0.0,1.0);}
 static double mix(double a,double b,double t){return a*(1-t)+b*t;}
 static double sample(const std::vector<double>& field,int n,double u,double v) {
  u=u-std::floor(u);v=v-std::floor(v);
  double fx=u*n,fz=v*n;
  int x=int(fx),z=int(fz);
  double tx=fx-x,tz=fz-z;
  auto at=[&](int a,int b){return field[(b%n)*n+(a%n)];};
  return mix(mix(at(x,z),at(x+1,z),tx),mix(at(x,z+1),at(x+1,z+1),tx),tz);
 }
public:
 static PreviewImage render(const FftOcean::Frame& frame,int width,int height) {
  PreviewImage image;
  if(width<1||height<1||width>4096||height>4096||frame.resolution<8||
     frame.height.size()!=frame.resolution*frame.resolution||
     frame.slopeX.size()!=frame.height.size()||frame.slopeZ.size()!=frame.height.size()||
     !(frame.domainMeters>0))return image;
  image.width=width;image.height=height;
  image.rgb.resize(std::size_t(width)*height*3);
  const int n=int(frame.resolution);
  constexpr double pi=3.14159265358979323846;
  // Camera: 5 m above sea, tilted slightly down; sample ocean at a ray
  // intersection with the mean sea plane. This is a visual approximation,
  // not exact displaced-surface ray tracing.
  for(int py=0;py<height;++py)for(int px=0;px<width;++px) {
   const double sx=(2*(px+.5)/width-1)*double(width)/height;
   const double sy=1-2*(py+.5)/height;
   double dx=sx*.62,dy=sy*.62-.23,dz=1;
   double len=std::sqrt(dx*dx+dy*dy+dz*dz);
   dx/=len;dy/=len;dz/=len;
   double r=0,g=0,b=0;
   if(dy>=-.0001) {
    double horizon=clamp01((dy+.08)*4);
    r=mix(.56,.10,horizon);g=mix(.72,.32,horizon);b=mix(.84,.60,horizon);
   } else {
    double distance=std::min(4000.0,5.0/-dy);
    double wx=dx*distance,wz=dz*distance;
    double u=wx/frame.domainMeters,v=wz/frame.domainMeters;
    double h=sample(frame.height,n,u,v);
    // First-order correction to mean-plane intersection.
    distance=std::clamp((5.0-h)/-dy,0.0,4000.0);
    wx=dx*distance;wz=dz*distance;
    u=wx/frame.domainMeters;v=wz/frame.domainMeters;
    double slopeX=sample(frame.slopeX,n,u,v);
    double slopeZ=sample(frame.slopeZ,n,u,v);
    double inv=1/std::sqrt(1+slopeX*slopeX+slopeZ*slopeZ);
    double nx=-slopeX*inv,ny=inv,nz=-slopeZ*inv;
    // Schlick Fresnel for air/water with F0 ~= 0.020.
    double cosView=clamp01(-(nx*dx+ny*dy+nz*dz));
    double fresnel=.020+.980*std::pow(1-cosView,5);
    double sun=std::pow(clamp01(nx*.34+ny*.87+nz*.35),120);
    double crest=clamp01((std::hypot(slopeX,slopeZ)-.25)*2);
    double haze=clamp01(distance/1600);
    r=mix(.012,.36,fresnel)+sun*.55+crest*.12;
    g=mix(.18,.58,fresnel)+sun*.45+crest*.18;
    b=mix(.25,.72,fresnel)+sun*.32+crest*.20;
    r=mix(r,.53,haze*.65);g=mix(g,.68,haze*.65);b=mix(b,.77,haze*.65);
   }
   const auto i=(std::size_t(py)*width+px)*3;
   image.rgb[i]=std::uint8_t(std::lround(255*clamp01(r)));
   image.rgb[i+1]=std::uint8_t(std::lround(255*clamp01(g)));
   image.rgb[i+2]=std::uint8_t(std::lround(255*clamp01(b)));
  }
  return image;
 }
};
}
