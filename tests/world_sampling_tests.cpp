#include "abyss/Ocean.hpp"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
static void require(bool condition, const char* message) {
    if (!condition) { std::cerr << "FAIL: " << message << '\n'; std::exit(1); }
}
int main() {
    abyss::Ocean ocean;
    int checks = 0;
    for (double t : {0.0, 0.1, 1.0, 12.5, 100.0}) {
        for (int ix=-20; ix<=20; ++ix) {
            for (int iz=-20; iz<=20; ++iz) {
                const double x=ix*1.7, z=iz*1.3;
                auto world=ocean.sampleWorld(x,z,t);
                require(world.converged, "world-space inverse mapping must converge");
                require(world.horizontalError <= 1e-7, "world-space residual too large");
                require(std::abs(world.surface.position.x-x)<1e-7, "incorrect world x");
                require(std::abs(world.surface.position.z-z)<1e-7, "incorrect world z");
                require(std::isfinite(world.surface.position.y), "non-finite height");
                require(std::abs(abyss::dot(world.surface.normal,world.surface.normal)-1.0)<1e-10, "normal not normalized");
                ++checks;
            }
        }
    }
    auto invalid=ocean.sampleWorld(std::numeric_limits<double>::quiet_NaN(),0,0);
    require(!invalid.converged, "NaN input should fail explicitly");
    for (double t : {0.0, 1.0, 10.0}) {
        auto s=ocean.sample(4.0,-7.0,t);
        auto inverse=ocean.sampleWorld(s.position.x,s.position.z,t);
        require(inverse.converged, "forward-inverse convergence");
        require(std::abs(inverse.surface.position.y-s.position.y)<1e-6, "forward-inverse height mismatch");
    }
    std::cout << "Passed " << checks << " world-space grid queries, plus invalid and round-trip tests.\n";
}
