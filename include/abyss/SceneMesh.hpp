#pragma once
#include "abyss/World.hpp"
#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace abyss {
struct SceneVertex {
 float x,y,z;
 float nx,ny,nz;
 float u,v;
};
struct SceneMesh {
 std::vector<SceneVertex> vertices;
 std::vector<std::uint32_t> indices;
};
inline SceneMesh makeBox(float width,float height,float depth) {
 if(!(std::isfinite(width)&&std::isfinite(height)&&std::isfinite(depth))||
    width<=0||height<=0||depth<=0) throw std::invalid_argument("Invalid box dimensions");
 const float x=width*.5f,y=height*.5f,z=depth*.5f;
 struct Face { std::array<float,3> n; std::array<std::array<float,3>,4> corners; };
 const std::array<Face,6> faces{{
  {{{0,0,1}},{{{{-x,-y,z}},{{x,-y,z}},{{x,y,z}},{{-x,y,z}}}}},
  {{{0,0,-1}},{{{{x,-y,-z}},{{-x,-y,-z}},{{-x,y,-z}},{{x,y,-z}}}}},
  {{{1,0,0}},{{{{x,-y,z}},{{x,-y,-z}},{{x,y,-z}},{{x,y,z}}}}},
  {{{-1,0,0}},{{{{-x,-y,-z}},{{-x,-y,z}},{{-x,y,z}},{{-x,y,-z}}}}},
  {{{0,1,0}},{{{{-x,y,z}},{{x,y,z}},{{x,y,-z}},{{-x,y,-z}}}}},
  {{{0,-1,0}},{{{{-x,-y,-z}},{{x,-y,-z}},{{x,-y,z}},{{-x,-y,z}}}}}
 }};
 SceneMesh mesh;
 constexpr std::array<std::array<float,2>,4> uv{{{{0,0}},{{1,0}},{{1,1}},{{0,1}}}};
 for(const auto& face:faces) {
  const auto base=static_cast<std::uint32_t>(mesh.vertices.size());
  for(std::size_t i=0;i<4;++i) {
   const auto& p=face.corners[i];
   mesh.vertices.push_back({p[0],p[1],p[2],face.n[0],face.n[1],face.n[2],uv[i][0],uv[i][1]});
  }
  mesh.indices.insert(mesh.indices.end(),{base,base+1,base+2,base,base+2,base+3});
 }
 return mesh;
}
inline void appendTransformed(SceneMesh& destination,const SceneMesh& source,const Transform& transform) {
 const auto& t=transform.position;
 const auto& s=transform.scale;
 if(!std::isfinite(t.x)||!std::isfinite(t.y)||!std::isfinite(t.z)||
    !std::isfinite(s.x)||!std::isfinite(s.y)||!std::isfinite(s.z)||
    s.x<=0||s.y<=0||s.z<=0) throw std::invalid_argument("Invalid scene transform");
 const auto& q=transform.rotation;
 const double norm=q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w;
 if(!std::isfinite(norm)||norm<1e-12) throw std::invalid_argument("Invalid rotation");
 const double inv=1.0/std::sqrt(norm);
 const double x=q.x*inv,y=q.y*inv,z=q.z*inv,w=q.w*inv;
 auto rotate=[&](double& px,double& py,double& pz) {
  const double tx=2*(y*pz-z*py),ty=2*(z*px-x*pz),tz=2*(x*py-y*px);
  px+=w*tx+(y*tz-z*ty);
  py+=w*ty+(z*tx-x*tz);
  pz+=w*tz+(x*ty-y*tx);
 };
 const auto offset=static_cast<std::uint32_t>(destination.vertices.size());
 for(const auto& vertex:source.vertices) {
  double px=vertex.x*s.x,py=vertex.y*s.y,pz=vertex.z*s.z;
  rotate(px,py,pz);
  double nx=vertex.nx/s.x,ny=vertex.ny/s.y,nz=vertex.nz/s.z;
  rotate(nx,ny,nz);
  const auto length=std::sqrt(nx*nx+ny*ny+nz*nz);
  destination.vertices.push_back({float(px+t.x),float(py+t.y),float(pz+t.z),
    float(nx/length),float(ny/length),float(nz/length),vertex.u,vertex.v});
 }
 for(const auto index:source.indices) destination.indices.push_back(offset+index);
}
}
