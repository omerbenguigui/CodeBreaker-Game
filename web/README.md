# Code Breaker on mobile and desktop

[Play in English](https://omer-benguigui.impressiveoak17.chatgpt.site/play/index.html) · [עברית](https://omer-benguigui.impressiveoak17.chatgpt.site/play/index.html?lang=he)

Serve this directory with `python -m http.server 8000 --bind 127.0.0.1` and open http://127.0.0.1:8000/play/index.html. The portfolio supplies the parent link. Deploy the play folder at /play on HTTPS. Run `node web/test.mjs` from the repository root to test the engine and save format. Rebuild with Zig 0.13 using `sh web/build.sh`. This compiles game.c and the numeric bridge in engine.c. Browser randomness for solo codes comes from Web Crypto. Only the Supabase publishable key belongs in config.js.

## Moving between devices

1. Finish a move in Classic or Challenge and wait for Cloud saved. In the desktop app pause with q and exit after a successful save.
2. Log in with the same online username and password. Select Resume or check History and High scores. The newest login ends the previous session. When switching back, sign in again.
3. Each move writes the desktop V2 save plus the original history and any new results. A revision and session check protects against stale writes. If a write is unconfirmed, retry before leaving. Discarding an unconfirmed move can lose it. The server stores one solo game per account.

Browser sessions use memory only. Refreshing requires signing in again. Guest data stays in browser storage. Local Player files, device-wide Windows rankings, theme and audio preferences are device-specific. Personal rankings and achievements are derived from the shared results. Two-player and computer rounds are unranked. See [service limits](../server/README.md).
