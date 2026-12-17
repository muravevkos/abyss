#include "abyss/Ocean.hpp"
#include <cmath>
#include <cstdio>
#include <limits>
int main() {
    abyss::Ocean ocean;
    const double bound = ocean.guaranteedHorizontalEigenvalueLowerBound();
    if (!(bound > 0.0 && bound <= 1.0)) return 1;
    int checks = 0;
    for (int ti=0;ti<9;++ti) for(int x=-25;x<=25;++x) for(int z=-25;z<=25;++z) {
        const auto d = ocean.diagnoseMapping(x*1.3,z*1.7,ti*0.71);
        if (!d.locallyInvertible || d.minEigenvalue + 1e-12 < bound) return 2;
        const auto p = ocean.sample(x*1.3,z*1.7,ti*0.71).position;
        const auto h = ocean.tryHeightWorld(p.x,p.z,ti*0.71);
        if (!h || std::abs(*h-p.y)>1e-6) return 3;
        ++checks;
    }
    const double nan=std::numeric_limits<double>::quiet_NaN();
    if (ocean.tryHeightWorld(nan,0,0).has_value()) return 4;
    if (abyss::checkedBuoyancy(ocean,{nan,0,0},1,1,0).valid) return 5;
    if (abyss::checkedBuoyancy(ocean,{0,0,0},-1,1,0).valid) return 6;
    const auto b=abyss::checkedBuoyancy(ocean,{0,-100,0},1,2,0);
    if (!b.valid || std::abs(b.value.force.y - 2*1025.0*9.81)>1e-8) return 7;
    std::printf("physics_contract checks=%d uniform_eigenvalue_lower_bound=%.9f\n",checks,bound);
}
