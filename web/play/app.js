import { hex, decode, rpc, parse, serialize } from "./protocol.js";
const $ = (id) => document.getElementById(id),
  view = $("view");
let engine,
  he = new URLSearchParams(location.search).get("lang") === "he",
  audio,
  sound = localStorage.cbSound === "1",
  light = localStorage.cbLight === "1",
  account = null,
  save = null,
  log = "",
  screen = "welcome",
  busy = false,
  failed = false,
  mode = 0,
  size = 4,
  input = "",
  game = null,
  secret = "",
  startTime = 0,
  remaining,
  guess,
  turn,
  won,
  register = false,
  page = 0;
const t = (en, il) => (he ? il : en);
const score = (a, b) => {
  const n = engine.score(+a, +b, a.length);
  return [Math.floor(n / 10), n % 10];
};
const button = (id, text, primary = false, disabled = false) =>
  '<button type="button" data-do="' +
  id +
  '" class="' +
  (primary ? "primary" : "") +
  '" ' +
  (disabled ? "disabled" : "") +
  ">" +
  text +
  "</button>";
const row = (...items) => '<div class="row">' + items.join("") + "</div>";
const panel = (s) => '<div class="panel">' + s + "</div>";
const title = (s) => "<h2>" + s + "</h2>";
const slots = (s, hero = false) =>
  '<div class="slots ' +
  (hero ? "hero" : "") +
  '">' +
  [...s].map((x) => "<span>" + x + "</span>").join("") +
  "</div>";
const level = (n) =>
  (he
    ? ["קל", "בינוני", "קשה", "מומחה"]
    : ["Easy", "Medium", "Hard", "Expert"])[n - 3];
const label = (m) =>
  (he
    ? ["רגיל", "אתגר", "שני שחקנים", "המחשב מנחש"]
    : ["Classic", "Challenge", "Two players", "Computer guesses"])[m];
const back = () => button("menu", t("Back to menu", "חזרה לתפריט"));
const time = (n) => Math.floor(n / 60) + ":" + String(n % 60).padStart(2, "0");
const rules = () =>
  "<p>" +
  t(
    "Use unique digits. Zero can come first.",
    "כל ספרה מופיעה פעם אחת. אפשר להתחיל באפס.",
  ) +
  '</p><small><b class="hit">● ' +
  t("Right place", "במקום הנכון") +
  '</b> · <b class="near">○ ' +
  t("Wrong place", "במקום אחר") +
  "</b></small>";
