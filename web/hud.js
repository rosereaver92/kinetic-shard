export const names = ["Ronin Enforcer", "Mantis Interceptor", "Heavy Juggernaut"];
const ice = "#76f8ff",
  red = "#ff543d",
  white = "#fff8ef",
  gold = "#ffba58";
const dirs = ["N", "NE", "E", "SE", "S", "SW", "W", "NW"];
export function paint(canvas, s, practice, assist, lock, message, touch) {
  const W = innerWidth,
    H = innerHeight,
    pixel = Math.min(2, devicePixelRatio);
  if (canvas.width !== Math.round(W * pixel) || canvas.height !== Math.round(H * pixel)) {
    canvas.width = Math.round(W * pixel);
    canvas.height = Math.round(H * pixel);
  }
  const c = canvas.getContext("2d");
  c.setTransform(pixel, 0, 0, pixel, 0, 0);
  c.clearRect(0, 0, W, H);
  const small = H < 530 || W < 700;
  const ui = Math.max(0.75, Math.min(1.34, W / 980, H / 660)),
    w = W / ui,
    h = H / ui;
  c.scale(ui, ui);
  const shade = c.createLinearGradient(0, 0, 0, h);
  for (const [p, a] of [
    [0, 0.74],
    [0.19, 0],
    [0.77, 0],
    [1, 0.76],
  ])
    shade.addColorStop(p, "rgba(1,7,14," + a + ")");
  c.fillStyle = shade;
  c.fillRect(0, 0, w, h);
  c.shadowColor = "#030710";
  c.shadowBlur = 5;
  function label(x, y, text, color = white, size = 15, bold = false, align = "center") {
    c.fillStyle = color;
    c.font = bold ? size + "px Anton, sans-serif" : "bold " + size + "px monospace";
    c.textAlign = align;
    c.strokeStyle = "#05111aab";
    c.lineWidth = 2;
    c.strokeText(text, x, y);
    c.fillText(text, x, y);
  }
  function box(x, y, width, height, color) {
    c.fillStyle = color;
    c.fillRect(x, y, width, height);
  }
  function bar(x, y, width, f, color, height = 6) {
    box(x, y, width, height, "#071423d9");
    box(x, y, width * Math.min(1, Math.max(0, f)), height, color);
  }
  const ww = Math.min(w * 0.43, 350),
    x = w * 0.5,
    y = h * 0.5;
  label(x, 32, names[s[0]].toUpperCase(), white, 21, true);
  bar(x - ww / 2, 43, ww, s[3] / s[4], red);
  bar(x - ww / 2, 53, ww, s[7] / 100, gold, 3);
  if (s[5]) label(x, 76, "ARMOR  " + "◆ ".repeat(s[5]), gold, 14);
  if (w > 620) {
    label(29, 35, practice ? "PARRY DRILL" : "DUEL  0" + (s[0] + 1) + " / 03", ice, 16, false, "left");
    label(
      29,
      55,
      practice
        ? s[27] + " / " + s[28] + " PARRIED"
        : (lock ? "LOCK" : "FREE") + "  ·  " + (assist ? "ASSIST" : "MANUAL"),
      white,
      13,
      false,
      "left",
    );
  }
  if (s[1] !== 0) return;
  const remaining = s[11],
    threat = remaining > 0,
    side = threat ? s[12] : 0,
    go = remaining <= 114 && threat;
  const color = go ? ice : side ? gold : red;
  const radius = small ? 34 : 43;
  function ring(r, ink, weight, a = 0, b = Math.PI * 2) {
    c.beginPath();
    c.arc(x, y, r, a, b);
    c.strokeStyle = ink;
    c.lineWidth = weight;
    c.stroke();
  }
  ring(radius, s[16] ? ice : "#e3f3ff66", 1.5);
  for (let i = 0; i < 8; i++) {
    const a = (i * Math.PI) / 4 - Math.PI / 2;
    const incoming = threat && i === s[10] && !side,
      selected = i === s[9];
    ring(radius, selected ? ice : "#fff9", selected ? 5 : 2, a - 0.15, a + 0.15);
    if (incoming) ring(radius + 8, color, 6, a - 0.24, a + 0.24);
  }
  box(x - 1.5, y - 1.5, 3, 3, white);
  if (threat) {
    ring(radius + Math.min(60, Math.max(0, remaining - 110) * 0.106), color, 2.5);
    let instruction = side
      ? side > 0
        ? "DASH RIGHT  →"
        : "←  DASH LEFT"
      : go
        ? "PARRY"
        : "GUARD  " + dirs[s[10]] + (assist ? "" : "  [" + (s[10] + 1) + "]");
    box(x - 87, y + radius + 16, 174, 31, "#060f19c4");
    label(x, y + radius + 40, instruction, color, 21, true);
    if (!touch) label(x, y + radius + 60, remaining + " MS", white, 13);
  } else if (s[14] === 2) {
    bar(x - 67, y + radius + 20, 134, s[15] / 550, ice);
    label(x, y + radius + 47, s[15] >= 550 ? "RELEASE" : "DRAW", white, 16, true);
  } else if (practice || s[34] < 690) {
    const text = message().replaceAll(/\s+\/\s+/g, " · ");
    if (text) label(x, y + radius + 36, text, ice, Math.min(16, (w * 1.46) / text.length));
  } else if (s[40] === 6 || s[41] > 0) label(x, y + radius + 36, "COUNTER", ice, 18, true);
  const bw = Math.min(w * 0.29, 238),
    px = touch ? (w - bw) * 0.5 : 32,
    py = h - (touch ? 38 : 64);
  label(px, py - 10, "VITALS  " + s[2], white, 14, false, "left");
  bar(px, py, bw, s[2] / 100, ice, 8);
  bar(px, py + 12, bw, s[6] / 100, gold, 3);
  if (touch) {
    bar(px, py + 19, bw, s[8], s[8] >= 0.72 ? ice : red, 5);
    return;
  }
  label(
    px,
    py + 40,
    s[23] > 0 ? "DASH  " + s[23] + " ms" : "DASH  READY",
    s[23] > 0 ? white : ice,
    13,
    false,
    "left",
  );
  const bx = w - bw - 32;
  label(bx, py - 10, "THERMAL  " + Math.round(2000 + 4500 * s[8]) + " K", white, 14, false, "left");
  bar(bx, py, bw, s[8], s[8] >= 0.72 ? ice : red, 8);
  box(bx + bw * 0.72, py - 2, 2, 12, white);
  label(
    bx,
    py + 38,
    s[8] >= 0.72 ? "OVERCLOCK" : "HOLD GUARD TO HEAT",
    s[8] >= 0.72 ? ice : gold,
    13,
    false,
    "left",
  );
  if (w > 880) {
    label(x, h - 49, "STANCE  " + dirs[s[9]] + "  [" + (s[9] + 1) + "]", ice);
    label(x, h - 25, practice ? "K  PARRY     P  PAUSE" : "J  SLASH    K  GUARD    Q  DRAW", white, 13);
  }
}
