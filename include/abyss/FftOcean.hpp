#pragma once
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>
namespace abyss {
struct FftOceanConfig {
 std::size_t resolution{64};
 double domainMeters{256},windSpeed{12},windDirectionRadians{0},spectralScale{.0005};
 std::uint64_t seed{1};
};
class FftOcean {
public:
 using Complex=std::complex<double>;
 struct Frame {std::size_t resolution{};double domainMeters{};std::vector<double> height,slopeX,slopeZ;};
 struct Normal {double x{},y{},z{};};
 static Normal normalAt(const Frame& frame,std::size_t x,std::size_t z) noexcept {
  if(x>=frame.resolution||z>=frame.resolution||frame.slopeX.size()!=frame.resolution*frame.resolution||frame.slopeZ.size()!=frame.slopeX.size())return {0,1,0};
  const auto i=z*frame.resolution+x;
  const double sx=frame.slopeX[i],sz=frame.slopeZ[i];
  const double inv=1.0/std::sqrt(1.0+sx*sx+sz*sz);
  return {-sx*inv,inv,-sz*inv};
 }

private:
 FftOceanConfig cfg_{};
 std::vector<Complex> initial_;
 static constexpr double pi=3.1415926535897932384626433832795,g=9.81;
 static bool powerOfTwo(std::size_t n){return n&&!(n&(n-1));}
 static std::uint64_t splitmix(std::uint64_t& s){
  std::uint64_t z=(s+=0x9e3779b97f4a7c15ULL);
  z=(z^(z>>30))*0xbf58476d1ce4e5b9ULL;z=(z^(z>>27))*0x94d049bb133111ebULL;
  return z^(z>>31);
 }
 static double uniform(std::uint64_t& s){
  return (static_cast<double>(splitmix(s)>>11)+.5)/9007199254740992.0;
 }
 static void fft(std::vector<Complex>& a,bool inverse){
  const auto n=a.size();
  for(std::size_t i=1,j=0;i<n;++i){
   std::size_t bit=n>>1;for(;j&bit;bit>>=1)j^=bit;j^=bit;
   if(i<j)std::swap(a[i],a[j]);
  }
  for(std::size_t len=2;len<=n;len<<=1){
   const auto root=std::polar(1.0,(inverse?2:-2)*pi/double(len));
   for(std::size_t i=0;i<n;i+=len){
    Complex w{1,0};
    for(std::size_t j=0;j<len/2;++j){
     auto u=a[i+j],v=a[i+j+len/2]*w;
     a[i+j]=u+v;a[i+j+len/2]=u-v;w*=root;
    }
   }
  }
  if(inverse)for(auto& v:a)v/=double(n);
 }
 static void fft2(std::vector<Complex>& a,std::size_t n){
  std::vector<Complex> line(n);
  for(std::size_t z=0;z<n;++z){
   for(std::size_t x=0;x<n;++x)line[x]=a[z*n+x];
   fft(line,true);
   for(std::size_t x=0;x<n;++x)a[z*n+x]=line[x];
  }
  for(std::size_t x=0;x<n;++x){
   for(std::size_t z=0;z<n;++z)line[z]=a[z*n+x];
   fft(line,true);
   for(std::size_t z=0;z<n;++z)a[z*n+x]=line[z];
  }
 }
 double k(std::size_t i)const{
  auto n=cfg_.resolution;
  auto signedIndex=i<=n/2?std::int64_t(i):std::int64_t(i)-std::int64_t(n);
  return 2*pi*double(signedIndex)/cfg_.domainMeters;
 }
 double spectrum(double x,double z)const{
  double k2=x*x+z*z;if(k2<1e-18)return 0;
  double magnitude=std::sqrt(k2),L=cfg_.windSpeed*cfg_.windSpeed/g;
  double direction=(std::cos(cfg_.windDirectionRadians)*x+std::sin(cfg_.windDirectionRadians)*z)/magnitude;
  double cutoff=.001*L;
  return cfg_.spectralScale*std::exp(-1/(k2*L*L)-k2*cutoff*cutoff)*direction*direction/(k2*k2);
 }
public:
 static std::optional<FftOcean> create(FftOceanConfig c){
  if(!powerOfTwo(c.resolution)||c.resolution<8||c.resolution>512||
   !std::isfinite(c.domainMeters)||c.domainMeters<=0||
   !std::isfinite(c.windSpeed)||c.windSpeed<1||c.windSpeed>60||
   !std::isfinite(c.windDirectionRadians)||!std::isfinite(c.spectralScale)||
   c.spectralScale<=0||c.spectralScale>1)return std::nullopt;
  FftOcean out;out.cfg_=c;
  auto n=c.resolution;out.initial_.assign(n*n,{});
  auto dk=2*pi/c.domainMeters;std::uint64_t state=c.seed;
  for(std::size_t z=0;z<n;++z)for(std::size_t x=0;x<n;++x){
   auto mx=(n-x)%n,mz=(n-z)%n,a=z*n+x,b=mz*n+mx;
   if(a>b)continue;
   auto variance=out.spectrum(out.k(x),out.k(z))*dk*dk;
   if(a==b)out.initial_[a]=Complex(0,0); // DC/Nyquist self-conjugate bins excluded to preserve constant spectral energy.
   else{
    auto value=std::polar(std::sqrt(variance),2*pi*uniform(state));
    out.initial_[a]=value;out.initial_[b]=std::conj(value);
   }
  }
  return out;
 }
 const FftOceanConfig& config()const{return cfg_;}
 const std::vector<Complex>& initialSpectrum()const{return initial_;}
 std::vector<Complex> frequencyField(double t)const{
  if(!std::isfinite(t))return {};
  auto n=cfg_.resolution;std::vector<Complex> result(n*n);
  for(std::size_t z=0;z<n;++z)for(std::size_t x=0;x<n;++x){
   auto mx=(n-x)%n,mz=(n-z)%n,a=z*n+x,b=mz*n+mx;
   if(a>b)continue;
   auto omega=std::sqrt(g*std::hypot(k(x),k(z)));
   auto evolved=initial_[a]*std::polar(1.0,-omega*t);
   result[a]=a==b?Complex(0,0):evolved;
   if(a!=b)result[b]=std::conj(evolved);
  }
  return result;
 }
 static std::vector<Complex> inverse2D(std::vector<Complex> field,std::size_t n){
  if(!powerOfTwo(n)||field.size()!=n*n)return {};
  fft2(field,n);return field;
 }
 Frame evaluate(double t)const{
  Frame out{cfg_.resolution,cfg_.domainMeters,{},{},{}};
  auto h=frequencyField(t);if(h.empty())return out;
  const auto n=cfg_.resolution;
  auto dx=h,dz=h;
  for(std::size_t z=0;z<n;++z)for(std::size_t x=0;x<n;++x){
   auto i=z*n+x;
   dx[i]=x==n/2?Complex{}:Complex(0,k(x))*h[i];
   dz[i]=z==n/2?Complex{}:Complex(0,k(z))*h[i];
  }
  fft2(h,n);fft2(dx,n);fft2(dz,n);
  out.height.resize(n*n);out.slopeX.resize(n*n);out.slopeZ.resize(n*n);
  auto scale=double(n)*n;
  for(std::size_t i=0;i<n*n;++i){
   out.height[i]=h[i].real()*scale;
   out.slopeX[i]=dx[i].real()*scale;
   out.slopeZ[i]=dz[i].real()*scale;
  }
  return out;
 }
 double expectedSpatialVariance()const{
  double sum=0;for(auto v:initial_)sum+=std::norm(v);return sum;
 }
};
}
