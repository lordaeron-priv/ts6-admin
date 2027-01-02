# TS6-Admin

A native desktop admin client for **TeamSpeak 6** servers — the
YaTQA-style toolbox that TS6 does not ship. Written in C++/Qt6 for
Windows and Linux, built purely on the **documented ServerQuery
interfaces** (SSH :10022 and WebQuery HTTP :10080; TS6 also offers
HTTPS :10443, which this client does not use yet). No plugin, no
client patching, no server modification.

Not affiliated with TeamSpeak Systems GmbH. TeamSpeak is a trademark
of TeamSpeak Systems GmbH.

## Features

- **Dual transport**: SSH query (live events, file transfer, batch
  commands) + WebQuery (stateless HTTP). The app picks the right
  transport per operation — and works around verified beta15.1 quirks
  (JSON request bodies are broken server-side → parameters are sent
  URL-encoded; multi-object batches → SSH only)
- **Channel tree**: full CRUD, drag & drop move/reorder, context
  menus, details grid — keeps your selection across live tree rebuilds
- **Client actions**: move / kick / ban / poke / message, effective
  permission view per client
- **Permission editor**: all 5 levels (server group, channel group,
  client, channel-client, channel), **510 permissions** with filter,
  grouped by prefix, value+skip+negated flags, permission compare
  dialog
- **Groups manager**: server + channel groups with shuttle UI
  (members ↔ all clients), templates, copy/rename/delete
- **Bans & tokens**: ban list with filters, add/delete, privilege
  keys (create/revoke)
- **Server settings**: grouped editor for ~50 virtual-server
  properties (appearance, security, anti-flood, file limits, logging);
  Apply sends only diffs via `serveredit`
- **Maintenance**: virtual-server lifecycle (create/start/stop/delete),
  snapshot create/deploy — **imports TS3/YaTQA snapshots natively** —
  instance log viewer
- **Files**: channel file browser (upload, download, mkdir, rename,
  delete) — SSH only, like the protocol demands
- **Stats**: host/instance tiles — uptime, servers, clients, channels,
  traffic counters
- **User DB**: `clientdblist` search, details, edit, delete
- **Misc**: complaints, offline messages, API keys, temp passwords
- **Query console**: all 148 commands with usage/params/permissions
  from the bundled `serverquerydocs` — no need to remember syntax
- **Help system**: built-in command reference + localized
  "Overview & Usage" guide
- **i18n**: English, German, French — auto-detects the system language
  on first start (English fallback), switchable in the menu
  (auto-restart)
- **Credential safety**: passwords stored via Windows DPAPI /
  Linux & macOS keyring CLI — never plaintext

## Screenshots

| | |
|---|---|
| ![Statistics](docs/screenshots/statistics.png) | ![Permissions](docs/screenshots/permissions.png) |
| ![Groups](docs/screenshots/groups.png) | ![Bans & tokens](docs/screenshots/bans-tokens.png) |
| ![User DB](docs/screenshots/userdb.png) | ![Files](docs/screenshots/files.png) |

## Requirements

- TeamSpeak 6 server (verified against `6.0.0-beta15.1`)
- Query interfaces enabled on the server — they are **off by default**
  in TS6:
  - `--query-ssh-enable=1` (SSH :10022 — needed for live events,
    files, batch ops)
  - `--query-http-enable=1` (WebQuery :10080). TS6 also supports
    `--query-https-enable=1` (:10443), but this client currently uses
    HTTP WebQuery only; prefer SSH for remote administration or keep
    HTTP restricted to localhost/trusted networks.
- Query credentials: `serveradmin` password or a `querylogin` account /
  `x-api-key`; the app's host must be covered by
  `query_ip_allowlist.txt` if you use flood protection

## Download

See [Releases](https://github.com/lordaeron-priv/ts6-admin/releases):

- **Windows**: `ts6admin_setup_<ver>.exe` — Inno Setup installer
  (bundles Qt runtime + VC++ redistributable, per-user or all-users)
- **Linux**: `TS6-Admin-<ver>-x86_64.AppImage` — chmod +x and run.
  Linux builds are maintained in the `linux` branch; earlier
  CI-built AppImages stay attached to their releases.

## Build from source

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release   # needs Qt 6.8+ (Widgets, LinguistTools)
cmake --build build -j
```

Windows: `build.bat` drives the full pipeline (configure → build →
windeployqt → Inno Setup installer). Linux builds (AppImage) live in
the `linux` branch.

## Docs for TS6 tool builders

- [Spec-Query.md](Spec-Query.md) — the TS6 ServerQuery interface:
  transports, contracts, **148-command inventory**, TS3→TS6 deltas
- [Spec-Features.md](Spec-Features.md) — YaTQA→TS6 feature mapping,
  incl. the **live-verified beta15.1 quirks** you will hit
- `resources/serverquerydocs/` — per-command help texts (148 files),
  verbatim `help` output of a TS6 server, © TeamSpeak Systems GmbH —
  bundled as reference for the console's command registry

These are the findings we verified against a real beta15.1 server —
including the broken JSON request bodies and the dead multi-object
syntax on WebQuery, which the official docs don't mention.

## License

GPL-3.0 — see [LICENSE](LICENSE).

Built with Qt 6 (LGPL-3.0, dynamically linked) —
<https://www.qt.io/licensing>. `resources/serverquerydocs/` is
verbatim ServerQuery `help` output, © TeamSpeak Systems GmbH.
