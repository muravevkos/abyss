#include "abyss/WindSpectrum.hpp"
#include <cmath>
#include <iostream>
#include <limits>
#include <cstdlib>
static void check(bool b,const char* msg) {
    if(!b){std::cerr<<"FAIL: "<<msg<<'\n';std::exit(1);}
}
int main() {
    using namespace abyss;
    WindSpectrumConfig cfg;
    auto a=generateWindWaves(cfg),b=generateWindWaves(cfg);
    check(a&&b&&a->size()==64,"default generation");
    for(std::size_t i=0;i<a->size();++i) {
        const auto& x=(*a)[i]; const auto& y=(*b)[i];
        check(x.dirX==y.dirX&&x.dirZ==y.dirZ&&x.amplitude==y.amplitude,"determinism");
        check(x.amplitude>0&&x.wavelength>0&&x.speed>0,"physical ranges");
        const double omega=std::sqrt(9.81*6.283185307179586/x.wavelength);
        check(std::abs(x.speed-9.81/omega)<1e-10,"deep-water dispersion");
    }
    cfg.seed=2;
    auto different=generateWindWaves(cfg);
    check(different&&(*different)[0].dirX!=(*a)[0].dirX,"seed changes jitter");
    cfg.model=SpectrumModel::Jonswap;
    auto j=generateWindWaves(cfg);
    check(j&&j->size()==64,"jonswap generation");
    double pmVariance=0,jVariance=0;
    for(std::size_t i=0;i<64;++i) {
        pmVariance+=(*a)[i].amplitude*(*a)[i].amplitude*.5;
        jVariance+=(*j)[i].amplitude*(*j)[i].amplitude*.5;
    }
    check(jVariance>pmVariance,"peak enhancement raises variance");
    const double peak=.877*9.81/12;
    check(spectralDensity(peak,peak,SpectrumModel::Jonswap)>
          spectralDensity(peak,peak,SpectrumModel::PiersonMoskowitz),"peak enhancement");
    check(Ocean::fromWaves(*j).has_value(),"safe mapping contract");
    cfg.windSpeed=std::numeric_limits<double>::quiet_NaN();
    check(!generateWindWaves(cfg),"reject NaN wind");
    cfg.windSpeed=12;cfg.components=257;
    check(!generateWindWaves(cfg),"reject too many components");
    cfg.components=64;cfg.gamma=.5;
    check(!generateWindWaves(cfg),"reject gamma");
    std::cout<<"PM variance="<<pmVariance<<" JONSWAP variance="<<jVariance<<'\n';
}
