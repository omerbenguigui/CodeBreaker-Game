import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { parse, serialize, hex, decode } from "./play/protocol.js";
const bytes = readFileSync(new URL("./play/engine.wasm", import.meta.url));
const { instance } = await WebAssembly.instantiate(bytes, {
  wasi_snapshot_preview1: { random_get: () => 52 },
});
const e = instance.exports;
const score = (a, b) => {
  const n = e.score(+a, +b, a.length);
  return [Math.floor(n / 10), n % 10];
};
assert.deepEqual(score("012", "021"), [1, 2]);
for (const [i, count] of [720, 5040, 30240, 151200].entries()) {
  const secret = "012345".slice(0, 3 + i);
  assert.equal(e.start(secret.length), count);
  for (let j = 0; j < 30; j++) {
    const guess = String(e.pick()).padStart(secret.length, "0");
    assert.equal(e.reduce(6, 6), 0);
    if (secret === guess) break;
    assert.ok(e.reduce(...score(secret, guess)) > 0);
    assert.ok(j < 29);
  }
  const g = {
    limit: 10,
    hints: 1,
    size: secret.length,
    tries: 2,
    time: 45,
    secret,
    rows: [secret.slice(1) + "0", [...secret].reverse().join("")],
  };
  const file = serialize(g, score);
  assert.deepEqual(parse(decode(hex(file)), score), g);
  assert.deepEqual(parse(file.replaceAll("\n", "\r\n"), score), g);
  assert.throws(() => parse(file.replace("V2 10", "V2 5"), score));
}
assert.throws(() => parse("V2 0\n0 1\n3 0\n0 0 1\n", score));
console.log(
  "Passed: C solver, invalid feedback, leading zero, cloud saves and invalid data",
);
