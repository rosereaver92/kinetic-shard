# Kinetic Shard · Night Shift

**Three sword duels on a rain-soaked rooftop. First person, all the way through.**

### [▶ Play in your browser](https://rosereaver92.github.io/kinetic-shard/)

Choose **Start duel** or **Parry drill**. No installation is required. Use a modern browser with WebGL 2 and WebAssembly. The [browser edition](browser/README.md) runs the original C++ combat, animation and scene code with WebGL graphics and touch controls. For hardware ray tracing and AMD FSR use the Windows edition below.

Move with **WASD**, slash with **J** or left click and guard with **K** or right click. Tap guard as the ring turns cyan. Hold **Q** for a charged draw, then release. **Space** dashes, **P** pauses and **T** toggles angle assist. On a touchscreen, turn your device sideways for a wider view.

[**Download for Windows x64**](https://github.com/rosereaver92/kinetic-shard/releases/download/v0.1.0/KineticShard-Windows-x64.zip) · [26-second gameplay video](https://github.com/rosereaver92/kinetic-shard/releases/download/v0.1.0/KineticShard-Gameplay.mp4) · [Release notes and checksums](https://github.com/rosereaver92/kinetic-shard/releases/tag/v0.1.0)

![A first-person katana parry sends sparks across the neon rooftop](media/parry.png)

Read your opponent's stance, choose one of eight directions and tap guard in the last 120 ms. Hold guard to heat the edge of your blade, dash through a cleaver swing, or sheath the katana and release a charged draw. Every hit comes from a sword.

## Play on Windows

1. Download **KineticShard-Windows-x64.zip** from the release and extract the whole folder into a writable location.
2. Run **PLAY.cmd**. Press **Enter** for the first duel, **F3** for the parry drill, or **F1** for the controls. The drill shows how many milliseconds early or late you pressed guard.
3. Start with **3** to face the first eastward attack. Tap **right mouse** as the ring closes, then **left mouse** to counter. **T** helps you match the angle while you learn the timing.

The Windows download includes the game, AMD runtime, compiled shaders and an offline field guide. Open **OPEN.html** in the extracted folder for the playthrough, the ray-tracing comparison and the frame-time chart. The source archive is for developers.

**Requirements** — Windows 11 x64, a DirectX 12 GPU with hardware ray tracing and Shader Model 6.6 or later, a compatible AMD FSR provider, keyboard and mouse. Tested on a Radeon RX 9070 XT. The prototype is unsigned. Check the [SHA-256 file](https://github.com/rosereaver92/kinetic-shard/releases/download/v0.1.0/SHA256SUMS.txt) against your downloads. Expect fast camera motion, flashing lights and bright sparks.

## The three duels

| Ronin Enforcer | Mantis Interceptor | Heavy Juggernaut |
|:--|:--|:--|
| ![Ronin telegraphing an east strike](media/ronin.png) | ![The Mantis diving from the wall](media/mantis.png) | ![The Juggernaut raising its cleaver](media/heavy.png) |
| Change your angle to beat the mirror. Repeating the same string invites a counter. | Follow the wall run, parry the dive and charge a draw during the opening. | Dash with the arrow to expose the last plate. Cut through the armor while the opening lasts. |

## Windows controls

| Action | Input |
|---|---|
| Move | W A S D |
| Select stance | Flick while locked, scroll, or press 1–8 clockwise from north |
| Slash / parry | Left / right mouse, or J / K |
| Heat the blade | Hold guard |
| Directional dash | Space + movement. Space alone retreats |
| Draw strike | Hold Q for 550 ms and release |
| Toggle target lock / turn 180° | Tab or middle mouse / F |
| Toggle angle assistance | T |
| Manual / performance overlay / screenshot | F1 / F2 / F12 |
| Retry / pause / mute | R / Esc / M |

## Rendering

This is a custom C++20 and Direct3D 12 prototype. The game builds the rooftop and articulated fighters at runtime. Hardware rays trace wet-surface reflections, emissive indirect lighting and area visibility. The [renderer](src/render.cpp) supplies motion, depth and effect masks to the [AMD integration](src/fidelity.cpp).

The default launch renders at 2560 × 1440 and reconstructs to 3840 × 2160. **PLAY-FG.cmd** enables AMD Frame Generation with a separate native-resolution HUD. For lighter rendering, run **PLAY-1080p.cmd**. For a 1080p window, start `bin\KineticShard.exe --window --1080`. Press **F2** to see the active providers.

On the test adapter the public build selected DXR Tier 1.1, FSR Upscaling 4.1.2 and optional Frame Generation 4.0.2. Availability depends on the hardware and driver. Sustained 120 FPS at 4K and sub-28 ms input-to-display latency are design targets. [Verification and limitations](docs/VERIFICATION.md) explain the results and how to repeat them.

## Build from source

Use Visual Studio 2022 C++ Build Tools with the x64 MSVC toolchain, a current Windows 11 SDK with Shader Model 6.9 headers and a DXC compiler supporting `lib_6_9`. The build also compiles an SM 6.6 ray library for runtime selection. Python 3.11+ is used for the optional runtime restore and analysis scripts.

Run these commands from **Command Prompt** in the repository root.

```bat
python tools\restore_runtime.py --video
BUILD.cmd
PLAY.cmd
```

The optional `--video` flag also restores the field guide clip. The restore tool downloads the tagged Windows ZIP, verifies the three AMD DLLs against [pinned hashes](docs/amd-runtime.json) and installs them into the local `bin` directory. If you have the ZIP, pass its path as the first argument. You can also copy the three `amd_fidelityfx_*_dx12.dll` files from the extracted game's `bin` folder yourself. The game makes no network requests.

To run the [combat tests](tests/combat_tests.cpp) alone, use `TEST.cmd`. For the full build, replay, hardware checks, raw image comparisons and HUD composition tests, run `VERIFY.cmd`. The full suite needs a supported GPU, the three runtime DLLs and about 1 GB for diagnostic readbacks. `BENCHMARK.cmd` runs the three duels offscreen.

## Explore the implementation

- [Combat timing, AI and posture](src/combat.cpp) · [First-person animation](src/animation.cpp) · [Parry drill](src/drill.hpp)
- [Ray generation](shaders/rays.hlsl) · [Effect masks](shaders/effects.hlsl) · [HUD composition](src/composition.cpp)
- [Technical blueprint](docs/PRODUCTION.md) · [Test transcript](docs/verification.txt) · [Reproducible input tape](tests/data/rooftop-actions.csv)

The AMD SDK components and Anti-Lag 2 are covered by their [vendor terms](third_party/amd/LICENSE.md), [third-party notices](third_party/amd/amd-notices.md) and [Anti-Lag license](third_party/amd/antilag2/LICENSE.txt). These licenses apply to the identified third-party components.
