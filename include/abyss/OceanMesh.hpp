#pragma once
#include "abyss/FftOcean.hpp"
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>
namespace abyss {
// Interleaved GPU-ready ocean mesh in a right-handed coordinate system (Y up).
// Each vertex has position, normal, and UV; indices are uint32 triangles.
struct OceanVertex {
 float x{},y{},z{},nx{},ny{},nz{},u{},v{};
};
struct OceanMesh {
 std::vector<OceanVertex> vertices;
 std::vector<std::uint32_t> indices;
 std::size_t resolution{};
 double extentMeters{};
};
inline std::optional<OceanMesh> buildOceanMesh(const FftOcean::Frame& frame) {
 const auto n=frame.resolution;
 if(n<8||n>512||!std::isfinite(frame.domainMeters)||frame.domainMeters<=0||
    frame.height.size()!=n*n||frame.slopeX.size()!=n*n||frame.slopeZ.size()!=n*n)return std::nullopt;
 OceanMesh mesh;
 mesh.resolution=n;
 mesh.extentMeters=frame.domainMeters;
 mesh.vertices.reserve((n+1)*(n+1));
 mesh.indices.reserve(n*n*6);
 // n+1 vertices duplicate the periodic seam: correct UV interpolation and
 // identical seam height/normal, without wrapping triangles across the patch.
 for(std::size_t z=0;z<=n;++z)for(std::size_t x=0;x<=n;++x){
  const auto ix=x%n,iz=z%n,i=iz*n+ix;
  const double h=frame.height[i],sx=frame.slopeX[i],sz=frame.slopeZ[i];
  if(!std::isfinite(h)||!std::isfinite(sx)||!std::isfinite(sz))return std::nullopt;
  const double inv=1/std::sqrt(1+sx*sx+sz*sz);
  const double px=(double(x)/n-.5)*frame.domainMeters;
  const double pz=(double(z)/n-.5)*frame.domainMeters;
  mesh.vertices.push_back({float(px),float(h),float(pz),
    float(-sx*inv),float(inv),float(-sz*inv),
    float(double(x)/n),float(double(z)/n)});
 }
 const auto stride=n+1;
 for(std::size_t z=0;z<n;++z)for(std::size_t x=0;x<n;++x){
  const auto a=std::uint32_t(z*stride+x),b=a+1,c=a+std::uint32_t(stride),d=c+1;
  // Counterclockwise viewed from +Y: (a,c,b), (b,c,d).
  mesh.indices.insert(mesh.indices.end(),{a,c,b,b,c,d});
 }
 return mesh;
}
}
