#include "abyss/SpectralOcean.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace abyss;
static void check(bool b,const char* message){if(!b){std::cerr<<"FAIL "<<message<<'\n';std::exit(1);}}
int main(){
 SpectralOceanConfig cfg;
 auto a=SpectralOcean::create(cfg);check(a.has_value(),"create");
 check(a->bins().size()==4096,"bin count");
 double variance=0;
 for(const auto& b:a->bins()){
  check(b.variance>=0&&std::isfinite(b.phase),"finite bins");
  check(std::abs(b.omega*b.omega-9.81*b.waveNumber)<1e-10,"dispersion");
  check(std::abs(b.amplitude*b.amplitude-2*b.variance)<1e-12,"amplitude variance");
  variance+=b.variance;
 }
 check(std::abs(variance-a->moments().m0)<1e-11,"variance conservation");
 check(std::abs(a->moments().significantWaveHeight-4*std::sqrt(variance))<1e-11,"Hs");
 auto repeat=SpectralOcean::create(cfg);check(repeat.has_value(),"repeat");
 for(std::size_t i=0;i<a->bins().size();++i) check(a->bins()[i].phase==repeat->bins()[i].phase,"deterministic phases");
 cfg.seed=2;auto changed=SpectralOcean::create(cfg);
 check(changed&&changed->bins()[0].phase!=a->bins()[0].phase,"seed changes phases");
 check(std::abs(changed->moments().m0-a->moments().m0)<1e-12,"seed doesn't change energy");
 cfg.seed=1;cfg.frequencyBins=256;auto refined=SpectralOcean::create(cfg);
 check(refined&&std::abs(refined->moments().m0/a->moments().m0-1)<.015,"frequency convergence");
 cfg.frequencyBins=128;cfg.directionBins=64;auto directions=SpectralOcean::create(cfg);
 check(directions&&std::abs(directions->moments().m0/a->moments().m0-1)<1e-12,"direction quadrature normalized");
 cfg.directionBins=32;cfg.fetchMeters=10000;auto shortFetch=SpectralOcean::create(cfg);
 check(shortFetch&&shortFetch->peakOmega()>a->peakOmega(),"shorter fetch higher peak frequency");
 cfg.fetchMeters=100000;cfg.model=SpectrumModel::PiersonMoskowitz;
 auto pm=SpectralOcean::create(cfg);check(pm&&pm->moments().m0>0,"PM spectrum");
 cfg.fetchMeters=1000;auto pm2=SpectralOcean::create(cfg);
 check(pm2&&pm2->moments().m0==pm->moments().m0,"PM fetch independent");
 cfg.windSpeed=std::numeric_limits<double>::quiet_NaN();check(!SpectralOcean::create(cfg),"NaN rejection");
 cfg.windSpeed=12;cfg.frequencyBins=1;check(!SpectralOcean::create(cfg),"frequency bounds");
 cfg.frequencyBins=128;cfg.directionBins=0;check(!SpectralOcean::create(cfg),"direction bounds");
 std::cout<<"spectral bins="<<a->bins().size()<<" Hs="<<a->moments().significantWaveHeight<<" m0="<<a->moments().m0<<'\n';
}