#pragma once
#include <array>
#include <cmath>
#include <cstddef>
#include <algorithm>
#include <limits>
#include <optional>
#include <vector>
#include <utility>

namespace abyss {
struct Vec3 { double x{}, y{}, z{}; };
inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
inline Vec3 operator*(Vec3 a, double s) { return {a.x*s,a.y*s,a.z*s}; }
inline double dot(Vec3 a, Vec3 b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
inline Vec3 normalized(Vec3 v) { const double n=std::sqrt(dot(v,v)); return n>1e-12?v*(1.0/n):Vec3{0,1,0}; }
struct Wave { double dirX,dirZ,amplitude,wavelength,speed,steepness; };
struct Surface { Vec3 position; Vec3 normal; Vec3 velocity; };
class Ocean {
    std::vector<Wave> waves_{
        {1.0,0.2,0.65,24.0,4.0,0.22},
        {0.6,1.0,0.35,12.0,3.0,0.18},
        {-0.3,1.0,0.20,6.0,2.1,0.12},
        {1.0,-0.5,0.10,3.0,1.4,0.09},
        {-0.8,-0.2,0.04,1.3,0.9,0.05}
    };
public:
    static std::optional<Ocean> fromWaves(std::vector<Wave> waves) {
        if (waves.empty() || waves.size() > 256) return std::nullopt;
        double budget = 0.0;
        for (const Wave& w : waves) {
            if (!std::isfinite(w.dirX) || !std::isfinite(w.dirZ) ||
                !std::isfinite(w.amplitude) || !std::isfinite(w.wavelength) ||
                !std::isfinite(w.speed) || !std::isfinite(w.steepness) ||
                std::hypot(w.dirX, w.dirZ) < 1e-12 ||
                w.amplitude <= 0.0 || w.wavelength <= 1e-6 ||
                w.steepness < 0.0 || w.steepness > 1.0) return std::nullopt;
            budget += w.steepness / static_cast<double>(waves.size());
        }
        if (!std::isfinite(budget) || budget > 0.95) return std::nullopt;
        Ocean result;
        result.waves_ = std::move(waves);
        return result;
    }
    const std::vector<Wave>& waves() const noexcept { return waves_; }
    double guaranteedHorizontalEigenvalueLowerBound() const noexcept {
        double total = 0.0;
        for (const Wave& w : waves_) {
            if (w.wavelength > 0.0 && w.amplitude > 0.0 &&
                std::hypot(w.dirX, w.dirZ) >= 1e-12)
                total += std::clamp(w.steepness, 0.0, 1.0) / waves_.size();
        }
        return 1.0 - total;
    }
    Surface sample(double x, double z, double time) const noexcept {
        constexpr double tau=6.283185307179586;
        Surface s{{x,0,z},{0,1,0},{0,0,0}};
        Vec3 tangentX{1,0,0}, tangentZ{0,0,1};
        for (const Wave& w : waves_) {
            if (w.wavelength<=0 || w.amplitude<=0) continue;
            const double len=std::hypot(w.dirX,w.dirZ);
            if (len<1e-12) continue;
            const double dx=w.dirX/len, dz=w.dirZ/len;
            const double k=tau/w.wavelength;
            const double phase=k*(dx*x+dz*z)-w.speed*k*time;
            const double sn=std::sin(phase), cs=std::cos(phase);
            const double q=std::clamp(w.steepness,0.0,1.0)/(k*w.amplitude*waves_.size());
            const double qa=q*w.amplitude;
            s.position.x+=qa*dx*cs;
            s.position.y+=w.amplitude*sn;
            s.position.z+=qa*dz*cs;
            const double d=qa*k*sn;
            tangentX=tangentX+Vec3{-d*dx*dx,w.amplitude*k*dx*cs,-d*dx*dz};
            tangentZ=tangentZ+Vec3{-d*dx*dz,w.amplitude*k*dz*cs,-d*dz*dz};
            s.velocity=s.velocity+Vec3{qa*dx*w.speed*k*sn,-w.amplitude*w.speed*k*cs,qa*dz*w.speed*k*sn};
        }
        s.normal=normalized(cross(tangentZ,tangentX));
        return s;
    }
    struct HorizontalJacobian { double xx, xz, zx, zz; };
    HorizontalJacobian horizontalJacobian(double x, double z, double time) const noexcept {
        constexpr double tau=6.283185307179586;
        HorizontalJacobian j{1.0,0.0,0.0,1.0};
        for (const Wave& w : waves_) {
            if (w.wavelength<=0 || w.amplitude<=0) continue;
            const double len=std::hypot(w.dirX,w.dirZ);
            if (len<1e-12) continue;
            const double dx=w.dirX/len, dz=w.dirZ/len;
            const double k=tau/w.wavelength;
            const double phase=k*(dx*x+dz*z)-w.speed*k*time;
            const double d=std::clamp(w.steepness,0.0,1.0)/waves_.size()*std::sin(phase);
            j.xx-=d*dx*dx; j.xz-=d*dx*dz;
            j.zx-=d*dz*dx; j.zz-=d*dz*dz;
        }
        return j;
    }
    struct MappingDiagnostics { double determinant; double minEigenvalue; double maxEigenvalue; bool locallyInvertible; };
    MappingDiagnostics diagnoseMapping(double x, double z, double time) const noexcept {
        const auto j = horizontalJacobian(x,z,time);
        const double determinant = j.xx*j.zz-j.xz*j.zx;
        const double trace = j.xx+j.zz;
        const double discriminant = std::sqrt(std::max(0.0, (j.xx-j.zz)*(j.xx-j.zz)+4.0*j.xz*j.zx));
        const double lo = (trace-discriminant)*0.5;
        const double hi = (trace+discriminant)*0.5;
        return {determinant, lo, hi, std::isfinite(lo) && lo > 1e-8};
    }
    struct WorldSample { Surface surface; bool converged; int iterations; double horizontalError; };
    WorldSample sampleWorld(double worldX, double worldZ, double time) const noexcept {
        if (!std::isfinite(worldX) || !std::isfinite(worldZ) || !std::isfinite(time))
            return {{}, false, 0, std::numeric_limits<double>::infinity()};
        double x = worldX, z = worldZ;
        constexpr double tolerance = 1e-7;
        for (int i = 0; i < 20; ++i) {
            const Surface s = sample(x, z, time);
            const double ex = s.position.x - worldX;
            const double ez = s.position.z - worldZ;
            const double error = std::hypot(ex, ez);
            if (error <= tolerance) return {s, true, i, error};
            const auto j = horizontalJacobian(x,z,time);
            const double a=j.xx, b=j.xz, c=j.zx, d=j.zz;
            const double determinant = a*d - b*c;
            if (!std::isfinite(determinant) || std::abs(determinant) < 1e-10)
                return {s, false, i, error};
            const double dx = (d*ex - b*ez) / determinant;
            const double dz = (-c*ex + a*ez) / determinant;
            bool accepted = false;
            double alpha = 1.0;
            for (int attempt = 0; attempt < 18; ++attempt, alpha *= 0.5) {
                const double nx = x-alpha*dx, nz = z-alpha*dz;
                if (!std::isfinite(nx) || !std::isfinite(nz)) continue;
                const Surface candidate = sample(nx,nz,time);
                const double candidateError = std::hypot(candidate.position.x-worldX,
                                                          candidate.position.z-worldZ);
                if (std::isfinite(candidateError) && candidateError < error) {
                    x = nx; z = nz; accepted = true; break;
                }
            }
            if (!accepted) return {s, false, i, error};
        }
        const Surface s = sample(x,z,time);
        const double error = std::hypot(s.position.x-worldX, s.position.z-worldZ);
        return {s, error <= tolerance, 20, error};
    }
    double height(double x,double z,double time) const noexcept { return sample(x,z,time).position.y; }
    std::optional<double> tryHeightWorld(double x, double z, double time) const noexcept {
        const auto result = sampleWorld(x,z,time);
        if (!result.converged) return std::nullopt;
        return result.surface.position.y;
    }
    double heightWorld(double x,double z,double time) const noexcept {
        const auto result = sampleWorld(x,z,time);
        return result.converged ? result.surface.position.y : 0.0;
    }
};
struct BuoyancyResult { Vec3 force; double submergedFraction{}; };
struct CheckedBuoyancyResult { BuoyancyResult value; bool valid{}; };
inline CheckedBuoyancyResult checkedBuoyancy(const Ocean& ocean, Vec3 center,
                              double halfHeight, double volume, double time,
                              double fluidDensity=1025.0, double gravity=9.81) noexcept {
    if (!std::isfinite(center.x) || !std::isfinite(center.y) || !std::isfinite(center.z) ||
        !std::isfinite(halfHeight) || !std::isfinite(volume) ||
        !std::isfinite(fluidDensity) || !std::isfinite(gravity) ||
        halfHeight<=0 || volume<=0 || fluidDensity<=0 || gravity<=0) return {};
    const auto query=ocean.sampleWorld(center.x,center.z,time);
    if (!query.converged) return {};
    const double surface=query.surface.position.y;
    const double fraction=std::clamp((surface-(center.y-halfHeight))/(2*halfHeight),0.0,1.0);
    const double magnitude=fluidDensity*gravity*volume*fraction;
    if (!std::isfinite(magnitude)) return {};
    return {{{0,magnitude,0},fraction},true};
}
inline BuoyancyResult buoyancy(const Ocean& ocean, Vec3 center, double halfHeight, double volume,
                              double time, double fluidDensity=1025.0, double gravity=9.81) noexcept {
    return checkedBuoyancy(ocean,center,halfHeight,volume,time,fluidDensity,gravity).value;
}
}
