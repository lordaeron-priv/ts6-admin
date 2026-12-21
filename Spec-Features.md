# Spec-Features — YaTQA-Funktionsumfang → TS6-Mapping

Stand: 21.12.2026. Basis: offizielle YaTQA-Featureliste (yat.qa/features) +
**Live-Verifikation gegen Dev-Server beta15.1** (echte Requests, nicht nur Doku).

---

## 0. Verifizierte Befunde beta15.1 (wichtig fürs Design!)

**Diese Beobachtungen stammen aus echten Requests an den laufenden Dev-Server:**

| Befund | Bedeutung fürs Tool |
|---|---|
| **POST mit JSON-Body = kaputt** (`1538 invalid json`) — betrifft *alle* parametrisierten Befehle, egal ob `{"k":"v"}`, `[{…}]`, mit/ohne Content-Type-Header | Parameter **URL-encoded im Query-String** senden (GET oder POST mit Params in URL funktioniert). Abweichung von `webquery.md` — vermutlich beta15-Regression („hardened parsing") |
| **Multi-Objekt-Syntax funktioniert nicht** auf WebQuery: `k=a|b` → literal interpretiert (2562), `k[]=a` → invalid path, `k=a&k=b` → nur erster Wert | **Batched Ops (Multi-Select-Edit!) nur via SSH** — YaTQAs Killer-Features brauchen den SSH-Transport, nicht nur Events |
| `permissionlist` = **510 Permissions** (TS3: ~130) | Permission-Editor braucht Gruppierung/Suche — 4× so viele Perms |
| `b_virtualserver_homebase_*` fehlt in `permissionlist`, obwohl `homebaseset`-Doku sie verlangt | Perm-Editor darf sich nicht nur auf `permissionlist` stützen → `permfind`/`permidgetbyname`-Fallback einplanen; ggf. Beta-Bug melden |
| `serverinfo` = 109 Properties; `instanceinfo` = 15 Keys (neu: `serverinstance_max_homebases`, `guest_serverquery_group`; `permissions_version 26`, `database_version 67`) | Settings-Dialog: Property-Liste wächst |
| `clientinfo` = 67 Props, **neue TS6-Felder**: `client_integrations`, `client_public_key_raw`, `client_signed_badges`, `client_transport`, `client_is_streaming` | Client-Detail-Ansicht erweitern |
| Query-Client: `client_type=1`, `client_platform=ServerQuery`, eigener `clid` (2) | Query-Clients in Listen markieren/filtern |
| SSH-Banner sagt „TS3" | Kosmetik-Altlast, ignorieren |

---

## 1. Mapping — YaTQA-Features → TS6

Legende: ✅ direkt · 🔶 angepasst/nur SSH/eingeschränkt · ❌ auf TS6 nicht sinnvoll

### 1.1 Allgemeine Tools (kein Server-Login nötig)

| YaTQA-Feature | TS6-Umsetzung | Status |
|---|---|---|
| DNS-Resolver-Visualisierung | lokal (SRV/TS-Naming löst TS6 anders?) | 🔶 eigenes Modul |
| Blacklist-Check (IP) | TS3-Service-Anbindung; TS6-Pendant unklar | ❌ vorerst |
| Planet-TeamSpeak-Usergraph | externer Dienst, TS3-only | ❌ |
| Client-Cache-Browser (Avatare/Icons/Chats) | TS3-Client-Artefakt; TS6-Cache-Format fremd | ❌ vorerst |

### 1.2 Konsole (YaTQAs Schweizer Taschenmesser)

| Feature | TS6-Befehl/Mechanik | Status |
|---|---|---|
| Freitext-Query + Autocomplete | beide Transporte; Command-DB aus `serverquerydocs` (lokal gebündelt — `help` ist SSH-only!) | ✅ |
| Parameter-Hilfe (besser als offizielle Doku) | `serverquerydocs/*.txt` → strukturierte Datenbank bauen; 148 Cmds | ✅ |
| Parameterwert-Auswahl (Ctrl+Space) | Lookups: `serverlist/channellist/clientdblist/permissionlist` | ✅ |
| Result-Analyse (Datasets gruppieren) | JSON-Body ist schon strukturiert (WebQuery) / `|`+`=` parsen (SSH) | ✅ |
| Scripting (Kommandolisten abarbeiten) | beide Transporte | ✅ |
| **Event-Abo in Konsole** | `servernotifyregister` — **nur SSH** | 🔶 SSH-Pflicht |
| **Multi-Objekt-Batches** (`\|`-Listen) | WebQuery: derzeit kaputt (§0) → **SSH** | 🔶 SSH-Pflicht |

### 1.3 Instance-Features (serveradmin-Ebene)

| Feature | TS6-Befehl | Status |
|---|---|---|
| Instance-Stats anzeigen | `instanceinfo`, `hostinfo` | ✅ |
| Instance-Settings editieren | `instanceedit` | ✅ |
| Lizenz-Details | `instanceinfo` (License-Felder); `licensesignmessage` (nur mit echter Lizenz) | 🔶 |
| IP-Bindings anzeigen | `bindinglist` (**TS6-neu** — war bisher nicht querybar) | ✅ |
| Virtuelle Server auflisten | `serverlist -all -uid` | ✅ |
| Lokale Notizen zu Servern | tool-seitig (Config, nicht Server) | ✅ |
| Server start/stop/create/delete/rename | `serverstart/stop/create/delete`, `serveredit virtualserver_name` | ✅ |
| Message an alle Server | `gm` | ✅ |
| „Invisible werden" | TS3-Bug-Feature, N/A | ❌ |

### 1.4 Elevated-Features (Snapshots, Permissions, Dateien)

| Feature | TS6-Befehl | Status |
|---|---|---|
| Snapshots erstellen/deployen | `serversnapshotcreate/deploy` — **neu: `password=` (Verschlüsselung)**, deploy validiert vor Stop (beta15.1) | ✅ |
| Snapshots inkl. Dateien | Snapshot-Format auf TS6 + `ft*` nur SSH; S3-Modell unklar | 🔶 Recherche |
| Server via Snapshot kopieren | `servercreate` + `serversnapshotdeploy` | ✅ |
| Permissions auf Template zurücksetzen | `permreset` | ✅ |
| **Channel-File-Backups (inkrementell)** | `ftgetfilelist`/`ftinitdownload` — **nur SSH**; S3-Transfermodell klären | 🔶 Recherche |

### 1.5 Virtuelle-Server-Features (Kern der täglichen Arbeit)

| Feature | TS6-Befehl | Status |
|---|---|---|
| Server-Stats detailliert | `serverinfo` (109 Props), `serverrequestconnectioninfo` | ✅ |
| Mehrere Server gleichzeitig editieren | Multi-Session `use`/URL-Pfad je Server | ✅ |
| Kollabierbarer Server-/Channel-Tree, always-on-top | UI-Feature | ✅ |
| **Move/Kick/Ban mehrerer User** | `clientmove/kick/ban` — Multi auf WebQuery kaputt → **SSH `clid=a\|b`** | 🔶 SSH |
| Mehrere Channels anlegen (Batch) | `channelcreate` je Aufruf (Liste abarbeiten) | ✅ |
| Channel als Template | `channelinfo` → `channelcreate` mit Props | ✅ |
| Mehrere Channels gleichzeitig editieren | `channeledit` + Batch → **SSH** | 🔶 SSH |
| Messages an User/Channels | `sendtextmessage targetmode=`, `clientpoke` | ✅ |
| **Permissions mehrerer User/Channels gleichzeitig** | `*addperm/delperm` — Multi → **SSH** | 🔶 SSH |
| Dateien zwischen Channels verschieben | `ftrenamefile` — **nur SSH** | 🔶 SSH |
| Image-Preview ohne Download | Icons/Avatare — ft-/S3-Mechanismus klären | 🔶 Recherche |
| Ordnerstrukturen hoch-/runterladen | `ft*` — nur SSH | 🔶 SSH |
| User per Name in Gruppen/Perms | `clientdbfind` → `servergroupaddclient`/`clientaddperm` | ✅ |
| **Permission-Overview mit Realtime-Edit** | `permissionlist`(510!)/`permoverview`/`permfind`/`permlist`-Familie/`permget` | ✅ Kernfeature |
| Permissions zwischen Servern/Instanzen kopieren | `servergroupcopy`, `channelgroupcopy` + toolseitig export/import | ✅ |
| Permission-Vergleich (Clients/Gruppen/Power) | `permoverview` + `*permlist`; TS6: `permget`+`authenticationtoken` (signierter Nachweis) | ✅ |
| Finde alle mit bestimmter Permission | `permfind` | ✅ |
| Mehrere Gruppen gleichzeitig editieren | `servergroup*`/`channelgroup*` + Batch → **SSH** | 🔶 SSH |
| Client-DB komfortabler, mehr Details | `clientdblist`(-homebaseonly), `clientdbinfo` | ✅ |
| Client-DB-Suche erweitert | `clientdbfind`, `customsearch` | ✅ |
| Alle mit Gruppe X in Channel anzeigen | `servergroupclientlist`, `channelgroupclientlist`, `setclientchannelgroup`-Lookup | ✅ |
| Komplette Client-DB laden | `clientdblist` (paging start/duration, `-count`) | ✅ |
| Bans in Client-DB anzeigen | `banlist` + `clientdbinfo`-Join (toolseitig) | ✅ |
| Client-DB nach Servergruppen gruppieren | `servergroupclientlist` je Gruppe | ✅ |
| Export HTML/CSV | toolseitig | ✅ |
| Banned/IP-Sharing markieren | `banlist`/`clientdblist` + `connection_client_ip`-Vergleich | ✅ |
| Log browsen von Position | `logview lines/reverse/begin_pos/instance` | ✅ |
| Custominfo verwalten | `customset/info/search/delete` | ✅ |
| Instance-Log | `logview instance=1` | ✅ |
| Zeilen ins Log schreiben | `logadd` | ✅ |
| Log exportieren | toolseitig | ✅ |
| Icons/Avatare laden | `ft*`-Pfad (SSH) bzw. S3 — klären | 🔶 Recherche |
| Avatar-Besitzer identifizieren | `ftgetfileinfo` + clientdb | 🔶 SSH |
| Server-Template verwalten | `instanceedit` (template_*_group) | ✅ |
| Transfers monitoren | `ftlist` — nur SSH | 🔶 SSH |
| Kommentare/Beschwerden | `complain*` | ✅ |
| Offline-Nachrichten | `messageadd/del/get/list/updateflag` | ✅ |
| Temp-Passwörter | `servertemppassword*` | ✅ |
| SSH-Tunnel-Feature von YaTQA | **entfällt** — TS6-Query IST nativ SSH/HTTPS | ✅ (obsolet) |

### 1.6 TS6-Bonus-Features (kein YaTQA-Pendant)

| Feature | Befehl | Idee fürs Tool |
|---|---|---|
| Homebase-Verwaltung | `homebaseset/list/isset/del` | neue Admin-Seite „Homebase" |
| API-Key-Verwaltung | `apikeyadd/del/list` (scopes manage/write/read) | Key-Manager-UI (YaTQA hatte das in 3.9.9 schon) |
| `authenticationtoken` | signiertes JWT | „Nachweis/Export"-Idee parken |
| `chatlogintoken` | Matrix-Chat-Login | evtl. Chat-Integration später |
| `servergroupauto*` | Bulk-Perms instanzweit | „Global Permissions"-Funktion |
| `bindinglist` | Binding-Übersicht | Instance-Seite |

---

## 2. Feature-Schnitt (Vorschlag MVP)

**MVP (Phase 2+3):** Connection-Manager · Instance-Übersicht+Settings ·
Server-Liste/Lifecycle · Channel-Tree (CRUD+Move) · Client-Liste (Kick/Ban/Move/Poke/
Msg) · **Permission-Editor (5 Ebenen, Grid, Suche bei 510 Perms, Compare)** ·
Gruppen-Manager · Bans · Tokens/PrivilegeKeys · Snapshots · Log-Viewer ·
**Query-Konsole (mit Command-DB aus serverquerydocs)** · API-Key-Manager

**Später:** File-Browser (ft*/S3 geklärt) · Bulk-Multi-Edit (SSH-Batch) ·
Client-DB-Export · Icon/Avatar-Handling · Homebase-Seite · Temp-PW ·
`servergroupauto*` · Event-Live-Ansicht (SSH-notify)

**Entfällt:** Blacklist-/PlanetTS-Checks, Client-Cache (TS3-Artefakte),
„Invisible" (Bug-Feature), YaTQA-SSH-Tunnel (obsolet).

## 3. Design-Folgerungen aus §0

1. **SSH ist First-Class-Transport, nicht „Events-Add-on"** — weil WebQuery auf
   beta15.1 weder JSON-Bodies noch Multi-Objekte sauber nimmt. Alle Bulk-/
   Multi-Edit-Features (YaTQAs Stärke!) laufen über SSH.
2. **WebQuery-Schicht** trotzdem sinnvoll: stateless, einfacher, kein
   Session-Management — für Einzelaktionen/Reads ohne Live-Bedarf.
3. **Command-Registry**: `serverquerydocs/*.txt` beim Build parsen →
   maschinenlesbare Command-DB (Usage, Params, Perms, WebQuery-Flag) —
   treibt Autocomplete + Parameterhilfe + Mapping-Tabellen.
4. **Perm-Editor**: 510 Perms → Suchfeld + Gruppen nach Prefix
   (`b_virtualserver_*`, `i_*`, …); `permissionlist` allein reicht nicht
   (Homebase-Perms fehlen — Fallback `permidgetbyname`).
5. **Beta-Regressionen tracken**: JSON-Body + Multi-Params gegen jede neue Beta
   re-verifizieren; wenn gefixt → WebQuery-Pfad aufwerten. In Spec-Query.md §6
   vermerkt.
