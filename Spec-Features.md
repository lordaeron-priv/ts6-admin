# Spec-Features — YaTQA feature scope → TS6 mapping

Status: 2026-12-27. Basis: official YaTQA feature list (yat.qa/features) +
**live verification against dev server beta15.1** (real requests, not just docs).

---

## 0. Verified beta15.1 findings (design-relevant!)

**These observations come from real requests against a running dev server:**

| Finding | Consequence for the tool |
|---|---|
| **POST with JSON body = broken** (`1538 invalid json`) — affects *all* parameterized commands, regardless of `{"k":"v"}`, `[{…}]`, with/without Content-Type header | Send parameters **URL-encoded in the query string** (GET or POST with params in URL both work). Deviates from `webquery.md` — probably a beta15 regression ("hardened parsing") |
| **Multi-object syntax does not work** on WebQuery: `k=a|b` → interpreted literally (2562), `k[]=a` → invalid path, `k=a&k=b` → only first value | **Batched ops (multi-select edit!) only via SSH** — YaTQA's killer features need the SSH transport, not just events |
| **Classic ftkey/TCP file transfer works** on Linux: `ftinitupload`/`ftinitdownload` return a key+port, upload/download content roundtrip succeeds, `ftdeletefile` works | File browser can use `ft*` despite TS6's future/internal S3 hints; re-verify on newer betas |
| `permissionlist` = **510 permissions** (TS3: ~130) | Permission editor needs grouping/search — 4× as many perms |
| `b_virtualserver_homebase_*` missing from `permissionlist` although `homebaseset` docs require it | Perm editor must not rely on `permissionlist` alone → plan `permfind`/`permidgetbyname` fallback; possibly report beta bug |
| `serverinfo` = 109 properties; `instanceinfo` = 15 keys (new: `serverinstance_max_homebases`, `guest_serverquery_group`; `permissions_version 26`, `database_version 67`) | Settings dialog: property list grows |
| `clientinfo` = 67 props, **new TS6 fields**: `client_integrations`, `client_public_key_raw`, `client_signed_badges`, `client_transport`, `client_is_streaming` | Extend client detail view |
| Query client: `client_type=1`, `client_platform=ServerQuery`, own `clid` (2) | Mark/filter query clients in lists |
| SSH banner still says "TS3" | Cosmetic legacy, ignore |

---

## 1. Mapping — YaTQA features → TS6

Legend: ✅ direct · 🔶 adapted/SSH-only/limited · ❌ not sensible on TS6

### 1.1 General tools (no server login needed)

| YaTQA feature | TS6 approach | Status |
|---|---|---|
| DNS resolver visualization | local (SRV/TS naming resolves differently on TS6?) | 🔶 own module |
| Blacklist check (IP) | TS3 service integration; TS6 counterpart unclear | ❌ for now |
| Planet-TeamSpeak user graph | external service, TS3-only | ❌ |
| Client cache browser (avatars/icons/chats) | TS3 client artifact; TS6 cache format foreign | ❌ for now |

### 1.2 Console (YaTQA's Swiss army knife)

| Feature | TS6 command/mechanism | Status |
|---|---|---|
| Free-text query + autocomplete | both transports; command DB from `serverquerydocs` (bundled locally — `help` is SSH-only!) | ✅ |
| Parameter help (better than official docs) | `serverquerydocs/*.txt` → build structured database; 148 cmds | ✅ |
| Parameter value selection (Ctrl+Space) | lookups: `serverlist/channellist/clientdblist/permissionlist` | ✅ |
| Result analysis (group datasets) | JSON body already structured (WebQuery) / parse `|`+`=` (SSH) | ✅ |
| Scripting (run command lists) | both transports | ✅ |
| **Event subscription in console** | `servernotifyregister` — **SSH only** | 🔶 SSH required |
| **Multi-object batches** (`\|`-lists) | WebQuery currently broken (§0) → **SSH** | 🔶 SSH required |

