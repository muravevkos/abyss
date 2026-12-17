# ABYSS Engine

Independent C++23 ocean simulation and Vulkan 1.3 rendering prototype (work in progress).

## Imported prototype

The CPU Gerstner-wave ocean physics, configurable wave components, analytical Jacobian, safeguarded world-coordinate inversion, checked buoyancy, Vulkan window bootstrap, experimental compute shader and six CTest programs are now in `main`.

**Verified locally:** the original ZIP prototype built using GCC 14.2 and passed 6/6 CTest programs with `ABYSS_BUILD_APP=OFF` and `CMAKE_BUILD_TYPE=Release`. The GitHub-imported files have not yet been checked out and built independently; GitHub Actions will validate Linux/Windows Debug/Release. The Vulkan window and shader have not been tested or integrated into a working water renderer.

## Build CPU tests

```sh
cmake -S . -B build -DABYSS_BUILD_APP=OFF -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## Build Vulkan bootstrap

Install Vulkan SDK and a C++23 compiler. The app configuration fetches GLFW 3.4 and requires network access.

```sh
cmake -S . -B build-vulkan -DABYSS_BUILD_APP=ON
cmake --build build-vulkan --parallel
```

This opens a window and initializes Vulkan; it does **not** render an ocean yet.

## Development rules

- Work directly on `main`; no additional branches.
- Numerical correctness and reproducible tests before rendering complexity.
- Never claim GPU performance or image quality without actual measurements.

## Next

1. Verify GitHub Actions CPU build/test results on both operating systems.
2. Implement deterministic wind-driven spectral wave sampling (Phillips/JONSWAP) with numerical validation.
3. Design FFT pipeline only after spectral CPU reference tests are sound.
