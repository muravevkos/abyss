#include "abyss/Ocean.hpp"
#include <cstdlib>
#include <cmath>
#include <iostream>
static void require(bool ok) { if (!ok) { std::cerr << "Ocean assertion failed\n"; std::exit(1); } }
int main() {
    abyss::Ocean ocean;
    for (double t : {0.0,1.0,10.0,100.0}) for(int x=-20;x<=20;x+=5) {
        auto s=ocean.sample(x,3.5,t);
        require(std::isfinite(s.position.y));
        require(std::abs(abyss::dot(s.normal,s.normal)-1.0)<1e-9);
        require(s.normal.y>0.0);
        const double eps=1e-5;
        auto a=ocean.sample(x+eps,3.5,t).position-ocean.sample(x-eps,3.5,t).position;
        auto b=ocean.sample(x,3.5+eps,t).position-ocean.sample(x,3.5-eps,t).position;
        auto numeric=abyss::normalized(abyss::cross(b,a));
        require(abyss::dot(s.normal,numeric)>0.99999);
    }
    auto dry=abyss::buoyancy(ocean,{0,100,0},1,2,0);
    auto wet=abyss::buoyancy(ocean,{0,-100,0},1,2,0);
    require(dry.submergedFraction==0 && dry.force.y==0);
    require(wet.submergedFraction==1 && std::abs(wet.force.y-1025*9.81*2)<1e-8);
    require(abyss::buoyancy(ocean,{0,0,0},0,2,0).force.y==0);
    std::cout << "Ocean sampling, normals, and buoyancy tests passed\n";
}
