# 1. Engine and project scaffold

Kinetic Shard is a first-person sword combat prototype for Windows. The three opponents share one rooftop arena. See [controls and build instructions](../README.md) and [verification](VERIFICATION.md).

### Systems and ownership

| Boundary | Contract and failure behavior |
|---|---|
| Host → game | A Win32 window owns focus, raw relative mouse movements, menu choices and the frame loop. Only the focused game confines the cursor in combat. Loss of focus clears input and pauses. The title is an animated opponent portrait. There is no alternate gameplay perspective. |
| Game → simulation | One `Input` contains a camera-relative 2D move vector, yaw, one of eight sectors, held guard and draw flags, and edge events. Only the simulation can spend health or armor. The renderer cannot award a parry. |
| Simulation → scene | Read the post-step `Arena`. Pose the sword and grip in the eye basis. Solve elbows and knees with two-segment joint placement. At a clash both sword axes aim through the same contact point. Detached armor uses stored world-space position and velocity. |
| Scene → renderer | Static mesh data is immutable. The current and previous joint transforms, frame constants, effects vertices and HUD vertices occupy disjoint offsets in each slot’s upload allocation. The slot is reused only after its fence retires. Exceeding capacity fails the frame explicitly. |
| Renderer → AMD | Providers are enumerated per effect for the chosen device. Create contexts, query their active versions, log the actual resolution and resource requirements, and fail strict mismatches. Rebind the engine descriptor heaps after provider dispatch. |
| Presentation → operator | The ordinary renderer draws its own HUD. The FG proxy invokes the game’s callback with a clean image and the registered UI texture. The process writes per-pass rows, version logs, callback counts and explicit failure messages. It never writes keyboard or mouse data from interactive play. |
| Audio | A 48 kHz mono effect bank feeds 16 rotating XAudio2 voices plus a looping rain voice. A failed output device leaves the game playable silently. The preview mixes the same procedural effects against scripted event times without accessing any desktop recording device. |

### Pinned components

