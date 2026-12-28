import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { createArena } from "../web/core.mjs";
const load = (name) => readFileSync(new URL("../" + name, import.meta.url));
const { w, read, message } = await createArena(load("web/shard.wasm"));
const tape = load("tests/data/rooftop-actions.csv").toString().trim().split(/\r?\n/).slice(1);
w.start(0, 0);
for (const line of tape) {
  const a = line.split(",").map(Number);
  if (read()[0] !== a[1]) assert.equal(w.nextRound(), 1);
  w.step(1, a[5], a[6], a[3], a[7], 0, 0, a[4], 0);
  const s = read();
  for (const [field, ref] of [
    [0, 1],
    [18, 2],
    [2, 8],
    [3, 9],
    [5, 10],
    [17, 12],
    [19, 13],
    [14, 14],
    [40, 15],
    [1, 16],
    [6, 22],
    [7, 23],
    [24, 24],
    [25, 25],
    [26, 26],
  ]) {
    assert.equal(
      s[field],
      a[ref],
      "sample " + a[0] + " column " + ref + " got " + s[field] + " expected " + a[ref],
    );
  }
  assert.equal(Math.round(100000 * s[8]), a[11]);
  if (a[0] % 50 === 0) w.frame(0, a[0] / 1000, 16 / 9);
}
assert.equal(read()[1], 3);
console.log(tape.length, "samples, victory, parries / dodges / armor breaks", ...read().slice(24, 27));
w.start(0, 1);
while (read()[11] < 1) w.step(1, 0, 0, 2, 0, 1, 1, 0, 0);
w.step(read()[11] - 65, 0, 0, 2, 0, 1, 1, 0, 0);
w.step(100, 0, 0, 2, 17, 1, 1, 0, 0);
assert.equal(read()[27], 1);
console.log(message());
w.start(0, 0);
w.step(15000, 0, 0, 2, 0, 1, 1, 0, 0);
assert.equal(read()[1], 2);
console.log("Loss verified.");
