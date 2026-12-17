#include "abyss/Ocean.hpp"
#include <cmath>
#include <cstdio>
#include <limits>
int main() {
    abyss::Ocean ocean;
    int checks = 0;
    double worstError = 0;
    double minimumEigenvalue = 1e9;
    int maximumIterations = 0;
    for (int ti=0;ti<13;++ti) {
        const double t=ti*1.7;
        for (int ix=-24;ix<=24;++ix) for(int iz=-24;iz<=24;++iz) {
            const double x=ix*1.25, z=iz*1.25;
            const auto d=ocean.diagnoseMapping(x,z,t);
            if (!d.locallyInvertible || d.determinant<=0 || !std::isfinite(d.maxEigenvalue)) return 1;
            minimumEigenvalue=std::min(minimumEigenvalue,d.minEigenvalue);
            const auto original=ocean.sample(x,z,t);
            const auto recovered=ocean.sampleWorld(original.position.x,original.position.z,t);
            if (!recovered.converged || recovered.horizontalError>1e-7) return 2;
            worstError=std::max(worstError,recovered.horizontalError);
            maximumIterations=std::max(maximumIterations,recovered.iterations);
            ++checks;
        }
    }
    const auto invalid=ocean.sampleWorld(std::numeric_limits<double>::quiet_NaN(),0,0);
    if(invalid.converged) return 3;
    for(double base : {1e3,1e5,1e7}) {
        const auto s=ocean.sample(base+3.0,-base+2.0,1.3);
        const auto w=ocean.sampleWorld(s.position.x,s.position.z,1.3);
        if(!w.converged || w.horizontalError>1e-7) return 4;
    }
    std::printf("checks=%d worst_horizontal_error=%.3g min_eigenvalue=%.6f max_iterations=%d\n",
                checks,worstError,minimumEigenvalue,maximumIterations);
}