### 1.3 Instance features (serveradmin level)

| Feature | TS6 command | Status |
|---|---|---|
| Show instance stats | `instanceinfo`, `hostinfo` | ✅ |
| Edit instance settings | `instanceedit` | ✅ |
| License details | `instanceinfo` (license fields); `licensesignmessage` (real license only) | 🔶 |
| Show IP bindings | `bindinglist` (**TS6-new** — not queryable before) | ✅ |
| List virtual servers | `serverlist -all -uid` | ✅ |
| Local notes on servers | tool-side (config, not server) | ✅ |
| Server start/stop/create/delete/rename | `serverstart/stop/create/delete`, `serveredit virtualserver_name` | ✅ |
| Message all servers | `gm` | ✅ |
| "Become invisible" | TS3 bug feature, N/A | ❌ |

### 1.4 Elevated features (snapshots, permissions, files)

| Feature | TS6 command | Status |
|---|---|---|
| Create/deploy snapshots | `serversnapshotcreate/deploy` — **new: `password=` (encryption)**, deploy validates before stop (beta15.1) | ✅ |
| Snapshots incl. files | TS6 snapshot format + `ft*` SSH-only; whether snapshots include files remains unclear | 🔶 research |
| Copy server via snapshot | `servercreate` + `serversnapshotdeploy` | ✅ |
| Reset permissions to template | `permreset` | ✅ |
| **Channel file backups (incremental)** | `ftgetfilelist`/`ftinitdownload` — **SSH only**; classic transfer verified | 🔶 SSH |

### 1.5 Virtual-server features (daily-driver core)

| Feature | TS6 command | Status |
|---|---|---|
| Detailed server stats | `serverinfo` (109 props), `serverrequestconnectioninfo` | ✅ |
| Edit multiple servers at once | multi-session `use`/URL path per server | ✅ |
| Collapsible server/channel tree, always-on-top | UI feature | ✅ |
| **Move/kick/ban multiple users** | `clientmove/kick/ban` — multi broken on WebQuery → **SSH `clid=a\|b`** | 🔶 SSH |
| Create multiple channels (batch) | `channelcreate` per call (work through list) | ✅ |
| Channel as template | `channelinfo` → `channelcreate` with props | ✅ |
| Edit multiple channels at once | `channeledit` + batch → **SSH** | 🔶 SSH |
| Messages to users/channels | `sendtextmessage targetmode=`, `clientpoke` | ✅ |
| **Permissions of multiple users/channels at once** | `*addperm/delperm` — multi → **SSH** | 🔶 SSH |
| Move files between channels | `ftrenamefile` — **SSH only** | 🔶 SSH |
| Image preview without download | icons/avatars — `ft*` transfer is verified; UI/preview integration still open | 🔶 research |
| Upload/download folder structures | `ft*` — SSH only | 🔶 SSH |
| User by name into groups/perms | `clientdbfind` → `servergroupaddclient`/`clientaddperm` | ✅ |
| **Permission overview with realtime edit** | `permissionlist`(510!)/`permoverview`/`permfind`/`permlist` family/`permget` | ✅ core feature |
| Copy permissions between servers/instances | `servergroupcopy`, `channelgroupcopy` + tool-side export/import | ✅ |
| Permission comparison (clients/groups/power) | `permoverview` + `*permlist`; TS6: `permget`+`authenticationtoken` (signed proof) | ✅ |
| Find everyone with a given permission | `permfind` | ✅ |
| Edit multiple groups at once | `servergroup*`/`channelgroup*` + batch → **SSH** | 🔶 SSH |
| More comfortable client DB, more details | `clientdblist`(-homebaseonly), `clientdbinfo` | ✅ |
| Extended client DB search | `clientdbfind`, `customsearch` | ✅ |
| Show all users with group X in channel | `servergroupclientlist`, `channelgroupclientlist`, `setclientchannelgroup` lookup | ✅ |
| Load complete client DB | `clientdblist` (paging start/duration, `-count`) | ✅ |
| Show bans in client DB | `banlist` + `clientdbinfo` join (tool-side) | ✅ |
| Group client DB by server groups | `servergroupclientlist` per group | ✅ |
| Export HTML/CSV | tool-side | ✅ |
| Mark banned/IP sharing | `banlist`/`clientdblist` + `connection_client_ip` compare | ✅ |
| Browse log from position | `logview lines/reverse/begin_pos/instance` | ✅ |
| Manage custominfo | `customset/info/search/delete` | ✅ |
| Instance log | `logview instance=1` | ✅ |
| Write lines to log | `logadd` | ✅ |
| Export log | tool-side | ✅ |
| Load icons/avatars | `ft*` path (SSH) — transfer verified; icon/avatar conventions still open | 🔶 research |
| Identify avatar owner | `ftgetfileinfo` + clientdb | 🔶 SSH |
| Manage server templates | `instanceedit` (template_*_group) | ✅ |
| Monitor transfers | `ftlist` — SSH only | 🔶 SSH |
| Comments/complaints | `complain*` | ✅ |
| Offline messages | `messageadd/del/get/list/updateflag` | ✅ |
| Temp passwords | `servertemppassword*` | ✅ |
| YaTQA's SSH tunnel feature | **dropped** — TS6 query IS natively SSH/HTTPS | ✅ (obsolete) |

