# Kinetic Shard 0.1.0 verification

[Project](../README.md) · [Hardware and gameplay test transcript](verification.txt) · [Rendering architecture](PRODUCTION.md)

## Checked on the Windows preview build

The capture machine used a Radeon RX 9070 XT and the Windows DirectX runtime. The hardware reported DXR 1.1 and Shader Model 6.8. The executable chose its SM 6.6 ray library, Upscaling 4.1.2 at Quality 2560 × 1440 → 3840 × 2160, and optional Frame Generation 4.0.2. Anti-Lag 2 initialization succeeded. The adapter did not offer 4.1.3. Runtime selection can differ with the driver.

- **Combat.** 363 checks covered eight directions, timing boundaries, dodges, armor, heat, hit-stop, loss and victory. The combat replay produced the same final state hash at eight display schedules from 30 to 360 Hz.
- **Input and camera.** 87 checks exercised first-person poses, keyboard and mouse input, the drill, target lock and render queue selection. The [scripted tape](../tests/data/rooftop-actions.csv) replayed 24,500 one-millisecond steps through both the simulation and the Windows input handler. It cleared all three opponents with five parries, two dodges, three armor breaks and three charged draws. The video is a scripted game capture at 1080p60.
- **Rendering.** Matched 4K frames with and without DXR differed by more than 15 summed RGB code values at 2,564,219 pixels. The draw and parry readbacks had matching reactive and transparency coverage. The 180° turn test checked six real and interpolated composites. No HUD disagreement was found in those frames. This is a bounded pixel test. Motion artifacts in other scenes remain possible.

## Two 4K offscreen runs

Each run rendered 2,880 base frames using the same duel script. The table excludes the first 120 frames. All values are milliseconds from GPU timestamp queries. The last row adds the interpolation and two composition spans for each corresponding source frame before taking the percentile.

| Measured work | Samples | Median | p95 | p99 | Max |
|---|---:|---:|---:|---:|---:|
| [Base rendering](captures/preview-base.csv), default queues | 2,760 | 2.908 | 3.133 | 3.219 | 4.980 |
| [Base rendering with FG enabled](captures/preview-fg.csv) | 2,760 | 2.986 | 3.219 | 3.302 | 3.426 |
| FG run including [all three callback spans](captures/preview-fg-callbacks.csv) | 2,760 | 4.899 | 5.150 | 5.319 | 7.746 |

The render clock ends before Present. The FG sum is a work estimate and may include overlapping intervals. The preview runs were below 8.33 ms for all measured base frames. Earlier development builds under competing GPU load had significant stalls. In two earlier adaptive runs, 653 and 44 frames out of 2,760 exceeded 8.33 ms. Results depend on system load, resolution and driver. Full-screen 120 FPS, a complete D3D12 debug-layer run and sub-28 ms physical latency remain unverified.

## Reproduce

Run from a source checkout after restoring the DLLs as described in the [build instructions](../README.md).

```bat
VERIFY.cmd
BENCHMARK.cmd
python -B tools\analyze.py --warmup 120 --gate all evidence\benchmark.csv
python -B tools\analyze.py --warmup 120 docs\captures\preview-base.csv docs\captures\preview-fg.csv
```

To compare the same script with interpolation, use `start "" /wait bin\KineticShard.exe --test bench --fg --frames 2880 --warmup 120 --tag check-fg` in Command Prompt. Analyze `evidence\check-fg.csv` with the same warm-up. Keep its companion `-callbacks.csv` file in the same directory.

For display timing, the optional [PresentMon helper](../tools/Measure-Presentation.ps1) expects the signed [Intel console utility](https://github.com/GameTechDev/PresentMon/blob/main/README-ConsoleApplication.md). Run in PowerShell 7 with the utility on PATH. These commands open an attended full-display test. Escape interrupts the run.

```powershell
$monitor = (Get-Command PresentMon.exe -CommandType Application).Source
.\tools\Measure-Presentation.ps1 -PresentMon $monitor -Tag full-base -FullDisplay -Adaptive -Seconds 120
python -B tools\analyze.py --warmup 90 evidence\full-base.csv
```

The optical marker in `bin\KineticShard.exe --drill --latency` lights up at guard acceptance. To measure switch-to-panel time, acquire switch and center-screen photodiode channels on the same clock at 10 kHz or faster. Collect at least 100 separated trials per mode. The [calculator](../tools/optical.py) expects `t_us,switch,photodiode` and calibrated rising thresholds. Its arithmetic tests use software fixtures only.

## Runtime notes

The public build uses the system DirectX runtime. For an optional developer build with Microsoft Agility SDK 1.620.2, supply its x64 runtime locally in `bin\D3D12` and set `KS_AGILITY_620=1` in the current build shell before building. The regular Windows release needs no additional Microsoft SDK. The AMD import library and headers are in the repository. The game archive carries three [pinned AMD binaries](amd-runtime.json).
