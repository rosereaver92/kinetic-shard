# Kinetic Shard in the browser

[Play on GitHub Pages](https://rosereaver92.github.io/kinetic-shard/) · [Windows edition](../README.md)

Choose **Start duel** to play all three opponents or **Parry drill** for repeatable guard timing. Damage, posture, armor loss, hit-stop and parry timing run locally. There is no sign-in, server process or saved progress. The game contains flashing lights and rapid motion.

| Action | Desktop | Touch |
|---|---|---|
| Move | WASD | Left pad |
| Slash | Left mouse or J | Slash |
| Parry · hold to heat | Right mouse or K | Guard |
| Charged draw | Hold Q for 550 ms, release | Hold Draw, release |
| Dash | Direction + Space | Pad + Dash |
| Stance | 1–8 clockwise from north, scroll or flick | Swipe on the arena |
| Angle assist | T or Controls | Controls |
| Free look | L or middle mouse, F turns around | Target lock by default |
| Pause | P or Esc | Pause button |
| Sound | M | Speaker in the menu |

Angle assist starts enabled. It chooses the incoming angle while you handle timing. The cleaver still requires a directional dash. On touch, Dash follows the cleaver prompt if the pad has no horizontal input. Win an opening, hold draw until it charges and release in range. On defeat, retry the current duel.

## Runtime

The [C++ bridge](bridge.cpp) links the same arena, drill, city, fighter geometry, skeletal animation and effects sources as the Windows application. The bridge takes millisecond steps and exports mesh and pose data from WebAssembly memory. The [WebGL 2 renderer](../web/render.js) uses planar reflections, procedural lighting, a bloom pass and a screen-space edge filter. Browser audio uses Web Audio and the HUD uses a separate canvas. DXR, AMD FSR and Anti-Lag are Windows features. Browser latency and performance vary by device.

## Rebuild and test

Use [WASI SDK 35](https://github.com/WebAssembly/wasi-sdk/releases/tag/wasi-sdk-35) on the same drive as the project. Set `WASI_SDK_PATH` to its extracted folder, or pass that folder as the first argument to the Python script. A short SDK path helps on Windows. From the repository root, with Python 3.11+ and Node.js 22.12+ or newer, run

```sh
python browser/build.py
node browser/replay.mjs
python -m http.server 8000 --bind 127.0.0.1 --directory web
```

Open [localhost](http://127.0.0.1:8000/) and stop the preview with Ctrl+C. The compiled module is checked in, so the last command is enough for a preview. Opening the HTML from the filesystem can block module loading.

The replay compares 24,500 inputs with the Windows reference tape, including health, armor, heat, posture, time, freeze state and outcomes. It also checks a 65 ms parry and a defeat. The Pages branch contains the contents of [web](../web/) only. Changes to the desktop project have no effect on a published browser build until it is rebuilt and the Pages branch is updated.

The [runtime notices](../web/NOTICES.txt) and [Anton font license](../web/OFL.txt) travel with the site.
