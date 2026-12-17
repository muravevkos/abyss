#include "abyss/OceanMesh.hpp"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
static void require(bool b,const char* m){if(!b){std::cerr<<"FAIL "<<m<<'\n';std::exit(1);}}
int main(){
 auto ocean=abyss::FftOcean::create({});require(bool(ocean),"ocean");
 auto frame=ocean->evaluate(2.5);
 auto mesh=abyss::buildOceanMesh(frame);require(bool(mesh),"mesh");
 const auto n=frame.resolution;
 require(mesh->vertices.size()==(n+1)*(n+1),"vertex count");
 require(mesh->indices.size()==n*n*6,"index count");
 for(auto index:mesh->indices)require(index<mesh->vertices.size(),"index range");
 for(std::size_t z=0;z<=n;++z){
  auto& a=mesh->vertices[z*(n+1)];
  auto& b=mesh->vertices[z*(n+1)+n];
  require(a.y==b.y&&a.nx==b.nx&&a.ny==b.ny&&a.nz==b.nz,"x seam continuity");
  require(a.u==0&&b.u==1,"x seam UV");
 }
 for(std::size_t x=0;x<=n;++x){
  auto& a=mesh->vertices[x];
  auto& b=mesh->vertices[n*(n+1)+x];
  require(a.y==b.y&&a.nx==b.nx&&a.ny==b.ny&&a.nz==b.nz,"z seam continuity");
 }
 for(const auto& v:mesh->vertices){
  double length=v.nx*v.nx+v.ny*v.ny+v.nz*v.nz;
  require(v.ny>0&&std::abs(length-1)<1e-5,"upward unit normal");
  require(std::isfinite(v.y),"finite height");
 }
 for(std::size_t i=0;i<mesh->indices.size();i+=3){
  const auto& a=mesh->vertices[mesh->indices[i]];
  const auto& b=mesh->vertices[mesh->indices[i+1]];
  const auto& c=mesh->vertices[mesh->indices[i+2]];
  const double ux=b.x-a.x,uz=b.z-a.z,vx=c.x-a.x,vz=c.z-a.z;
  require(uz*vx-ux*vz>0,"upward triangle winding");
 }
 frame.height[0]=std::numeric_limits<double>::quiet_NaN();
 require(!abyss::buildOceanMesh(frame),"reject NaN");
 std::cout<<"mesh vertices="<<mesh->vertices.size()<<" triangles="<<mesh->indices.size()/3<<"\n";
}