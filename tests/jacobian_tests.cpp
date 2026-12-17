#include "abyss/Ocean.hpp"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
static void check(bool ok, const char* message) {
    if (!ok) { std::cerr << "FAIL: " << message << '\n'; std::exit(1); }
}
int main() {
    abyss::Ocean ocean;
    constexpr double h=1e-4;
    int count=0;
    for (double t : {0.0, 0.125, 1.0, 17.0, 1000.0}) {
        for (int ix=-16; ix<=16; ++ix) for (int iz=-16; iz<=16; ++iz) {
            const double x=ix*2.37, z=iz*1.91;
            auto j=ocean.horizontalJacobian(x,z,t);
            auto xp=ocean.sample(x+h,z,t).position;
            auto xm=ocean.sample(x-h,z,t).position;
            auto zp=ocean.sample(x,z+h,t).position;
            auto zm=ocean.sample(x,z-h,t).position;
            check(std::abs(j.xx-(xp.x-xm.x)/(2*h))<1e-7,"xx derivative");
            check(std::abs(j.xz-(zp.x-zm.x)/(2*h))<1e-7,"xz derivative");
            check(std::abs(j.zx-(xp.z-xm.z)/(2*h))<1e-7,"zx derivative");
            check(std::abs(j.zz-(zp.z-zm.z)/(2*h))<1e-7,"zz derivative");
            check(j.xx*j.zz-j.xz*j.zx>0.0,"horizontal mapping must not fold");
            auto world=ocean.sampleWorld(x,z,t);
            check(world.converged && world.horizontalError<1e-7,"analytic inverse convergence");
            ++count;
        }
    }
    std::cout << "Passed " << count << " analytic Jacobian comparisons and inverse queries.\n";
}
