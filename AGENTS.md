# Friheim Server — agent guide

Friheim's game server: a fork of rAthena (branch `rustnarok`, set up for the
Rust client, PACKETVER 20220406, packet obfuscation off — see `RUSTNAROK.md`).
Friheim is a free, no-pay-to-win Ragnarok Online Renewal server family
(Pure 1–5x, Swift 6–20x, Storm 50–100x; first server: Midgard Pure, close
to kRO). Database: MariaDB. There is **no server release download**:
self-hosting is git + README, normally via the umbrella repo's Compose setup.

## Boundaries

Belongs here: login/char/map/web server code (`src/login`, `src/char`,
`src/map`, `src/web`, `src/common`), game databases (`db/`), NPC scripts
(`npc/`), SQL schema (`sql-files/`), server config templates (`conf/`,
especially `conf/import-tmpl/`), and Friheim's authoritative modules.

Does not belong here:

- Client/UI/plugin code → `friheim-client`, `friheim-ui-sdk`,
  `friheim-market-ui`. The client emits intents; this server decides.
- Launcher/patching/downloads → `friheim-launcher`.
- Translation text/data → `friheim-translation`; Friheim assets/templates →
  `friheim-assets`; GRF/SPR/ACT tooling → `friheim-tools`.
- Orchestration (Compose, server image, version lock, design) → umbrella
  repo `admorelli/friheim`. `versions.lock.json` there pins this repo's
  commit and PACKETVER; a server change is only "in Friheim" once pinned.
- Official game data, real credentials, production config: never committed.
  `conf/import/` is local; only `conf/import-tmpl/` templates are tracked.
  Upstream default accounts/passwords must be changed beyond local testing.

## Layered architecture (mapped to this codebase)

Presentation → BLL → DML, dependencies only downward, no skipping, no cycles.
In a headless authoritative server the layers are:

- **Presentation / protocol edge** — packet parsing and sending
  (`src/map/clif.*`, login/char equivalents), NPC script dialogue output,
  web endpoints. This layer translates bytes ↔ typed requests/results; it
  contains **no game rules**. Never trust client-supplied amounts, ids or
  state: validate at the BLL boundary.
- **BLL / authoritative game logic** — battle, items, economy, Auction
  House, teleporter unlocks, credits, anti-abuse: the domain rules and
  decisions. This layer is the single authority for items, zeny, fees,
  escrow, limits and trade outcomes. Client/plugin intents are requests,
  never facts.
- **DML / persistence and data** — SQL access (`src/common/database.*`,
  `sql-files/`), YAML databases (`db/`), config loading (`conf/`). No game
  rules and no packet/UI concerns here; BLL asks DML to load/store, DML does
  not decide.

Support tooling (`src/tool`, scripts, codegen) stays separate and reusable,
uncoupled from the protocol edge. New Friheim features land as BLL modules
with a thin protocol edge and DML behind them — not as logic smeared across
packet handlers.

## Decided Friheim rules (server-enforced)

- No pay-to-win: cash-shop style credits are earned through gameplay,
  weighted by difficulty, with anti-abuse limits.
- Auction House replaces alt vending: one storefront per account, offline
  sales, buy orders, escrow/expiry/mail delivery (reuse the useful legacy
  rAthena auction base). Disable vending/autotrade only once it works.
- Teleporter is the stock rAthena Warper adapted for Friheim: towns,
  first field/dungeon map only and Eden Group HQ, priced in zeny. A
  destination opens when EITHER the character meets its base level OR
  the account has visited it. No guild castles/dungeons, instances or
  special-area shortcuts.
- UI plugins get no socket/credentials/raw state; every plugin intent is
  re-validated here as if the client were hostile — because it can be.
- Downloads/data are pinned by manifest + hash on the launcher side; this
  repo never ships official game data.

## Realm change workflow (Allan, 2026-12-25)

Classify every feature by the lowest realm tier it belongs to, then
implement it there first and merge it upward:

- **Base/shared features** (Pure + Swift + Storm): implement and test on
  **Pure first**, then merge the same change into Swift and Storm.
- **Mid/high features** (Swift + Storm, not Pure): implement and test on
  **Swift first**, then merge the same change into Storm. Do not add them
  to Pure.
