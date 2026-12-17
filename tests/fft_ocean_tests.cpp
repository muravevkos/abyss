#include "abyss/FftOcean.hpp"
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdlib>
#include <iostream>
#include <limits>
static void require(bool b,const char* msg){if(!b){std::cerr<<"FAIL "<<msg<<'\n';std::exit(1);}}
int main(){
 using namespace abyss;
 FftOceanConfig cfg;cfg.resolution=32;
 auto ocean=FftOcean::create(cfg);require(ocean.has_value(),"create");
 auto n=cfg.resolution;
 const auto& original=ocean->initialSpectrum();
 for(std::size_t z=0;z<n;++z)for(std::size_t x=0;x<n;++x){
  auto a=z*n+x,b=((n-z)%n)*n+(n-x)%n;
  require(std::abs(original[a]-std::conj(original[b]))<1e-12,"initial Hermitian");
 }
 auto same=FftOcean::create(cfg);
 require(same&&same->initialSpectrum()==original,"seed reproducibility");
 cfg.seed=2;auto other=FftOcean::create(cfg);
 require(other&&other->initialSpectrum()!=original,"seed difference");
 for(double time:{0.0,.37,11.0,100.0}){
  auto freq=ocean->frequencyField(time);
  double energyFreq=0;
  for(std::size_t z=0;z<n;++z)for(std::size_t x=0;x<n;++x){
   auto a=z*n+x,b=((n-z)%n)*n+(n-x)%n;
   require(std::abs(freq[a]-std::conj(freq[b]))<1e-11,"evolved Hermitian");
   energyFreq+=std::norm(freq[a]);
  }
  require(std::abs(energyFreq-ocean->expectedSpatialVariance())<1e-8*std::max(1.0,energyFreq),"time-invariant spectral energy");
  auto spatial=FftOcean::inverse2D(freq,n);
  double energySpatial=0,mean=0;
  for(auto v:spatial){
   require(std::abs(v.imag())<1e-10,"real surface");
   energySpatial+=std::norm(v);mean+=v.real();
  }
  require(std::abs(mean)<1e-9,"zero mean");
  require(std::abs(energySpatial*n*n-energyFreq)<1e-8*std::max(1.0,energyFreq),"Parseval");
  auto frame=ocean->evaluate(time);
  require(frame.height.size()==n*n&&frame.slopeX.size()==n*n,"frame size");
  for(std::size_t i=0;i<n*n;++i){
   auto normal=FftOcean::normalAt(frame,i%n,i/n);
   require(normal.y>0&&std::abs(normal.x*normal.x+normal.y*normal.y+normal.z*normal.z-1)<1e-10,"unit upward normals");
   require(std::isfinite(frame.height[i])&&std::isfinite(frame.slopeX[i])&&std::isfinite(frame.slopeZ[i]),"finite");
   require(std::abs(frame.height[i]-spatial[i].real()*n*n)<1e-8,"FFT normalization");
  }
  for(std::size_t z=0;z<n;z+=7)for(std::size_t x=0;x<n;x+=5){
   std::complex<double> direct{};
   for(std::size_t kz=0;kz<n;++kz)for(std::size_t kx=0;kx<n;++kx){
    double phase=2*3.14159265358979323846*double(kx*x+kz*z)/n;
    direct+=freq[kz*n+kx]*std::polar(1.0,phase);
   }
   require(std::abs(direct.real()-frame.height[z*n+x])<1e-8,"direct Fourier comparison");
  }
 }
 cfg.resolution=30;require(!FftOcean::create(cfg),"power-of-two validation");
 cfg.resolution=32;cfg.windSpeed=std::numeric_limits<double>::quiet_NaN();
 require(!FftOcean::create(cfg),"NaN validation");
 std::cout<<"FFT: Hermitian, Parseval, direct DFT, reproducibility OK\n";
}