### 1.6 TS6 bonus features (no YaTQA counterpart)

| Feature | Command | Idea for the tool |
|---|---|---|
| Homebase management | `homebaseset/list/isset/del` | new admin page "Homebase" |
| API key management | `apikeyadd/del/list` (scopes manage/write/read) | key manager UI (YaTQA had this in 3.9.9) |
| `authenticationtoken` | signed JWT | park "proof/export" idea |
| `chatlogintoken` | Matrix chat login | maybe chat integration later |
| `servergroupauto*` | bulk perms instance-wide | "Global Permissions" feature |
| `bindinglist` | binding overview | instance page |

---

## 2. Feature cut (MVP proposal)

**MVP (phases 2+3):** connection manager · instance overview+settings ·
server list/lifecycle · channel tree (CRUD+move) · client list (kick/ban/move/poke/
msg) · **permission editor (5 levels, grid, search across 510 perms, compare)** ·
group manager · bans · tokens/privilege keys · snapshots · log viewer ·
**query console (with command DB from serverquerydocs)** · API key manager ·
file browser (`ft*` over the verified classic TCP transfer)

**Later:** bulk multi-edit (SSH batch) · client DB export · icon/avatar handling ·
homebase page · `servergroupauto*` · live event view (SSH notify)

**Dropped:** blacklist/PlanetTS checks, client cache (TS3 artifacts),
"invisible" (bug feature), YaTQA SSH tunnel (obsolete).

## 3. Design consequences from §0

1. **SSH is a first-class transport, not an "events add-on"** — because WebQuery
   on beta15.1 accepts neither JSON bodies nor multi-objects reliably. All bulk/
   multi-edit features (YaTQA's strength!) run over SSH.
2. **WebQuery layer** still useful: stateless, simpler, no session management —
   for single actions/reads without live requirements.
3. **Command registry**: parse `serverquerydocs/*.txt` at build time →
   machine-readable command DB (usage, params, perms, WebQuery flag) —
   drives autocomplete + parameter help + mapping tables.
4. **Perm editor**: 510 perms → search field + groups by prefix
   (`b_virtualserver_*`, `i_*`, …); `permissionlist` alone is not enough
   (homebase perms missing — fallback `permidgetbyname`).
5. **Track beta regressions**: re-verify JSON body + multi-params against each
   new beta; when fixed → upgrade WebQuery path. Noted in Spec-Query.md §6.
