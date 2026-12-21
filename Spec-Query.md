# Spec-Query — TS6 ServerQuery-Oberfläche

Stand: 21.12.2026, verifiziert gegen **beta15.1** (Dev-Server `dev\server`,
WebQuery :10080 + SSH :10022 live getestet). Quellen: `serverquerydocs\` (148
Kommandos, im Release mitgeliefert), `doc\server\webquery.md`,
`doc\server\server_quickstart.md`.

---

## 1. Transporte

| Transport | Port | Auth | Events | Bemerkung |
|---|---|---|---|---|
| ~~Raw TCP~~ | ~~10011~~ | — | — | **entfernt in TS6** |
| SSH | 10022 | `login`-Befehl oder User `guest` (ohne Passwort) | **ja** | klassisches Text-Protokoll über SSH; Banner sagt noch „TS3" (Altlast) |
| WebQuery HTTP | 10080 | `x-api-key`-Header o. `api-key`-Param, sonst Guest | nein | JSON |
| WebQuery HTTPS | 10443 | wie HTTP | nein | Zert+Key als PEM-Dateien am Server |

- **Default: alle Interfaces AUS** — `--query-ssh-enable=1`, `--query-http-enable=1`,
  `--query-https-enable=1` (anders als TS3!)
- Guest-Zugang default **an**; abschaltbar `--query-ssh-allow-guest=0`,
  `--query-http-allow-guest=0`; Guest-Rechte = „Guest Server Query"-Gruppe
- Admin-Credentials beim Start setzbar: `--query-admin-password`, `--query-admin-api-key`
- Flood-Schutz: `query_ip_allowlist.txt` (Dev: localhost eingetragen)

## 2. WebQuery-Kontrakt

```
POST|GET http://host:10080/{sid}/{command}          # virtueller Server
POST|GET http://host:10080/{command}                # Instance (z.B. /version)
POST|GET http://host:10080/byport/{port}/{command}  # Server per Voice-Port
```

- **Auth**: `x-api-key: <key>` Header **oder** `?api-key=<key>` (nie im Body)
- **Parameter**: JSON-Body `{"param":"wert", "-option":""}`; Multi via
  `{"clid":[1,2]}` oder JSON-Array `[{"clid":"1"},{"clid":"2"}]`
- **Antwort**: `{"body":[…], "status":{"code":0,"message":"ok"}}`;
  `code` ≠ 0 = Fehler; **1281 = `database_empty_result` → als OK/leer behandeln**;
  HTTP 4xx bei Auth-/Routing-Fehlern
- **Kein Escaping nötig** (JSON nativ)

**Nicht über WebQuery** (→ SSH oder Fehler 404/`out of scope`):
`ft*`, `help`, `login`, `logout`, `quit`, `servernotifyregister`,
`servernotifyunregister`, `use`, `clientaddservergroup`, `clientdelservergroup`
(auf WebQuery: `servergroupaddclient`/`servergroupdelclient` verwenden)

**beta15.1-Regression (live verifiziert, 21.12.):**
- **JSON-Request-Body kaputt**: jeder parametrisierte Befehl mit Body
  (`{"k":"v"}`, `[{…}]`, mit/ohne Content-Type) → `1538 invalid json`.
  **Parameter URL-encoded im Query-String senden** — funktioniert bei GET und
  POST gleichermaßen.
- **Multi-Objekt/Multi-Value geht nicht**: `k=a|b` = literal (Fehler), `k[]=a`
  = invalid path, `k=a&k=b` = nur erster Wert → Batches aktuell **nur via SSH**
  (`\|`-Listen im klassischen Protokoll). Gegen jede neue Beta re-verifizieren.

## 3. SSH-Query-Kontrakt

- Textprotokoll wie klassisches ServerQuery; `help` liefert Befehlsliste
- Session-Befehle: `login`/`logout`, `use sid=`/`use port=` (WebQuery ersetzt
  `use` durch den URL-Pfad!), `quit`
- **Events** via `servernotifyregister`/`servernotifyunregister` — einziger
  Live-Event-Kanal (WebQuery liefert keine Notifications)
- Escaping: `\\` `\/` `\s` `\p` `\n` `\r` `\t` `\v` `\a` `\b` `\f`
- `ft*` (Dateitransfer-Steuerung) existiert nur hier

## 4. Befehlsinventar (148 — beta15.1)

Legende Scope: **I**nstance · **V**irtueller Server · **S**ession.
WebQuery „—" = nicht verfügbar (nur SSH).

### Session/Verbindung
| Kommando | Zweck | Scope | WebQuery |
|---|---|---|---|
| `login` / `logout` / `quit` | Auth/Sitzung | S | — |
| `use` | virtuellen Server wählen | S | — (URL-Pfad) |
| `whoami` / `version` / `help` | Selbstinfo | S | `help` — |

### Auth & API-Keys
| `apikeyadd` `apikeydel` `apikeylist` | WebQuery-Keys (scope manage/write/read) | V | ✓ |
| `authenticationtoken` | Server-signiertes JWT (max 1h) — Nachweis „dieser Server kennt dich" | V | ✓ |
| `chatlogintoken` | JWT für Matrix-Chatlogin (Synapse) — **TS6** | V | ✓ |
| `queryloginadd/del/list` `clientsetserverquerylogin` | SSH-Query-Logins | V | ✓ |

### Instance
| `hostinfo` `instanceinfo` `instanceedit` | Prozess-Info/Settings | I | ✓ |
| `gm` | Global message an alle Server | I | ✓ |
| `logadd` `logview` | Serverlog | I | ✓ |
| `bindinglist` | gebundene IPs pro Subsystem — **TS6** | I | ✓ |
| `licensesignmessage` | Signatur mit Lizenz-Key — **TS6**, braucht echte Lizenz | I | ✓ |
| `permreset` | Default-Permissions zurücksetzen | I | ✓ |
| `serverprocessstop` | ganzen Prozess beenden | I | ✓ |

### Virtuelle Server
| `servercreate` `serverdelete` `serveredit` `serverinfo` `serverlist` `serverstart` `serverstop` `serveridgetbyport` `serverrequestconnectioninfo` | Lifecycle | I/V | ✓ |
| `serversnapshotcreate` `serversnapshotdeploy` | Snapshots; **`password=`-Param (verschlüsselt)**; deploy validiert seit beta15.1 vor Stop | I | ✓ |
| `servertemppasswordadd/del/list` | temporäre Join-Passwörter | V | ✓ |

### Channels
| `channelcreate` `channeldelete` `channeledit` `channelfind` `channelinfo` `channellist` `channelmove` | Baum-Verwaltung | V | ✓ |
| `channeladdperm` `channeldelperm` `channelpermlist` | Channel-Permissions | V | ✓ |
| `channellist`-Optionen | `-topic -flags -voice -limits -icon -secondsempty -banners` | | |

### Clients
| `clientlist` `clientinfo` `clientfind` `clientkick` `clientmove` `clientpoke` `clientedit` `clientupdate` | Live-Clients | V | ✓ |
| `clientdbfind` `clientdbinfo` `clientdblist` `clientdbedit` `clientdbdelete` | Offline-DB | V | ✓ (`clientdblist -homebaseonly` = TS6-Flag) |
| `clientgetids` `clientgetuidfromclid` `clientgetnamefromdbid` `clientgetnamefromuid` `clientgetdbidfromuid` | ID-Mapping | V | ✓ |
| `clientaddperm` `clientdelperm` `clientpermlist` | Client-Permissions | V | ✓ |
| `clientaddservergroup` `clientdelservergroup` | Gruppenzuordnung | V | — (WebQuery: `servergroupaddclient`/`delclient`) |

### Server-Gruppen
| `servergroupadd` `del` `rename` `copy` `list` `permlist` | Gruppen-CRUD | V | ✓ |
| `servergroupaddperm` `delperm` | Gruppen-Permissions | V | ✓ |
| `servergroupaddclient` `delclient` `clientlist` `servergroupsbyclientid` | Mitglieder | V | ✓ |
| `servergroupautoaddperm` `autodelperm` | **TS6**: Perm für ALLE regulären Servergruppen aller virtuellen Server (Filter `i_group_auto_update_type`) | I | ✓ |

### Channel-Gruppen
| `channelgroupadd/del/rename/copy/list/permlist/addperm/delperm` `channelgroupclientlist` | CRUD+Perms | V | ✓ |
| `setclientchannelgroup` | Client→Channelgruppe | V | ✓ |
| `channelclientaddperm` `delperm` `permlist` | Client-in-Channel-Perms | V | ✓ |

### Permission-Metadaten (Kern des Editors)
| `permissionlist` | alle bekannten Perms | V | ✓ |
| `permfind` `permget` `permidgetbyname` `permoverview` | Lookup/effektive Rechte; `permget` kennt `forauthenticationtoken`-Param | V | ✓ |

### Bans / Tokens / Beschwerden / Nachrichten / Custom
| `banadd` `banclient` `bandel` `bandelall` `banfind` `banlist` | Bans (auch `mytsid=`-Filter — TS6) | V | ✓ |
| `privilegekeyadd/delete/list/use` | Privilege Keys; **`tokenadd/delete/list/use` = dokumentierte Aliase** | V | ✓ |
| `complainadd/del/delall/list` | Beschwerdeliste | V | ✓ |
| `messageadd/del/get/list/updateflag` | Offline-Nachrichten | V | ✓ |
| `customset/info/search/delete` | Custom-Client-Props | V | ✓ |
| `sendtextmessage` `clientpoke` `gm` | direkte Nachrichten | V | ✓ |

### Dateien — **nur SSH**
| `ftcreatedir` `ftdeletefile` `ftgetfileinfo` `ftgetfilelist` `ftinitdownload` `ftinitupload` `ftlist` `ftrenamefile` `ftstop` | Filetransfer-Steuerung | V | — |

### Events — **nur SSH**
| `servernotifyregister` `servernotifyunregister` | Live-Events abonnieren | V | — |

### Homebase — **TS6, neu**
| `homebaseset` `homebaselist` `homebaseisset` `homebasedel` | Server als Matrix-„Homebase" eines Clients markieren/auflisten | V | ✓ |

## 5. TS3 → TS6 Deltas

- **Transport**: Raw/Telnet weg; SSH + WebQuery bleiben (beide default aus)
- **Neu**: `homebase*`, `authenticationtoken`, `chatlogintoken`, `licensesignmessage`,
  `bindinglist`, `servergroupautoaddperm/autodelperm`; Ban-Befehle um `mytsid` erweitert
- **Umbenannt**: `clientaddservergroup`/`delservergroup` → auf WebQuery nur als
  `servergroupaddclient`/`delclient`; `privilegekey*` ist Kanon, `token*` = Alias
- **Snapshots**: `password=`-Param (Verschlüsselung); `deploy` validiert vor Stop (beta15.1)
- **Neue Flags**: `clientdblist -homebaseonly`, `channellist -banners`
- **`permget`**: neuer `forauthenticationtoken`-Param (perm-Dumps als signierter Nachweis?)
- Noch unklar: welche TS3-Befehle komplett gestrichen wurden → bei Bedarf `help` auf
  beiden Versionen diffen (vermutlich ft* ins S3-Modell überführt — siehe §6)

## 6. Implikationen fürs Tool-Design

1. **Transport-Abstraktion mit 2 Backends**: `WebQuery` (JSON, stateless) für
   Aktionen; `Ssh` für Events, `ft*`, `help`. Beide hinter gemeinsamem
   `ITransport` (send cmd → typed result), UI kennt kein Protokolldetail.
2. **Event-getriebene UI braucht SSH**: Channel-Tree/Client-Liste live →
   `servernotifyregister` über dauerhafte SSH-Session; WebQuery = Request/Response.
3. **Fehlermodell**: WebQuery = HTTP-Status + `status.code` (+1281-Sonderfall);
   SSH = `error id=` Zeile → ein gemeinsamer `QueryError` im Core.
4. **Guest-Probe**: Tool kann optional keyless connecten → Scope „read-only
   preview" entsprechend Guest-Group; diagnostisch nützlich.
5. **`help` eingebaut**: nur via SSH erreichbar → Befehlsdoku (`serverquerydocs\`)
   als Ressource ins Tool packen statt live abzufragen.
6. **Offen (nächste Recherche)**: Datei-/Icon-Handling — `ft*` bleibt SSH-seitig
   dokumentiert, aber TS6 nutzt S3/HTTP für Transfer-Daten (`s3ft`-Configgruppe);
   klären, was ein Filebrowser tatsächlich braucht.
