#include "abyss/Ocean.hpp"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <vector>
using abyss::Ocean;
using abyss::Wave;
static void check(bool ok, const char* message) {
    if (!ok) { std::cerr << "FAIL: " << message << '\n'; std::exit(1); }
}
int main() {
    check(!Ocean::fromWaves({}).has_value(), "empty spectrum rejected");
    check(!Ocean::fromWaves({{0,0,1,2,1,.2}}), "zero direction rejected");
    check(!Ocean::fromWaves({{1,0,1,0,1,.2}}), "zero wavelength rejected");
    check(!Ocean::fromWaves({{1,0,1,2,1,-.1}}), "negative steepness rejected");
    check(!Ocean::fromWaves({{1,0,1,2,1,1.1}}), "over-budget component rejected");
    check(!Ocean::fromWaves({{1,0,1,2,1,std::numeric_limits<double>::quiet_NaN()}}), "NaN rejected");
    check(!Ocean::fromWaves(std::vector<Wave>(257, {1,0,1,2,1,.1})), "oversized spectrum rejected");
    check(!Ocean::fromWaves({{1,0,1,2,1,1.0}}), "fold-risk spectrum rejected");
    auto ocean = Ocean::fromWaves({{1,0,.7,12,2,.8},{0,1,.4,7,1,.7}});
    check(ocean.has_value(), "valid spectrum accepted");
    check(std::abs(ocean->guaranteedHorizontalEigenvalueLowerBound() - .25) < 1e-12, "global bound");
    for (int i=0;i<10000;++i) {
        double x = (i%101-50)*.29, z=(i%79-39)*.37, t=i*.003;
        auto s=ocean->sample(x,z,t);
        auto w=ocean->sampleWorld(s.position.x,s.position.z,t);
        check(w.converged, "world inverse converges");
        check(w.horizontalError < 1e-7, "world inverse accuracy");
        check(ocean->diagnoseMapping(x,z,t).minEigenvalue >= .25-1e-12, "global eigenvalue bound holds");
    }
    auto edge=Ocean::fromWaves({{1,0,1,2,0,.95}});
    check(edge.has_value(), "boundary accepted");
    for(int i=0;i<2000;++i) {
        auto d=edge->diagnoseMapping(i*.001,0,0);
        check(d.minEigenvalue >= .05-1e-12, "near-boundary lower bound");
    }
    std::cout << "Configurable spectrum checks passed\n";
}