- **High-only features** (Storm only): implement directly on **Storm**.
  Do not merge them down into Swift or Pure.

This applies to server content/NPCs, client, launcher, site/API and
shared configuration. A feature is not done when it only works on its
first realm if the rule above says it must merge upward. Do not
implement the same behaviour separately per realm or copy it by hand:
Friheim uses one shared codebase/binary per component, with realm
selection through deployment/profile configuration and explicit feature
gates for mid/high or high-only behaviour.

Realm-only exceptions stay in profile/deployment configuration: exact
EXP/drop/card rates, `multi_level_up: yes` on Swift/Storm only, realm
name, ports, database/secrets, and launch gating (Swift with demand,
Storm only with PvP/WoE ready). Characters/economy remain isolated.

Branch/merge rules:

- The canonical shared/Pure line is the component main branch
  (`rustnarok` for friheim-server). Swift/Storm profile branches, when
  they exist, contain only profile/deployment deltas and merge from the
  canonical line; they are never a second implementation of shared code.
- Merge upward only: Pure -> Swift -> Storm for base features, and
  Swift -> Storm for mid/high features. High-only work stays on the
  Storm profile/gate and is never merged down.
- When merging, preserve `conf/import/profiles/swift-battle_conf.txt` and
  `storm-battle_conf.txt`; resolve conflicts in favour of the shared
  change plus the documented realm exceptions, never by dropping a
  profile. Verify the profile diff contains only intended exception keys.
- Deploy/smoke-test in merge order (Pure -> Swift -> Storm, or Swift ->
  Storm for mid/high) and check shared NPCs (including Eden/warper
  destinations), feature gates, rates and realm isolation before calling
  the change complete.

## YAGNI over upstream rAthena

- This is a fork: keep the diff against upstream rAthena (and the
  `rustnarok` branch setup) minimal, justified and easy to rebase. Prefer
  `conf/import-tmpl` config, `db/` data, NPC scripts and Friheim-owned
  modules (`src/custom`, clearly named new files) over editing core upstream
  files; when a core edit is unavoidable, keep it small and isolated.
- No speculative abstractions or refactors of upstream code "while you're
  there". Protocol facts come from the 20220406 client/rAthena sources;
  after packet-touching merges, the client regenerates its packet-length
  table from these sources — coordinate that change.
- Reuse Friheim modules instead of duplicating rules between login/char/map;
  shared logic goes in `src/common` or a Friheim module, once.

## Code practice

- Match surrounding C++ style; small readable functions; check return values
  (SQL, file, packet) — no silent failures, no unchecked casts of
  client-controlled values.
- Tests where the codebase supports them, concentrated on BLL/DML seams
  (economy, escrow, unlocks, persistence); at minimum, a local boot + login
  smoke test for behaviour changes.
- Small focused commits; no secrets or game data in git.

## Verification

Normal path is the umbrella Compose stack (MariaDB + this server), bound to
localhost for testing:

```bash
# in the umbrella checkout (admorelli/friheim)
docker compose up --build -d   # or podman compose
docker compose ps              # db healthy, server up
docker compose logs -f server  # login 6900, char 6121, map 5121, web 8888
```

Keep ports on `127.0.0.1` locally; never expose a test server with default
credentials. Direct build (see `RUSTNAROK.md`): `./configure && make server`,
then `./athena-start start`. Verify the pinned commit in the umbrella
`versions.lock.json` matches what you tested, and update the lock there when
a change is meant to ship. Keep `TODO.md`/project `PROGRESS.md` current; on
long tasks report status roughly every 5 minutes. Do not push unless
explicitly asked.

## Future work: shared AI harness (APM) — not yet

Planned, not implemented: a shared AI-agent harness for all Friheim repos
via APM (Microsoft Agent Package Manager), proposed repo
`admorelli/friheim-harness` (`.apm/{skills,instructions,agents,prompts,hooks}/`,
`apm.yml` + `apm.lock.yaml` per repo, `apm install --frozen`). Until then
this `AGENTS.md` is the source of truth; do not create that repo or install
APM unless explicitly asked. Tracked in the umbrella `TODO.md`.