* [AMD FSR SDK 2.4.0](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/tree/7539ae8b6568ad29ed78a753404351daf3b5cca7) provides the original versioned DX12 headers, loader import library, loader and signed effect DLLs. [The versioned release](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/releases/tag/v2.4.0) is the baseline. The driver can change the set of available providers. See [the recorded signatures and SHA-256 digests](amd-runtime.json).
* The build uses the AMD Anti-Lag 2 DX12 header from the same kit. [AMD's integration instructions](https://github.com/GPUOpen-LibrariesAndSDKs/AntiLag2-SDK) specify where input sampling and FG markers go.
* The Windows build uses the system Direct3D 12 runtime. A developer with [Agility SDK 1.620.2](https://www.nuget.org/packages/Microsoft.Direct3D.D3D12/1.620.2) can opt into version 620 for a local rebuild. The GitHub builds do not bundle Microsoft runtime DLLs. Hardware feature queries select the shader library.
* [DirectX Graphics Samples](https://github.com/microsoft/DirectX-Graphics-Samples/tree/master/Samples/Desktop/D3D12Raytracing/src/D3D12RaytracingSimpleLighting) and the [DXR functional specification](https://microsoft.github.io/DirectX-Specs/d3d/Raytracing.html) are engineering references. This game builds its original geometry, materials and animation at runtime. Fonts come from the running Windows system.
* See [AMD’s license](../third_party/amd/LICENSE.md), [third-party notices](../third_party/amd/amd-notices.md) and [Anti-Lag notices](../third_party/amd/antilag2/LICENSE.txt).

### Initialization and teardown

1. Set DPI awareness and resolve the executable directory. Register the window and initialize COM. Build static geometry, the actor vertex catalog, type atlas and sign atlas.
2. Enumerate high-performance hardware adapters. Require Direct3D feature level 12_0, hardware ray tracing and at least SM 6.6. Create the direct and compute queues, fence events and AMD contexts. `--no-rt` skips tracing for comparison but retains this adapter-selection policy.
3. Choose native or proxy flip-discard presentation. Set the maximum frame latency to one, check tearing support and use a waitable swap chain. Disable DXGI's automatic Alt+Enter conversion. Create pipeline states, SRVs, UAVs, RTVs, depth views and frame-local storage. Upload initial assets and finish the immutable city BLAS before play.
4. Retire the selected slot. Update latency control, sample input, step the simulation, export poses, submit rendering, issue any FG markers, present, and signal slot retirement. The graphics queue orders the shared render targets. It waits for the correct compute completion before reading the deformed vertices.
5. On exit, retire graphics work and collect remaining timestamps. Release acquired back buffers, wait for outstanding proxy presents with callbacks still registered, disable interpolation, destroy contexts, release the swap chain and close handles. A failed HRESULT or AMD API call is reported with the operation. Device loss currently ends the session. A shipping build needs recovery and a controlled device-recreation test.

# 2. Combat, presentation and verification

### Time and direction

`Arena::tick` is independent of the video refresh rate and generated frames. In each active step the arena latches edges, checks freeze, advances physical debris, evaluates the player, evaluates the enemy, resolves enemy contact first, resolves the player cut, corrects overlap, resolves posture and deaths, then increments the simulation clock. The impact step sets the freeze counter. The next 45 wall ticks of a sword clash leave poses and simulation time unchanged. Jitter, reconstruction and display composition can still run through a freeze.

Fresh contact against a matching guard is valid at ages 0 through 119 ms. An unaligned guard fails. A held matching guard at 120 ms can block, while a released tap has expired. Holding another angle cannot retroactively activate a new parry. A guard rearm delay prevents repeated clicks from covering every instant. A dash or attack can commit a different action. The 165 ms command buffers use the simulation clock. The final 110 ms of recovery allow guard and dash cancels. Movement is clamped to the rooftop and actors are separated on the ground.

### Practice and accepted input

The [F3 drill](../src/drill.hpp) repeats a real Ronin strike. Each attack uses the campaign’s timebase and fresh-press rules. A new match resets only after 1,050 ms of feedback. The drill tracks the accepted guard before impact, or the first late input when there is no such guard. Health resets between trials and each trial advances to the next sector. The UI cue uses the same strict inequality as the simulation. A press 119 ms early can parry and one 120 ms early cannot. The cleaver cue uses the independent 150 ms dash window. Stance assist never supplies a press.

In the Windows input harness, 128 parries across all directions were followed by a 120 ms early tap, an incorrect angle and a tap 42 ms late. These are control tests with the game’s internal clock. The optical marker uses the wall tick when guard actually starts so that waiting in recovery is included in a measurement. See [the test output](verification.txt).

### Damage envelopes

| Move | Spatial rule | Resolution |
|---|---|---|
| Normal sword | Forward dot ≥ 0.38, reach 2.37 m, enemy height ≤ 1.5 m, age ≥ 25 ms inside Cut | 16 damage, or 24 at chain step three, before bonuses and armor |
| Charged draw | Forward dot ≥ 0.1 and reach 3.02 m, same contact age | 42 damage before modifiers, with a lunge and 340 ms refractive arc |
| Ronin | Reach 2.55 m, facing dot above 0.29 | Mirrored directions clash. Three quick repeated sectors provoke a 405 ms counter windup. A normal hit deals 17, the counter 27. |
| Mantis | 865 ms wall approach followed by a 655 ms dive. The landing stops tracking in the final 215 ms. Dive reach 2.74 m | A held block takes 100 strain, a missed dive guard costs 24 HP. A successful parry staggers the attacker for 1000 ms. |
| Juggernaut | Normal reach 3.13 m. A 1040 ms cleaver windup commits to a 3.57 m reach and forward dot above 0.05 | Cleave damage is 36 and guard cannot stop it. A correct flank needs an active dash with signed lateral alignment above 0.52. A wrong-side invulnerable dodge avoids the hit without unlocking the last plate. |

The proxy volumes and single-contact flags are authored gameplay rules. For production, export blade sockets and hand pose curves in meters, sweep the edge between successive poses against capsules, and log the time of closest contact. Compare the sweep against this implementation under a feature switch. Preserve deliberate timing forgiveness, the 120 ms boundary and the single-hit restriction. Review the worst disagreements frame by frame before changing health authority. Current articulated meshes are rigid sections with procedural IK. Tight camera collision, finger articulation, physical wardrobe movement and camera comfort still need an art and animation pass.

### Independent checks

* [Combat tests](../tests/combat_tests.cpp) cover the full 64-cell matrix, timing boundaries, freeze buffering, chain decay, armor, directional dodge, victory and loss. The schedule comparison runs one identical sequence of 1 ms inputs at eight display rates. The hash checks repeatability on this build. It is not a cross-architecture lockstep guarantee.
* [Input and camera tests](../tests/game_tests.cpp) send messages to the game’s own hidden test window. They sample 5,610 gameplay poses across two scripted paths, verify an eye-relative sword, check that V has no camera effect, exercise free look and retry, and check the queue controller.
* [Replay](../tests/replay.cpp) decodes round, wall time, yaw, movement, sector and four action bits in the [scripted tape](../tests/data/rooftop-actions.csv). Bits 1, 2, 4 and 8 mean guard, draw, cut and dash. It sends the same actions through two paths, checks clock, health, posture, armor, heat, positions and transitions, then requires all three duels to end in victory. The script reads combat state and precise timing. Its perfect result is not a player skill estimate.
* For a release, recruit first-time players and practiced action players. Record time to first successful counter, repeated missed directions, unintentional guard changes and unsupported controller or accessibility needs with consent. Confirm a player can distinguish a normal tell, a dive and the unblockable cue without color alone. No human study is claimed.

# 3. RT, reconstruction and presentation

### Resource contract

| Resource | Format and dimensions at Quality | Producer → consumer |
|---|---|---|
| Base color and roughness | RGBA8 UNORM, 2560 × 1440 | Raster G-buffer → raygen and lighting. RGB stores square-root encoded albedo |
| Normal and emission | RGBA16F, 2560 × 1440 | Raster G-buffer → raygen and lighting |
| Depth | R32 typeless, D32_FLOAT DSV, R32_FLOAT SRV, normal Z, near 0.065 m and far 260 m | Raster → effect depth test, reconstruction and FG preparation |
| Motion | RG16F, 2560 × 1440 | Previous unjittered clip position minus current unjittered position in render pixels. `motionVectorScale={1,1}` |
| Specular and area visibility | RGBA16F, 1280 × 720 | `GlossyRayGen` writes RGB radiance and visibility in A → joint upsampling |
| Indirect and spark visibility | RGBA16F, 1280 × 720 | One cosine-weighted diffuse sample and visibility in A → lighting |
| Additive and refraction | RGBA16F and RG16F, 2560 × 1440 | Depth-tested effects with additive blending → offset and radiance in `Shade` |
| Reactive and transparency | Independent R8 UNORM targets, 2560 × 1440 | Maximum blending preserves the highest response under overlap → AMD descriptors and audit |
| HDR, bloom and reconstructed scene | RGBA16F at 2560 × 1440, 640 × 360 and 3840 × 2160 respectively | Lighting → bloom and reconstruction → tone mapping |
| HUD and final color | RGBA8 UNORM, 3840 × 2160 | Premultiplied HUD atlas draw → native final or separate FG composite. Final alpha is one |

### DXR work and scheduling

The city contains 27,226 triangles. Only the active actor set enters the per-slot skinned buffer. With the player, the Ronin uses 11,802 triangles, Mantis 11,522 and Juggernaut 11,168. The vertex catalog stores all actors. A per-group offset selects the opponent at skin time. Hidden actor bodies never pollute the live dynamic BLAS.

The static BLAS favors trace speed. The dynamic BLAS permits in-place updates and favors builds. Rebuild whenever the primitive count or active group changes. Rebuild after 60 uses of a slot to limit distortion during large changes of pose. The two-instance TLAS uses an update-capable allocation. Issue UAV ordering after acceleration structure writes. Each direct-queue draw consumes only the immutable city data while compute writes the selected slot. Actor rendering and the TLAS wait on the skin fence.

In regular play the [queue policy](../src/scheduler.hpp) observes the actor draw plus TLAS and inter-queue wait span. A signal is counted only if that span exceeds 2.5 ms while the skin and BLAS work total less than 1.5 ms. Four signals within 64 observations, after at least 32 observations, move the work to the direct queue for the rest of the session. The first slot is retired before switching. Each frame carries its own clock source, so in-flight work keeps correct timestamps. This heuristic is an engineering choice for this machine, not a universal hardware limit. Fixed routes remain available for repeatability.

The [DXR state object](../src/device.cpp) uses a 32-byte payload, 8-byte triangle attributes, 32-byte shader identifiers at 64-byte table offsets and recursion depth one. [The raygen shader](../shaders/rays.hlsl) iterates the second glossy bounce after a sufficiently smooth hit. Roughness above 0.45 suppresses glossy rays but leaves local GI and shadows available. The local distance cutoff is 19 m. Emissive geometry, a line-segment blade, flickering signs and a moving cluster of bright sparks illuminate the surface. A stochastic area-light sample and a nearby spark-cluster visibility test produce softening after filtering. There are no baked lightmaps. This is a finite, stylized hybrid estimator. It does not ray trace an independent emitter for every particle.

SM 6.9 enables the optional `dx::MaybeReorderThread` call. [Microsoft describes SER](https://devblogs.microsoft.com/directx/ser/) and [the SM 6.9 release](https://devblogs.microsoft.com/directx/shader-model-6-9-retail-and-more/). The driver can legally preserve the original order. Full DXR Tier 1.2 remains a hardware gate. The opaque triangle pipeline has no opacity-micromap dependency. SM 6.6 is the alternate shader library.

### AMD integration

`Fidelity::init` calls the SDK’s version enumeration for each effect and records the active provider. Strict mode is a separate executable test. No version string is patched. Only a new compatible vendor runtime, a rebuilt integration using the matching ABI when required, and a passing provider probe can qualify a future version.

The upscaler is configured for HDR color with auto exposure, unit pre-exposure and sharpening 0.21. Query the Quality render resolution before allocating maps and validate the expected ratio. Apply the queried Halton jitter in projection, remove it for motion and unprojection, and supply the matching offsets to both contexts. Camera discontinuities replace the previous view and pose, zero motion and reset history. A jump greater than 2.2 m, a large view reversal, a menu transition or explicit retry also resets temporal state.

[The official ML manual](https://gpuopen.com/manuals/fsr_sdk/techniques/super-resolution-ml/) governs the neural provider. The SDK owns model and matrix-instruction selection. The engine cannot force FP8 or WMMA by setting a context flag. No binary disassembly, unsupported override or custom neural substitute is used. The recorded mask resource flags for 4.1.2 mean color, depth and motion are declared required. The 3.1.6 compatibility run reports optional mask bits `0x30`. The [actual shader writes](../shaders/effects.hlsl) and [readback tests](../tests/signals.cpp) are independent of whether the selected provider consumes them.

The [frame-generation code](../src/fidelity.cpp) uses the AMD DX12 proxy, frame IDs incrementing once per game frame, `ConfigureDescFrameGeneration` and `DispatchDescFrameGenerationPrepareV2`. It supplies depth, motion, basis vectors, camera position, FOV, timing, jitter and reset. The interpolation callback invokes `ffxDispatch`. The UI registration requests premultiplied internal double buffering. Each [presentation callback](../src/composition.cpp) reads the clean SDR scene and HUD as SRVs, writes `ui.rgb + scene.rgb × (1 − ui.a)` with opaque alpha, then restores borrowed states. The generated RGB can be valid even when its incoming alpha is zero. Only final images represent the displayed composition. See [AMD’s frame interpolation manual](https://gpuopen.com/manuals/fsr_sdk/techniques/frame-interpolation-ml/).

Anti-Lag 2 initialization returned S_OK on the tested device. Update runs after pacing and ahead of polling. With FG the app sets the documented swapchain private data and marks end of rendering before Present. The proxy handles its own per-output frame type. Software marker success alone cannot establish electrical-to-optical delay.

# 4. Validation and release plan

1. **Build reproducibility.** From a clean checkout, rebuild with the documented SDK and verify the provider names, built modules and compiler diagnostics. Retain the output from `VERIFY.cmd`. Inspect the 4K screenshots and replay the recorded tape. A game update that changes the expected inputs or result must explain and re-record the change.
2. **Graphics correctness.** Validate the full matrix with both queues, FG on and off, small and 4K buffers, camera cuts and blade draws. Run the Direct3D debug layer and GPU-based validation on a Windows machine with [Graphics Tools available](https://learn.microsoft.com/en-us/windows/win32/direct3d12/dml-debug-layer). Track warnings by resource and pass. Require zero validation errors, device removals and missing transitions before shipping.
3. **Performance.** Follow [the measurement protocol](VERIFICATION.md). Use PIX timing captures or Radeon GPU Profiler to correlate queue delays, shader occupancy, bandwidth and BLAS cost with the same scripted frame IDs. No PIX or RGP capture is claimed here. Use short runs for iteration, then isolated sustained full-display runs. Retain cold launches, warm captures and the failed tails. Measure FG separately.
4. **Image and input.** Compare HUD change regions at the cut, the first two frames after a slash and edge disocclusion against matched reference frames. Review moving content at normal speed and frame by frame. Check with an electrical switch and center-screen photodiode before any physical latency claim.
5. **Content and reliability.** Keep first-person framing through every incoming animation. Add device recovery, window resizing and ultrawide layout tests, remappable bindings, gamepad support if required, photosensitivity and reduced-motion options, and long-duration memory and thermal testing. This preview is unsigned.
