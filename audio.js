// Short synthesized sword effects. Audio starts with a user gesture.
let ctx, master, noise;
export function enable(muted) {
  if (!window.AudioContext) return;
  if (!ctx) {
    ctx = new AudioContext();
    master = ctx.createGain();
    master.connect(ctx.destination);
    noise = ctx.createBuffer(1, ctx.sampleRate, ctx.sampleRate);
    const b = noise.getChannelData(0);
    for (let i = 0; i < b.length; i++) b[i] = Math.random() * 2 - 1;
  }
  master.gain.value = muted ? 0 : 0.38;
  if (ctx.state === "suspended") ctx.resume().catch(() => {});
}
export function sound(bits) {
  if (!ctx || !bits) return;
  const t = ctx.currentTime;
  function play(hz, duration, amp, finish = hz, air = false) {
    const gain = ctx.createGain();
    let src, filter;
    if (air) {
      src = ctx.createBufferSource();
      src.buffer = noise;
      filter = ctx.createBiquadFilter();
      filter.type = "bandpass";
      src.connect(filter);
    } else {
      src = ctx.createOscillator();
      filter = src;
    }
    filter.frequency.setValueAtTime(hz, t);
    filter.frequency.exponentialRampToValueAtTime(finish, t + duration);
    gain.gain.setValueAtTime(0.0001, t);
    gain.gain.linearRampToValueAtTime(amp, t + 0.006);
    gain.gain.exponentialRampToValueAtTime(0.0001, t + duration);
    filter.connect(gain);
    gain.connect(master);
    src.start(t);
    src.stop(t + duration);
  }
  if (bits & 97) play(4100, 0.27, 0.68, 370, true);
  if (bits & 30) {
    play(225, 0.21, 0.55, 45);
    play(6300, 0.21, 0.57, 1170, true);
  }
  if (bits & 22)
    for (const hz of [1230, 1842, 3130, 4042]) play(hz, bits & 2 ? 0.68 : 0.26, 0.11, hz * 0.985);
  if (bits & 768) play(590, 0.15, 0.16, 920);
  if (bits & 4096) play(1650, 0.35, 0.2, 1690);
  if (bits & 128) play(130, 0.56, 0.14, 570);
  if (bits & 2048) {
    play(152, 0.73, 0.73, 32);
    play(2700, 0.89, 0.6, 220, true);
  }
}