function beep(freq = 440) {
  if (!sound) return;
  try {
    audio ??= new AudioContext();
    audio.resume();
    const o = audio.createOscillator(),
      g = audio.createGain();
    o.frequency.value = freq;
    g.gain.setValueAtTime(0.05, audio.currentTime);
    g.gain.exponentialRampToValueAtTime(0.001, audio.currentTime + 0.18);
    o.connect(g).connect(audio.destination);
    o.start();
    o.stop(audio.currentTime + 0.2);
  } catch {}
}
function prefs() {
  document.documentElement.dir = he ? "rtl" : "ltr";
  document.documentElement.lang = he ? "he" : "en";
  document.documentElement.classList.toggle("light", light);
  $("lang").textContent = he ? "English" : "עברית";
  $("theme").textContent = light ? "☾" : "☀";
  $("theme").ariaLabel = t("Theme", "ערכת צבעים");
  $("sound").textContent = sound ? "♫ ✓" : "♫ ×";
  $("sound").ariaLabel = t("Sound", "צלילים");
  $("home").textContent = t("← Portfolio", "תיק עבודות →");
  $("home").href = he ? "../he.html" : "../index.html";
}
$("theme").onclick = () => {
  light = !light;
  localStorage.cbLight = +light;
  prefs();
};
$("sound").onclick = () => {
  sound = !sound;
  localStorage.cbSound = +sound;
  prefs();
  beep();
};
$("lang").onclick = () => {
  if (!busy) {
    he = !he;
    history.replaceState(null, "", "?lang=" + (he ? "he" : "en"));
    render();
  }
};
function error(s) {
  $("error").textContent = s;
}
function status() {
  $("status").textContent = busy
    ? t("Connecting…", "מתחבר…")
    : failed
      ? t("Unsynced", "טרם נשמר")
      : account
        ? account.name + " · " + t("Cloud saved", "נשמר בענן")
        : screen === "welcome" || screen === "auth"
          ? ""
          : t("Guest · this browser", "אורח · בדפדפן הזה");
}
function lock(b) {
  busy = b;
  view.inert = b;
  status();
}
function enter(snapshot, journal, user) {
  const parsed = parse(snapshot, score);
  if (journal && !/^[\d \r\n]+$/.test(journal)) throw Error("format");
  save = parsed;
  log = journal;
  account = user;
  failed = false;
  game = null;
  go("menu");
}
async function login(form) {
  const name = form.handle.value.trim(),
    pass = hex(form.password.value);
  if (
    !/^[A-Za-z0-9_. -]{1,49}$/.test(name) ||
    pass.length < 16 ||
    pass.length > 144
  )
    return error(
      t(
        "Check the name and password length.",
        "בדקו את שם המשתמש ואורך הסיסמה.",
      ),
    );
  if (register && form.password.value !== form.confirmation.value)
    return error(t("Passwords differ", "הסיסמאות שונות"));
  lock(true);
  try {
    const r = await rpc(register ? "register" : "login", name, pass);
    const match = /^([a-f0-9]{64}):(\d+):([a-f0-9]*)\|([a-f0-9]*)$/.exec(r);
    if (!match)
      return error(
        r === "taken"
          ? t("Username already taken", "שם המשתמש כבר תפוס")
          : r === "limited"
            ? t("Try in one minute", "נסו שוב בעוד דקה")
            : t(
                "Check your credentials and wait two seconds.",
                "בדקו את פרטי הכניסה והמתינו שתי שניות.",
              ),
      );
    enter(decode(match[3]), decode(match[4]), {
      name,
      token: match[1],
      rev: match[2],
    });
  } catch (e) {
    error(
      e.message === "format"
        ? t(
            "Unreadable save. No changes made.",
            "השמירה אינה קריאה. לא בוצע שינוי.",
          )
        : t(
            "Could not connect. Check your network.",
            "אין חיבור לשירות. בדקו את הרשת.",
          ),
    );
  } finally {
    lock(false);
  }
}
async function persist() {
  lock(true);
  try {
    const s = serialize(save, score);
    if (account) {
      const data = hex(s) + "|" + hex(log);
      if (data.length >= 524284) throw Error("full");
      const rev = await rpc(
        "sync",
        account.name,
        account.token,
        account.rev + ":" + data,
      );
      if (!/^\d+$/.test(rev)) throw Error("stale");
      account.rev = rev;
    } else localStorage.cbGuest = JSON.stringify([s, log]);
    failed = false;
  } catch {
    failed = true;
  } finally {
    lock(false);
    render();
  }
}
function results() {
  return log
    .trim()
    .split(/\r?\n/)
    .filter(Boolean)
    .map((l) => {
      const [n, a, h, c, w, d, s] = l.trim().split(/ +/);
      return { n: +n, a: +a, h: +h, c: +c, w: +w, d, s, points: +a + 2 * h };
    });
}
function records() {
  const all = results(),
    wins = all.filter((r) => r.w);
  let current = 0,
    best = 0;
  for (const r of all)
    if (r.c) {
      current = r.w ? current + 1 : 0;
      best = Math.max(best, current);
    }
  const awards = [
    wins.length && t("First crack", "פיצוח ראשון"),
    wins.some((r) => !r.h) && t("No hints needed", "ללא רמזים"),
    wins.some((r) => r.c) && t("Under pressure", "ניצחון באתגר"),
    wins.some((r) => r.n === 6) && t("Expert decoder", "מומחה בפיצוח"),
    wins.some((r) => r.n === 5) && t("Five-digit master", "אלוף בחמש ספרות"),
  ].filter(Boolean);
  const line = (r) =>
    '<div class="line"><b>' +
    level(r.n) +
    " · " +
    label(+!!r.c) +
    "</b><code>" +
    (r.s || "—") +
    "</code><small>" +
    (r.w ? "✓ " + r.points : "×") +
    " · " +
    r.a +
    " " +
    t("tries", "ניסיונות") +
    " · " +
    r.h +
    " " +
    t("hints", "רמזים") +
    " · " +
    (r.d ? time(+r.d) : "—") +
    "</small></div>";
  const list =
    screen === "history"
      ? all.reverse()
      : [3, 4, 5, 6].flatMap((n) =>
          wins
            .filter((r) => r.n === n)
            .sort((a, b) => a.points - b.points)
            .slice(0, 5),
        );
  return (
    title(
      screen === "history"
        ? t("Match history", "היסטוריית משחקים")
        : t("Personal top 5 per level", "חמש התוצאות הטובות בכל רמה"),
    ) +
    panel(
      t("Wins", "ניצחונות") +
        " " +
        wins.length +
        " / " +
        all.length +
        "<br>" +
        t("Challenge streak · now / best", "רצף באתגר · נוכחי / שיא") +
        " " +
        current +
        " / " +
        best +
        (wins.length
          ? "<br>" +
            t("Average guesses per win", "ממוצע ניסיונות לניצחון") +
            " · " +
            (wins.reduce((a, r) => a + r.a, 0) / wins.length).toFixed(2)
          : ""),
    ) +
    (screen === "records" && awards.length
      ? '<small class="near">★ ' + awards.join(" · ") + "</small>"
      : "") +
    "<small>" +
    t(
      "Score = guesses + 2 per hint. Lower wins.",
      "ניקוד = ניסיונות + 2 לכל רמז. פחות זה טוב יותר.",
    ) +
    "</small>" +
    list
      .slice(page * 10, page * 10 + 10)
      .map(line)
      .join("") +
    row(
      page ? button("prev", t("Previous", "הקודם")) : "",
      list.length > (page + 1) * 10 ? button("next", t("Next", "הבא")) : "",
    ) +
    back()
  );
}
function pad() {
  const ready = input.length === size;
  return (
    slots(
      (screen === "secret" ? "•".repeat(input.length) : input).padEnd(
        size,
        "·",
      ),
    ) +
    '<div class="keys">' +
    [..."1234567890"]
      .map((d) => button(d, d, false, ready || input.includes(d)))
      .join("") +
    "</div>" +
    row(
      button("erase", "⌫"),
      button(
        "submit",
        screen === "secret" ? t("Lock code", "נעילת קוד") : t("Guess", "ניחוש"),
        true,
        !ready,
      ),
    )
  );
}
function content() {
  switch (screen) {
    case "welcome":
      return (
        slots("7?42", true) +
        "<h1>" +
        t("Crack the code", "פצחו את הקוד") +
        "</h1>" +
        rules() +
        button("guest", t("Play as guest", "משחק כאורח"), true) +
        row(
          button("login", t("Log in", "כניסה לחשבון")),
          button("register", t("Create account", "יצירת חשבון")),
        ) +
        "<small>" +
        t(
          "Sign in with your PC account to resume. Guest games stay here.",
          "היכנסו לחשבון מהמחשב כדי להמשיך. משחקי אורח נשארים כאן.",
        ) +
        "</small>"
      );
    case "auth": {
      const text = register
        ? t("Create account", "יצירת חשבון")
        : t("Log in", "כניסה לחשבון");
      return (
        title(text) +
        '<form><input name="handle" dir="ltr" required maxlength="49" autocomplete="username" placeholder="' +
        t("Username", "שם משתמש") +
        '"><input required name="password" type="password" autocomplete="' +
        (register ? "new" : "current") +
        '-password" placeholder="' +
        t("Password", "סיסמה") +
        '">' +
        (register
          ? '<input required type="password" name="confirmation" autocomplete="new-password" placeholder="' +
            t("Confirm password", "אימות סיסמה") +
            '">'
          : "") +
        "<small>" +
        t(
          "A–Z, digits, spaces, . _ - · Password 8–72 bytes. Use a game-only password. No password recovery. Signing in ends the previous session.",
          "שם באנגלית, ספרות, רווחים או . _ - וסיסמה ייחודית למשחק באורך 8–72 בתים. אין שחזור סיסמה. הכניסה מנתקת מכשיר קודם.",
        ) +
        '</small><button class="primary">' +
        text +
        "</button></form>" +
        button("exit", t("Back", "חזרה"))
      );
    }
    case "menu":
      return (
        title(t("Choose a game", "בחירת משחק")) +
        (save
          ? button(
              "resume",
              t("Resume", "המשך") +
                " · " +
                label(+!!save.limit) +
                " · " +
                level(save.size) +
                " · " +
                save.tries,
              true,
            )
          : "") +
        button("m0", label(0), !save) +
        button("m1", label(1) + " · " + t("10 guesses", "10 ניחושים")) +
        row(button("m2", label(2)), button("m3", label(3))) +
        row(
          button("records", t("High scores", "שיאים")),
          button("history", t("History", "היסטוריה")),
        ) +
        button(
          "exit",
          account
            ? t("Sign out / switch user", "התנתקות / החלפת משתמש")
            : t("Switch user", "החלפת משתמש"),
        )
      );
    case "levels":
      return (
        title(label(mode)) +
        "<p>" +
        t("Choose the number of unique digits", "בחרו את מספר הספרות השונות") +
        "</p>" +
        [3, 4, 5, 6]
          .map((n) => button("l" + n, level(n) + " · " + n))
          .join("") +
        (mode >= 2
          ? "<small>" +
            t("Unranked · no autosave", "ללא דירוג ושמירה") +
            "</small>"
          : "") +
        back()
      );
    case "secret":
      return (
        title(t("Player 1 · set a secret", "שחקן 1 · בחרו קוד סודי")) +
        rules() +
        pad() +
        back()
      );
    case "pass":
      return (
        title(t("Pass to player 2", "העבירו לשחקן 2")) +
        button("begin", t("Ready", "מוכנים"), true) +
        back()
      );
    case "play": {
      const g = game;
      return (
        title(
          label(mode) +
            " · " +
            level(size) +
            " · " +
            g.tries +
            (g.limit ? " / 10" : ""),
        ) +
        rules() +
        (g.hints
          ? "<b>" +
            t("Starts with", "מתחיל ב־") +
            " " +
            g.secret.slice(0, g.hints) +
            "</b>"
          : "") +
        pad() +
        row(
          mode < 2
            ? button("hint", t("Hint +2", "רמז +2"), false, g.hints >= size - 1)
            : "",
          back(),
        ) +
        '<div class="list">' +
        g.rows
          .slice()
          .reverse()
          .map((x) => {
            const [a, b] = score(g.secret, x);
            return (
              '<div class="line" dir="ltr"><code>' +
              x +
              '</code><b class="hit">● ' +
              a +
              '</b><b class="near">○ ' +
              b +
              "</b></div>"
            );
          })
          .join("") +
        "</div>"
      );
    }
    case "solver": {
      const select = (id) =>
        '<select id="' +
        id +
        '">' +
        Array.from(
          { length: size + 1 },
          (_, i) => "<option>" + i + "</option>",
        ).join("") +
        "</select>";
      return (
        title(label(3) + " · " + turn) +
        "<p>" +
        t(
          "Think of a secret and rate my guess.",
          "חשבו על קוד סודי ודרגו את הניחוש שלי.",
        ) +
        "</p>" +
        rules() +
        slots(guess) +
        row(
          '<label class="hit">● ' +
            t("Right", "במקום") +
            select("hits") +
            "</label>",
          '<label class="near">○ ' +
            t("Misplaced", "מיקום שונה") +
            select("near") +
            "</label>",
        ) +
        button("rate", t("Confirm", "אישור"), true) +
        "<small>" +
        remaining +
        " " +
        t("possible codes", "קודים אפשריים") +
        "</small>" +
        back()
      );
    }
    case "end":
      return (
        title(
          won
            ? t("Code cracked!", "הקוד פוצח!")
            : t("Out of guesses", "נגמרו הניחושים"),
        ) +
        slots(secret, true) +
        panel(
          t("Guesses", "ניסיונות") +
            " " +
            turn +
            (mode < 2
              ? " · " +
                t("Score", "ניקוד") +
                " " +
                (turn + 2 * game.hints) +
                " · " +
                time(game.time)
              : ""),
        ) +
        button("again", t("Play again", "משחק נוסף"), true) +
        back()
      );
    default:
      return records();
  }
}
function render() {
  prefs();
  status();
  error("");
  view.innerHTML = failed
    ? panel(
        t(
          "Save not confirmed. Retry on this device. If you signed in elsewhere, sign in again to reload the cloud version.",
          "השמירה לא אושרה. נסו שוב כאן. אם התחברתם במכשיר אחר, היכנסו מחדש לטעינת גרסת הענן.",
        ) +
          button("retry", t("Retry", "ניסיון חוזר")) +
          button(
            "exit",
            t("Discard unsaved changes", "ויתור על שינויים שלא נשמרו"),
          ),
      )
    : content();
}
function go(next) {
  screen = next;
  input = "";
  page = 0;
  render();
}
function tick() {
  if (!startTime || !game) return;
  const n = Math.floor((Date.now() - startTime) / 1000);
  if (n > 0) {
    game.time = Math.min(2147483647, game.time + n);
    startTime += n * 1000;
  }
}
function begin(code) {
  game = {
    limit: mode === 1 ? 10 : 0,
    size,
    hints: 0,
    secret: code,
    rows: [],
    tries: 0,
    time: 0,
  };
  if (mode < 2) save = game;
  startTime = Date.now();
  go("play");
  if (mode < 2) return persist();
}
function pick() {
  guess = String(engine.pick()).padStart(size, "0");
  turn++;
  go("solver");
}
function start() {
  if (mode === 3) {
    remaining = engine.start(size);
    turn = 0;
    return pick();
  }
  if (mode === 2) return go("secret");
  if (
    save &&
    !confirm(t("Replace the saved solo round?", "להחליף את המשחק השמור?"))
  )
    return;
  const digits = [..."0123456789"];
  let code = "";
  while (code.length < size) {
    const x = crypto.getRandomValues(new Uint8Array(1))[0];
    if (x < 256 - (256 % digits.length))
      code += digits.splice(x % digits.length, 1)[0];
  }
  return begin(code);
}
async function act(id) {
  if (busy) return;
  beep(315);
  error("");
  if (id === "exit") {
    if (
      failed &&
      !confirm(t("Discard unsaved changes?", "לוותר על השינויים שלא נשמרו?"))
    )
      return;
    if (account) rpc("logout", account.name, account.token).catch(() => {});
    account = save = game = null;
    secret = log = "";
    failed = false;
    return go("welcome");
  }
  if (id === "retry") return persist();
  if (failed) return;
  if (id === "guest") {
    try {
      const [s, l] = JSON.parse(localStorage.cbGuest || '["",""]');
      enter(s, l, null);
    } catch {
      error(t("Cannot open local save", "לא ניתן לפתוח את השמירה המקומית"));
    }
    return;
  }
  if (id === "login" || id === "register") {
    register = id === "register";
    return go("auth");
  }
  if (id === "menu") {
    const paused = screen === "play" && mode < 2;
    if (paused) tick();
    startTime = 0;
    go("menu");
    if (paused) return persist();
    return;
  }
  if (id === "history" || id === "records") return go(id);
  if (id === "next" || id === "prev") {
    page += id === "next" ? 1 : -1;
    return render();
  }
  if (id === "resume") {
    game = save;
    mode = +!!game.limit;
    size = game.size;
    startTime = Date.now();
    return go("play");
  }
  if (/^m\d$/.test(id)) {
    mode = +id[1];
    return go("levels");
  }
  if (/^l\d$/.test(id)) {
    size = +id[1];
    return start();
  }
  if (id === "again") return start();
  if (id === "begin") return begin(secret);
  if (id === "rate") {
    const hits = +$("hits").value,
      near = +$("near").value,
      n = engine.reduce(hits, near);
    if (!n)
      return error(
        t(
          "Inconsistent feedback. Correct it and try again.",
          "המשוב אינו אפשרי. תקנו ונסו שוב.",
        ),
      );
    remaining = n;
    if (hits === size) {
      won = true;
      secret = guess;
      beep(880);
      return go("end");
    }
    return pick();
  }
  if (id === "erase") {
    input = input.slice(0, -1);
    return render();
  }
  if (/^\d$/.test(id)) {
    if (!input.includes(id) && input.length < size) input += id;
    return render();
  }
  if (id === "hint" && game.hints < size - 1) {
    tick();
    game.hints++;
    return persist();
  }
  if (id === "submit" && input.length === size) {
    if (screen === "secret") {
      secret = input;
      return go("pass");
    }
    if (game.rows.includes(input)) {
      input = "";
      render();
      return error(
        t("Already tried. No turn lost.", "ניחוש חוזר. לא ירד ניסיון."),
      );
    }
    tick();
    game.tries++;
    game.rows = [...game.rows.slice(-9), input];
    won = input === game.secret;
    input = "";
    if (won || game.tries === game.limit) {
      turn = game.tries;
      secret = game.secret;
      startTime = 0;
      beep(won ? 880 : 160);
      if (mode < 2) {
        save = null;
        log +=
          (log && !log.endsWith("\n") ? "\n" : "") +
          [size, turn, game.hints, game.limit, +won, game.time, secret].join(
            " ",
          ) +
          "\n";
      }
      go("end");
    }
    if (mode < 2) return persist();
    render();
  }
}
view.onclick = (e) => {
  const b = e.target.closest("[data-do]");
  if (b) act(b.dataset.do);
};
view.onsubmit = (e) => {
  e.preventDefault();
  if (!busy) login(e.target);
};
document.onkeydown = (e) => {
  if (
    busy ||
    failed ||
    !["secret", "play"].includes(screen) ||
    e.metaKey ||
    e.ctrlKey ||
    e.altKey
  )
    return;
  if (e.key === "Enter" && e.target.tagName === "BUTTON") return;
  const k = /^\d$/.test(e.key)
    ? e.key
    : e.key === "Backspace"
      ? "erase"
      : e.key === "Enter"
        ? "submit"
        : "";
  if (k) {
    e.preventDefault();
    act(k);
  }
};
document.addEventListener("visibilitychange", () => {
  if (screen !== "play" || failed) return;
  if (document.hidden) {
    tick();
    startTime = 0;
  } else startTime = Date.now();
});
window.onbeforeunload = (e) => {
  if (busy || failed) {
    e.preventDefault();
    e.returnValue = "";
  }
};
try {
  const bytes = await (await fetch("engine.wasm")).arrayBuffer();
  const { instance } = await WebAssembly.instantiate(bytes, {
    wasi_snapshot_preview1: { random_get: () => 52 },
  });
  engine = instance.exports;
  if (engine.score(123, 132, 3) !== 12) throw Error();
  render();
} catch {
  view.textContent = t(
    "Unable to load the game. Refresh to retry.",
    "טעינת המשחק נכשלה. רעננו כדי לנסות שוב.",
  );
}
