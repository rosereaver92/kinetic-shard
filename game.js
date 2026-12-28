import { createArena } from "./core.mjs";
import { renderer } from "./render.js";
import { paint, names } from "./hud.js";
import { enable, sound } from "./audio.js";

const $ = (id) => document.getElementById(id);
const dialog = document.querySelector("dialog");
const touch = matchMedia("(pointer:coarse)").matches || navigator.maxTouchPoints > 0;
let w, read, message, draw;
let mode = "home",
  practice = false,
  assist = true,
  locked = true,
  muted = false,
  sector = 2;
let yaw = 0,
  pitch = 0,
  edges = 0,
  padX = 0,
  padZ = 0,
  mx = 0,
  my = 0,
  lastMotion = 0;
let clock = 0,
  rest = 0,
  quality = 1,
  slow = 0,
  fast = 0,
  lastRender = -1;
const keys = new Set();
const controls = ["KeyW", "KeyA", "KeyS", "KeyD", "KeyK", "KeyJ", "KeyQ", "Space"];
function fail(error) {
  console.error(error);
  mode = "error";
  $("menu").hidden = false;
  $("hud").hidden = $("touch").hidden = $("pause").hidden = true;
  $("error").textContent = error.message || "The game could not load.";
  $("play").disabled = false;
  $("play").querySelector("span").textContent = "Reload";
  $("practice").disabled = true;
}
function resetInput() {
  keys.clear();
  edges = 0;
  mx = my = padX = padZ = 0;
  $("pad").firstElementChild.style.transform = "";
  w.release();
}
function show(which) {
  mode = which;
  const active = mode === "play",
    home = mode === "home",
    s = read();
  $("menu").hidden = active;
  $("hud").hidden = $("pause").hidden = !active;
  $("touch").hidden = !active || !touch;
  if (active) return;
  if (document.pointerLockElement) document.exitPointerLock();
  resetInput();
  const pages = {
    home: ["Night shift", "Kinetic", "Shard", "Start duel", ""],
    pause: [practice ? "Parry drill" : "Duel 0" + (s[0] + 1), "Game", "Paused", "Resume", ""],
    win: [
      "District 07",
      "Night",
      "Cleared",
      "Play again",
      s[24] + " parries · " + s[25] + " dodges · " + s[26] + " plates broken",
    ],
    lost: [
      "Duel 0" + (s[0] + 1),
      "Blade",
      "Broken",
      "Retry duel",
      [
        "Vary your stance with 1–8. Parry as the ring turns cyan, then slash.",
        "Parry the dive. Hold draw until it charges, then release to cut the armor.",
        "Dash with the arrow as the ring turns cyan. Hold draw and release during the opening.",
      ][s[0]],
    ],
    clear: [
      "Duel 0" + (s[0] + 1),
      "Duel",
      "Cleared",
      "Next duel",
      s[0] === 0 ? "Next up · Mantis Interceptor" : "Next up · Heavy Juggernaut",
    ],
  };
  const [k, a, b, play, text] = pages[mode];
  $("kicker").textContent = k.toUpperCase();
  $("title").firstChild.textContent = a;
  $("title").lastElementChild.textContent = b;
  $("summary").textContent = text;
  $("summary").hidden = !text;
  $("play").querySelector("span").textContent = play;
  $("practice").textContent = home ? "Parry drill" : "Main menu";
  $("enemy").hidden = practice || mode === "win";
  $("enemy").querySelector("strong").textContent = names[s[0]];
  $("index").textContent = "0" + (s[0] + 1) + " / 03";
  [...$("pips").children].forEach((p, i) => {
    p.classList.toggle("on", i === s[0]);
  });
  lastRender = -1;
}
function begin(drill = false) {
  if (mode === "error") {
    location.reload();
    return;
  }
  if (!w || mode === "play" || dialog.open) return;
  if (mode !== "pause") {
    practice = drill;
    sector = 2;
    locked = true;
    if (mode === "clear") {
      if (!w.nextRound()) return;
    } else w.start(mode === "lost" ? read()[0] : 0, +practice);
    yaw = read()[29];
    pitch = read()[30];
  }
  resetInput();
  show("play");
  clock = performance.now();
  rest = 0;
  enable(muted);
  if (!touch) capturePointer();
}
function capturePointer() {
  if (document.pointerLockElement || !$("world").requestPointerLock) return;
  try {
    $("world")
      .requestPointerLock()
      ?.catch(() => {});
  } catch {}
}
function pause() {
  if (mode === "play") show("pause");
}
function home() {
  if (!w) return;
  practice = false;
  w.start(0, 0);
  show("home");
}
function toggleAssist() {
  assist = !assist;
  $("assist").textContent = "Angle assist · " + (assist ? "on" : "off");
}
function mute() {
  muted = !muted;
  enable(muted);
  $("waves").setAttribute("d", muted ? "M16 9l6 6m-6 0 6-6" : "M15 8q4 4 0 8M18 5q7 7 0 14");
}
$("play").onclick = () => begin();
$("practice").onclick = () => (mode === "home" ? begin(true) : home());
$("help").onclick = () => dialog.showModal();
$("close").onclick = () => dialog.close();
$("assist").onclick = toggleAssist;
$("pause").onclick = pause;
$("mute").onclick = mute;
$("full").hidden = !document.fullscreenEnabled;
$("full").onclick = async () => {
  if (document.fullscreenElement) await document.exitFullscreen();
  else await document.documentElement.requestFullscreen();
};
window.addEventListener("blur", pause);
document.addEventListener("visibilitychange", () => {
  if (document.hidden) pause();
});
document.addEventListener("pointerlockchange", () => {
  if (!document.pointerLockElement) pause();
});
$("world").addEventListener("webglcontextlost", () =>
  fail(Error("Graphics context lost. Reload to restart.")),
);
function press(key) {
  if (keys.has(key)) return;
  keys.add(key);
  edges |= { KeyJ: 4, Space: 8, KeyK: 16, KeyQ: 32 }[key] || 0;
}
function toggleLock() {
  locked = !locked;
  if (!locked) capturePointer();
}
window.addEventListener("keydown", (e) => {
  if (dialog.open || e.altKey || e.ctrlKey || e.metaKey) return;
  const key = e.code;
  if (e.repeat) {
    if (mode === "play") e.preventDefault();
    return;
  }
  if (key === "KeyM") {
    mute();
    return;
  }
  if (mode !== "play") {
    if (key === "Enter" && document.activeElement.tagName !== "BUTTON") {
      e.preventDefault();
      begin();
    }
    if (key === "KeyP" && mode === "pause") begin();
    if (key === "KeyR" && mode === "lost") begin();
    return;
  }
  if (["KeyP", "Escape"].includes(key)) {
    pause();
    return;
  }
  if (controls.includes(key)) {
    e.preventDefault();
    press(key);
  } else if (/^Digit[1-8]$/.test(key)) sector = Number(key[5]) - 1;
  else if (key === "KeyT") toggleAssist();
  else if (key === "KeyL") toggleLock();
  else if (key === "KeyF") {
    locked = false;
    yaw += Math.PI;
  }
});
window.addEventListener("keyup", (e) => keys.delete(e.code));
window.addEventListener("contextmenu", (e) => e.preventDefault());
$("world").addEventListener("mousedown", (e) => {
  if (mode !== "play" || (touch && e.sourceCapabilities?.firesTouchEvents)) return;
  if (e.button === 1) {
    e.preventDefault();
    toggleLock();
  } else if (e.button === 0 || e.button === 2) press(e.button === 0 ? "KeyJ" : "KeyK");
});
window.addEventListener("mouseup", (e) => {
  if (e.button !== 1) keys.delete(e.button === 0 ? "KeyJ" : "KeyK");
});
window.addEventListener("wheel", (e) => {
  if (mode === "play") sector = (sector + (e.deltaY < 0 ? 1 : 7)) % 8;
});
function motion(dx, dy) {
  if (!locked) {
    yaw += dx * 0.00215;
    pitch = Math.min(0.84, Math.max(-0.79, pitch - dy * 0.00195));
  } else {
    const now = performance.now();
    if (now - lastMotion > 90) mx = my = 0;
    lastMotion = now;
    mx += dx;
    my += dy;
    if (mx * mx + my * my >= 324) {
      sector = (Math.round((Math.atan2(mx, -my) * 4) / Math.PI) + 8) % 8;
      mx = my = 0;
    }
  }
}
window.addEventListener("mousemove", (e) => {
  if (mode === "play") motion(e.movementX, e.movementY);
});
let swipe;
$("world").onpointerdown = (e) => {
  if (e.pointerType === "touch") swipe = [e.clientX, e.clientY];
};
$("world").onpointermove = (e) => {
  if (swipe && mode === "play" && e.pointerType === "touch") {
    motion(e.clientX - swipe[0], e.clientY - swipe[1]);
    swipe = [e.clientX, e.clientY];
  }
};
$("world").onpointerup = $("world").onpointercancel = () => (swipe = null);
for (const b of document.querySelectorAll("#touch button")) {
  b.onpointerdown = (e) => {
    e.preventDefault();
    b.setPointerCapture(e.pointerId);
    press(b.dataset.bind);
  };
  b.onlostpointercapture = () => keys.delete(b.dataset.bind);
}
const pad = $("pad");
pad.onpointerdown = (e) => {
  pad.setPointerCapture(e.pointerId);
  pad.onpointermove(e);
};
pad.onpointermove = (e) => {
  if (!pad.hasPointerCapture(e.pointerId)) return;
  const r = pad.getBoundingClientRect(),
    x = e.clientX - r.left - r.width / 2,
    z = r.top + r.height / 2 - e.clientY;
  const k = Math.max(36, Math.hypot(x, z));
  padX = x / k;
  padZ = z / k;
  pad.firstElementChild.style.transform = "translate(" + padX * 34 + "px," + -padZ * 34 + "px)";
};
pad.onlostpointercapture = () => {
  padX = padZ = 0;
  pad.firstElementChild.style.transform = "";
};
function simulate(ms) {
  const held = (k) => +keys.has(k);
  let x = held("KeyD") - held("KeyA") + padX,
    z = held("KeyW") - held("KeyS") + padZ;
  const s = read();
  if (touch && edges & 8 && s[12] && s[11] > 0 && Math.abs(x) < 0.2) {
    x = s[12];
    z = 0;
  }
  w.step(ms, x, z, sector, edges | held("KeyK") | (held("KeyQ") << 1), +assist, +locked, yaw, pitch);
  edges = 0;
  const after = read();
  yaw = after[29];
  pitch = after[30];
  sound(w.sounds());
  if (after[1] && after[20] > 930) show(["", "clear", "lost", "win"][after[1]]);
}
function frame(now) {
  if (mode === "error") return;
  try {
    const delta = now - clock;
    clock = now;
    if (mode === "play") {
      if (delta > 1100) {
        pause();
      } else {
        rest += Math.max(0, Math.min(delta, 120));
        const ms = Math.floor(rest);
        rest -= ms;
        if (ms) simulate(ms);
        if (delta > 23) {
          slow++;
          fast = 0;
        } else {
          slow = Math.max(0, slow - 1);
          fast++;
        }
        if (slow > 9) {
          quality = Math.max(0.22, quality * 0.72);
          slow = 0;
        }
        if (fast > 180) {
          quality = Math.min(1, quality + 0.1);
          fast = 0;
        }
      }
    }
    if (mode === "play" || lastRender < 0 || now - lastRender > (mode === "home" ? 32 : 220)) {
      const s = read();
      draw(mode === "home", mode === "home" ? now * 0.001 : s[17] * 0.001, s, quality);
      if (mode === "play") paint($("hud"), read(), practice, assist, locked, message, touch);
      lastRender = now;
    }
    requestAnimationFrame(frame);
  } catch (e) {
    fail(e);
  }
}
async function boot() {
  const res = await fetch("./shard.wasm");
  if (!res.ok) throw Error("Game data unavailable. Refresh to try again.");
  const core = await createArena(await res.arrayBuffer());
  await document.fonts.load("32px Anton");
  draw = renderer($("world"), core.w);
  ({ w, read, message } = core);
  home();
  $("play").disabled = $("practice").disabled = false;
  requestAnimationFrame(frame);
}
boot().catch(fail);
