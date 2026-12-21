# EngineSim Unity Plugin Edition

An experimental native bridge for bringing [Engine Simulator](https://github.com/ange-yaghi/engine-sim)'s sound-focused simulation into Unity workflows. This repository extends the upstream C++ project; it is not yet documented as a drop-in Unity package.

## What this edition adds

The [`engine-sim-plugin`](CMakeLists.txt) shared-library target exposes a C-compatible API in [`src/engine_sim_plugin.cpp`](src/engine_sim_plugin.cpp), including instance creation from an engine script and sample-rate handling. The [plugin commit](https://github.com/Carson3245/EngineSim-Unity-Plugin-Edition/commit/fe211bc) also describes changes to synthesizer filtering, rendering and simulation step control.

## Native API at a glance

This is a source-level overview, not a tested Unity integration. See [the implementation](src/engine_sim_plugin.cpp) for the full API.

- `EngineSim_Create(scriptPath, sampleRate)` returns an opaque handle or null on failure. A nonpositive sample rate defaults to 44100 Hz. Use `EngineSim_GetLastError()` for errors and `EngineSim_Destroy(handle)` when finished; keep the handle alive while it is in use.
- `EngineSim_SetControls(handle, throttle, rpm, gear, clutch, starter, ignition)` stores controls. The current `ApplyControls` clamps throttle and clutch, applies gear and starter, but does not apply the supplied RPM or ignition values; ignition is forced on.
- `EngineSim_RenderAudio(handle, buffer, frames)` copies up to `frames` float samples and fills shortages with zeros. It returns `frames` for valid inputs or 0 for invalid inputs. The buffer argument is named `interleavedLR`, but the implementation writes one float per frame; verify channel layout before connecting a host.
- `EngineSim_SetRenderConfig(handle, targetFrames, maxChunkFrames)` adjusts the buffer target; `maxChunkFrames` is currently unused. `EngineSim_GetBufferedFrames` and `EngineSim_GetUnderrunEvents` expose buffer state; several legacy diagnostic counters return zero.

## Build starting point

These commands are a starting point, not a verified build or Unity install. Use CMake 3.13+, a C++17 compiler and recursive submodules. The [older Windows workflow](.github/workflows/cmake.yml) uses Boost 1.78 and targets `master`, not `main`.

```sh
git clone --recurse-submodules https://github.com/Carson3245/EngineSim-Unity-Plugin-Edition.git
cd EngineSim-Unity-Plugin-Edition
cmake -S . -B build
cmake --build build --config Release --target engine-sim-plugin
```

## Next milestones

A minimal Unity example, a reproducible build and platform/version matrix, and automated native audio smoke tests would make the integration easier to evaluate. These are proposed next steps, not verified features.

## Credits and license

The native plugin commit credits Carson3245 and Philipe F. This edition builds on Engine Simulator by Ange Yaghi and contributors. See [LICENSE](LICENSE) for the MIT license and copyright notice.
