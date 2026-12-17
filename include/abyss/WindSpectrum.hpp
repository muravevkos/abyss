#pragma once
#include "abyss/Ocean.hpp"
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>
namespace abyss {
enum class SpectrumModel { PiersonMoskowitz, Jonswap };
struct WindSpectrumConfig {
    SpectrumModel model{SpectrumModel::PiersonMoskowitz};
    double windSpeed{12.0}; // m/s at 19.5 m elevation
    double directionRadians{0.0};
    double gamma{3.3};
    std::size_t components{64};
    std::uint64_t seed{1};
};
// One-sided angular-frequency elevation variance spectrum, m^2/(rad/s).
// Simplified peak-enhanced JONSWAP; fetch dependence is not modeled.
inline double spectralDensity(double omega,double peakOmega,SpectrumModel model,double gamma=3.3) noexcept {
    if (!std::isfinite(omega)||!std::isfinite(peakOmega)||!std::isfinite(gamma)||
        omega<=0||peakOmega<=0||gamma<1||gamma>7) return 0;
    constexpr double gravity=9.81, alpha=.0081;
    const double ratio=peakOmega/omega;
    double density=alpha*gravity*gravity/std::pow(omega,5.0)*std::exp(-1.25*std::pow(ratio,4.0));
    if(model==SpectrumModel::Jonswap) {
        const double sigma=omega<=peakOmega?.07:.09;
        const double exponent=-.5*std::pow((omega-peakOmega)/(sigma*peakOmega),2.0);
        density*=std::pow(gamma,std::exp(exponent));
    }
    return std::isfinite(density)?density:0;
}
// Deterministic quadrature to Gerstner components; directional jitter is not
// a full directional spreading spectrum or FFT complex amplitude field.
inline std::optional<std::vector<Wave>> generateWindWaves(const WindSpectrumConfig& config) {
    if(!std::isfinite(config.windSpeed)||config.windSpeed<1||config.windSpeed>60||
       !std::isfinite(config.directionRadians)||!std::isfinite(config.gamma)||
       config.gamma<1||config.gamma>7||config.components<2||config.components>256) return std::nullopt;
    constexpr double g=9.81,tau=6.283185307179586;
    const double peak=.877*g/config.windSpeed;
    const double low=peak*.5,high=peak*4;
    const double step=(high-low)/static_cast<double>(config.components);
    std::uint64_t state=config.seed;
    auto uniform=[&]() {
        state+=0x9e3779b97f4a7c15ULL;
        std::uint64_t z=state;
        z=(z^(z>>30))*0xbf58476d1ce4e5b9ULL;
        z=(z^(z>>27))*0x94d049bb133111ebULL;
        z^=z>>31;
        return static_cast<double>(z>>11)*(1.0/9007199254740992.0);
    };
    std::vector<Wave> waves;
    waves.reserve(config.components);
    for(std::size_t i=0;i<config.components;++i) {
        const double omega=low+(static_cast<double>(i)+.5)*step;
        const double density=spectralDensity(omega,peak,config.model,config.gamma);
        const double amplitude=std::sqrt(2*density*step);
        const double angle=config.directionRadians+(uniform()*2-1)*(tau/24);
        const double k=omega*omega/g;
        waves.push_back({std::cos(angle),std::sin(angle),amplitude,tau/k,omega/k,.35});
    }
    if(!Ocean::fromWaves(waves)) return std::nullopt;
    return waves;
}
}
