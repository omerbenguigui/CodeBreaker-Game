# Code Breaker internals

## Module dependencies

```mermaid
flowchart TD
    Main["Source.c · menus and game sessions"] --> Core["game.c · rules and solver"]
    Main --> UI["console.c · color, motion and hidden input"]
    Main --> Data["storage.c · validation, recovery and scoring"]
    Main --> Cloud["accounts.c · sessions and sync"]
    Data --> Cloud
    Cloud -->|HTTPS| RPC["Supabase · cb_account"]
    RPC --> DB[("Private PostgreSQL tables")]
    Data --> Core
    Data --> Files[("Local saves, logs, settings and rankings")]
    UI --> Terminal["Windows or POSIX terminal"]
    Unit["tests/unit.c"] --> Core
    Integration["test_game.py"] --> Main
```

The executable uses C11. Python drives only the external tests. Each local player has a separate save slot and append-only match log. The menu reads the log before recording a result so an equal score does not earn a new record. A Challenge loss ends the streak. Classic rounds leave it alone.

## Solver

For a length d, the pool contains N = 10! / (10 − d)! sequences. Leading zeroes are preserved. The first guess uses consecutive digits because every opening has the same distribution under digit relabeling.

After each response, the solver keeps only candidates that give exactly those hit and near-hit counts. If none match, it asks for corrected feedback without changing the pool. Each consistent miss removes at least the guess itself.

For M remaining codes it tries P = min(M, 64) guesses against S = min(M, 1024) potential answers. Samples are evenly spaced in the remaining list. For each guess, a bucket of b answers has probability b/S under a uniform sample and leaves b sampled choices. The expected remaining sample size is the sum of b² divided by S. The solver chooses the smallest sum and stops evaluating a guess once it cannot beat the current best. This heuristic does not guarantee a minimum number of turns.

- Generating all codes takes O(N d) time for the fixed ten-digit alphabet and O(N d) storage. The static pool reserves 151,200 seven-byte entries even on Easy.
- Comparing a pair costs O(d²) because each unmatched digit can scan the secret.
- Filtering takes O(M d²) time in place. Selecting the next guess takes O(P S d²) time with a fixed 7 by 7 bucket table.
- At most N turns are needed for consistent answers. The benchmark in the README measures a sample, not a worst-case bound.

## Online accounts

The [account service](../server/README.md) uses a public client key. The database function checks credentials and returns an expiring session token. A revision check prevents stale sessions from overwriting newer progress. The account snapshot contains the current solo save and completed rounds. Leaderboards and display settings remain local.

## Local recovery boundaries

The game flushes each snapshot and requests a disk sync before replacing the primary file. It then writes a matching backup. A complete pending snapshot takes priority on restart. Partial V2 staging data goes to a .partial file. If the primary fails validation the game tries the backup before importing a legacy save. A finished solo round removes both save copies.

Use one process per working folder. The backup is on the same disk. Device failure, simultaneous writers and interrupted updates across the separate ranking, log and save files can still cause loss or inconsistent results.
