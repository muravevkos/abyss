#pragma once
#include "abyss/WindSpectrum.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

namespace abyss {
// Deep-water spectral quadrature: variance of sea-surface elevation.
// Not a Fourier-grid discretization or a Gerstner displacement model.
struct SpectralOceanConfig {
    SpectrumModel model{SpectrumModel::Jonswap};
    double windSpeed{12.0};
    double windDirection{0.0};
    double fetchMeters{100000.0};
    double gamma{3.3};
    double spreadingExponent{4.0};
    std::size_t frequencyBins{128};
    std::size_t directionBins{32};
    std::uint64_t seed{1};
};
struct SpectralBin {
    double omega{}, theta{}, variance{}, amplitude{}, phase{};
    double waveNumber{}, phaseSpeed{};
};
struct SpectralMoments {
    double m0{}, m1{}, m2{};
    double significantWaveHeight{}, meanPeriod{}, zeroCrossingPeriod{};
};
class SpectralOcean {
    SpectralOceanConfig config_;
    std::vector<SpectralBin> bins_;
    SpectralMoments moments_;
    double peakOmega_{};
    static constexpr double g=9.81, pi=3.1415926535897932384626433832795;
    static double density(double omega,double peak,SpectrumModel model,double gamma,double alpha) noexcept {
        if (!(omega>0) || !(peak>0)) return 0;
        const double ratio=peak/omega;
        double value=alpha*g*g/std::pow(omega,5)*std::exp(-1.25*std::pow(ratio,4));
        if(model==SpectrumModel::Jonswap) {
            const double sigma=omega<=peak?.07:.09;
            const double t=(omega-peak)/(sigma*peak);
            value*=std::pow(gamma,std::exp(-.5*t*t));
        }
        return std::isfinite(value)?value:0;
    }
public:
    static std::optional<SpectralOcean> create(SpectralOceanConfig c) {
        if(!std::isfinite(c.windSpeed)||c.windSpeed<1||c.windSpeed>60||
           !std::isfinite(c.windDirection)||!std::isfinite(c.fetchMeters)||
           !std::isfinite(c.gamma)||!std::isfinite(c.spreadingExponent)||
           c.gamma<1||c.gamma>7||c.spreadingExponent<0||c.spreadingExponent>64||
           c.frequencyBins<8||c.frequencyBins>2048||
           c.directionBins<4||c.directionBins>256||
           c.frequencyBins>1000000/c.directionBins||
           (c.model==SpectrumModel::Jonswap && (c.fetchMeters<100||c.fetchMeters>1e8))) return std::nullopt;
        SpectralOcean out;
        out.config_=c;
        const double nondimFetch=g*c.fetchMeters/(c.windSpeed*c.windSpeed);
        const double peak=(c.model==SpectrumModel::Jonswap)
            ? (22*g/c.windSpeed)*std::pow(nondimFetch,-.33)
            : .877*g/c.windSpeed;
        const double alpha=(c.model==SpectrumModel::Jonswap)
            ? .076*std::pow(nondimFetch,-.22) : .0081;
        if(!std::isfinite(peak)||!std::isfinite(alpha)||peak<=0||alpha<=0) return std::nullopt;
        out.peakOmega_=peak;
        const double lo=.35*peak, hi=6*peak;
        const double dw=(hi-lo)/c.frequencyBins;
        const double dtheta=2*pi/c.directionBins;
        std::vector<double> directional(c.directionBins);
        double normalization=0;
        for(std::size_t j=0;j<c.directionBins;++j) {
            const double relative=-pi+(j+.5)*dtheta;
            directional[j]=std::pow(std::max(0.0,std::cos(relative*.5)),2*c.spreadingExponent);
            normalization+=directional[j];
        }
        if(!(normalization>0)) return std::nullopt;
        std::uint64_t rng=c.seed;
        auto random01=[&]() {
            rng+=0x9e3779b97f4a7c15ULL;
            std::uint64_t z=rng;
            z=(z^(z>>30))*0xbf58476d1ce4e5b9ULL;
            z=(z^(z>>27))*0x94d049bb133111ebULL;
            z^=z>>31;
            return static_cast<double>(z>>11)*(1.0/9007199254740992.0);
        };
        out.bins_.reserve(c.frequencyBins*c.directionBins);
        for(std::size_t i=0;i<c.frequencyBins;++i) {
            const double omega=lo+(i+.5)*dw;
            const double varianceFrequency=density(omega,peak,c.model,c.gamma,alpha)*dw;
            const double k=omega*omega/g;
            for(std::size_t j=0;j<c.directionBins;++j) {
                const double variance=varianceFrequency*directional[j]/normalization;
                const double relative=-pi+(j+.5)*dtheta;
                out.bins_.push_back({omega,c.windDirection+relative,variance,
                    std::sqrt(2*variance),2*pi*random01(),k,omega/k});
                out.moments_.m0+=variance;
                out.moments_.m1+=omega*variance;
                out.moments_.m2+=omega*omega*variance;
            }
        }
        if(!(out.moments_.m0>0)||!std::isfinite(out.moments_.m2)) return std::nullopt;
        out.moments_.significantWaveHeight=4*std::sqrt(out.moments_.m0);
        out.moments_.meanPeriod=2*pi*out.moments_.m0/out.moments_.m1;
        out.moments_.zeroCrossingPeriod=2*pi*std::sqrt(out.moments_.m0/out.moments_.m2);
        return out;
    }
    const std::vector<SpectralBin>& bins() const noexcept {return bins_;}
    const SpectralMoments& moments() const noexcept {return moments_;}
    double peakOmega() const noexcept {return peakOmega_;}
    double elevation(double x,double z,double t) const noexcept {
        double sum=0;
        for(const auto& b:bins_) {
            const double phase=b.waveNumber*(std::cos(b.theta)*x+std::sin(b.theta)*z)-b.omega*t+b.phase;
            sum+=b.amplitude*std::cos(phase);
        }
        return sum;
    }
};
}