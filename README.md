# ABYSS Engine

Independent C++23 water simulation and rendering engine (work in progress).

## Status

The existing local prototype contains a CPU Gerstner-wave ocean model, world-coordinate sampling, analytical Jacobian, safeguarded inversion, checked buoyancy and configurable wave components. The prototype has **not yet been imported into this repository**; the repository currently contains only this bootstrap document. Previous local test reports do not establish that the GitHub version builds.

## Architecture direction

- C++23 core, CMake build system
- CPU reference ocean physics with deterministic tests
- Wind-driven spectral ocean model (research stage)
- Vulkan 1.3 renderer and compute simulation (not implemented here yet)

## Development rules

1. Work directly on `main`; do not create feature branches.
2. Import and verify the existing source tree before expanding it.
3. Keep numerical tests separate from rendering tests.
4. Do not claim GPU performance or visual quality without measurements.
5. Prefer correctness and maintainability over rushed version increments.

## Next steps

1. Import the verified C++ prototype source tree.
2. Run CMake/CTest in CI on Linux and Windows.
3. Implement and validate wind-driven spectral sampling (Phillips/JONSWAP) before GPU FFT integration.
