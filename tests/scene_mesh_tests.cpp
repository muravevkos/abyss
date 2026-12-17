#include "abyss/SceneMesh.hpp"
#include <cassert>
#include <cmath>
#include <stdexcept>
int main() {
 auto box=abyss::makeBox(2.f,4.f,6.f);
 assert(box.vertices.size()==24);
 assert(box.indices.size()==36);
 for(const auto index:box.indices) assert(index<box.vertices.size());
 abyss::SceneMesh combined;
 abyss::Transform a{};
 a.position={10,20,30};
 abyss::appendTransformed(combined,box,a);
 assert(combined.vertices.size()==24);
 assert(std::abs(combined.vertices[0].x-9.f)<1e-5f);
 assert(std::abs(combined.vertices[0].y-18.f)<1e-5f);
 abyss::Transform b{};
 b.position={-20,0,50};
 b.scale={2,1,1};
 abyss::appendTransformed(combined,box,b);
 assert(combined.vertices.size()==48);
 assert(combined.indices.size()==72);
 assert(combined.indices[36]==24);
 for(const auto index:combined.indices) assert(index<combined.vertices.size());
 bool invalid=false;
 try { (void)abyss::makeBox(0,1,1); } catch(const std::invalid_argument&) {invalid=true;}
 assert(invalid);
}
