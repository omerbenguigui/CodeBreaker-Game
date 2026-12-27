import { host, key } from "./config.js";
export const hex = (s) =>
  Array.from(new TextEncoder().encode(s), (x) =>
    x.toString(16).padStart(2, "0"),
  ).join("");
export function decode(s) {
  if (!/^(?:[0-9a-f]{2})*$/.test(s)) throw Error("format");
  return new TextDecoder("utf8", { fatal: true }).decode(
    Uint8Array.from(s.match(/../g) || [], (x) => parseInt(x, 16)),
  );
}
export async function rpc(op, handle, proof, payload = "") {
  const ctrl = new AbortController(),
    timeout = setTimeout(() => ctrl.abort(), 15000);
  try {
    const res = await fetch("https://" + host + "/rest/v1/rpc/cb_account", {
      method: "POST",
      signal: ctrl.signal,
      headers: { apikey: key, "Content-Type": "application/json" },
      body: JSON.stringify({ op, handle, proof, payload }),
    });
    if (!res.ok) throw Error("network");
    return await res.json();
  } finally {
    clearTimeout(timeout);
  }
}
export function serialize(g, score) {
  if (!g) return "";
  const { limit, hints, time, size, tries, secret, rows } = g;
  let s = [
    "V2 " + limit,
    hints + " " + time,
    size + " " + tries,
    [...secret].join(" "),
  ];
  if (rows.length) {
    const last = rows.at(-1);
    s.push(
      [...last].join(" "),
      score(secret, last).join(" "),
      ...rows.slice(0, -1),
    );
  }
  return s.join("\n") + "\n";
}
export function parse(s, score) {
  if (!s) return null;
  const lines = s
    .trim()
    .split(/\r?\n/)
    .map((l) => l.trim());
  if (lines.some((l) => !/^(V2 )?\d+( +\d+)*$/.test(l))) throw Error("format");
  const pair = () => {
    const a = lines.shift().split(/ +/).map(Number);
    if (a.length !== 2 || a.some((n) => n > 2147483647)) throw Error("format");
    return a;
  };
  const [v, limit] = lines.shift().split(" "),
    [hints, time] = pair(),
    [size, tries] = pair(),
    secret = lines.shift().replaceAll(" ", "");
  const valid = (x) =>
    x.length === size && new Set(x).size === size && /^\d+$/.test(x);
  if (
    v !== "V2" ||
    !["0", "10"].includes(limit) ||
    size < 3 ||
    size > 6 ||
    !valid(secret) ||
    hints >= size ||
    (+limit && tries >= 10) ||
    tries > 2147483637
  )
    throw Error("format");
  if (tries) {
    const last = lines.shift().replaceAll(" ", "");
    if (!valid(last) || pair().join() != score(secret, last).join())
      throw Error("format");
    lines.push(last);
  }
  if (
    lines.length > Math.min(10, tries) ||
    lines.some((x) => !valid(x) || x === secret)
  )
    throw Error("format");
  return { limit: +limit, hints, time, size, tries, secret, rows: lines };
}
