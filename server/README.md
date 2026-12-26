# Account service

The official build uses the CodeBreaker Supabase project over HTTPS. Local Player keeps existing files and never sends them to a server. Online usernames are separate from local player names. A local name does not reserve a global username.

## Deployment for an independent fork

1. Use a dedicated Supabase project with the Data API enabled. Run accounts.sql once in the SQL editor. The private schema must stay outside exposed schemas.
2. In cloud_config.h define CB_HOST as a quoted hostname such as "PROJECT_REF.supabase.co" and CB_KEY as the quoted **publishable** key. Never include administrative credentials. Rebuild for all devices using the same project.
3. Test registration, duplicate names, sign-in, resume and sign-out against the deployed endpoint before distribution. Set up service limits and monitoring for public registration. Do not log request bodies. Passwords and session tokens require HTTPS.

## Behavior and limits

Usernames use ASCII letters, digits, spaces, dots, underscores and hyphens. Uniqueness ignores case. Use a game-only password of 8–72 bytes. The server stores salted bcrypt hashes. The latest login invalidates earlier sessions. Tokens expire after 24 hours. Sign in again after expiry. There is no password recovery.

The client sends a complete solo save and results snapshot after each change. A revision check rejects stale updates. One account has one active session and about 256 KiB of combined storage. Unsynced moves may be lost on exit or a network interruption. The service is for casual play. Scores are client-reported.

## Local integration test

With Node.js, a C compiler and libcurl headers, install @electric-sql/pglite@0.6.4 in an isolated test directory and copy tests/cloud.mjs there. Run that copy with the repository root as the working directory. The test creates a temporary database, adapts the RPC to a loopback HTTP endpoint, and runs two separate game clients. It does not test hosted TLS or Supabase gateway configuration.
