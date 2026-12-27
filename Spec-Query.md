# Spec-Query — TS6 ServerQuery interface

Status: 2026-12-27, verified against **beta15.1** (dev server `dev\server`,
WebQuery :10080 + SSH :10022 live-tested). Sources: `serverquerydocs\` (148
commands, shipped with the release), `doc\server\webquery.md`,
`doc\server\server_quickstart.md`.

---

## 1. Transports

| Transport | Port | Auth | Events | Note |
|---|---|---|---|---|
| ~~Raw TCP~~ | ~~10011~~ | — | — | **removed in TS6** |
| SSH | 10022 | `login` command or user `guest` (no password) | **yes** | classic text protocol over SSH; banner still says "TS3" (legacy) |
| WebQuery HTTP | 10080 | `x-api-key` header or `api-key` param, else guest | no | JSON |
| WebQuery HTTPS | 10443 | same as HTTP | no | cert+key as PEM files on the server |

- **Default: all interfaces OFF** — `--query-ssh-enable=1`, `--query-http-enable=1`,
  `--query-https-enable=1` (unlike TS3!)
- Guest access default **on**; disable via `--query-ssh-allow-guest=0`,
  `--query-http-allow-guest=0`; guest rights = "Guest Server Query" group
- Admin credentials settable at startup: `--query-admin-password`, `--query-admin-api-key`
- Flood protection: `query_ip_allowlist.txt` (dev: localhost listed)

## 2. WebQuery contract

```
POST|GET http://host:10080/{sid}/{command}          # virtual server
POST|GET http://host:10080/{command}                # instance (e.g. /version)
POST|GET http://host:10080/byport/{port}/{command}  # server by voice port
```

- **Auth**: `x-api-key: <key>` header **or** `?api-key=<key>` (never in body)
- **Parameters**: JSON body `{"param":"value", "-option":""}`; multi via
  `{"clid":[1,2]}` or JSON array `[{"clid":"1"},{"clid":"2"}]`
- **Response**: `{"body":[…], "status":{"code":0,"message":"ok"}}`;
  `code` ≠ 0 = error; **1281 = `database_empty_result` → treat as OK/empty**;
  HTTP 4xx on auth/routing errors
- **No escaping needed** (native JSON)

**Not available via WebQuery** (→ SSH or error 404/`out of scope`):
`ft*`, `help`, `login`, `logout`, `quit`, `servernotifyregister`,
`servernotifyunregister`, `use`, `clientaddservergroup`, `clientdelservergroup`
(on WebQuery: use `servergroupaddclient`/`servergroupdelclient`)

**beta15.1 regression (live-verified, Dec 21):**
- **JSON request body broken**: every parameterized command with a body
  (`{"k":"v"}`, `[{…}]`, with/without Content-Type) → `1538 invalid json`.
  **Send parameters URL-encoded in the query string** — works for GET and
  POST alike.
- **Multi-object/multi-value does not work**: `k=a|b` = literal (error), `k[]=a`
  = invalid path, `k=a&k=b` = only first value → batches currently **SSH only**
  (`\|`-lists in the classic protocol). Re-verify against each new beta.

## 3. SSH query contract

- Text protocol like classic ServerQuery; `help` returns command list
- Session commands: `login`/`logout`, `use sid=`/`use port=` (WebQuery replaces
  `use` with the URL path!), `quit`
- **Events** via `servernotifyregister`/`servernotifyunregister` — the only
  live-event channel (WebQuery delivers no notifications)
- Escaping: `\\` `\/` `\s` `\p` `\n` `\r` `\t` `\v` `\a` `\b` `\f`
- `ft*` (file transfer control) exists only here

## 4. Command inventory (148 — beta15.1)

Scope legend: **I**nstance · **V**irtual server · **S**ession.
WebQuery "—" = not available (SSH only).

### Session/connection
| Command | Purpose | Scope | WebQuery |
|---|---|---|---|
| `login` / `logout` / `quit` | auth/session | S | — |
| `use` | select virtual server | S | — (URL path) |
| `whoami` / `version` / `help` | self info | S | `help` — |

### Auth & API keys
| `apikeyadd` `apikeydel` `apikeylist` | WebQuery keys (scope manage/write/read) | V | ✓ |
| `authenticationtoken` | server-signed JWT (max 1h) — proof "this server knows you" | V | ✓ |
| `chatlogintoken` | JWT for Matrix chat login (Synapse) — **TS6** | V | ✓ |
| `queryloginadd/del/list` `clientsetserverquerylogin` | SSH query logins | V | ✓ |

### Instance
| `hostinfo` `instanceinfo` `instanceedit` | process info/settings | I | ✓ |
| `gm` | global message to all servers | I | ✓ |
| `logadd` `logview` | server log | I | ✓ |
| `bindinglist` | bound IPs per subsystem — **TS6** | I | ✓ |
| `licensesignmessage` | signature with license key — **TS6**, needs real license | I | ✓ |
| `permreset` | reset default permissions | I | ✓ |
| `serverprocessstop` | stop entire process | I | ✓ |

### Virtual servers
| `servercreate` `serverdelete` `serveredit` `serverinfo` `serverlist` `serverstart` `serverstop` `serveridgetbyport` `serverrequestconnectioninfo` | lifecycle | I/V | ✓ |
| `serversnapshotcreate` `serversnapshotdeploy` | snapshots; **`password=` param (encrypted)**; deploy validates before stop since beta15.1 | I | ✓ |
| `servertemppasswordadd/del/list` | temporary join passwords | V | ✓ |

### Channels
| `channelcreate` `channeldelete` `channeledit` `channelfind` `channelinfo` `channellist` `channelmove` | tree management | V | ✓ |
| `channeladdperm` `channeldelperm` `channelpermlist` | channel permissions | V | ✓ |
| `channellist` options | `-topic -flags -voice -limits -icon -secondsempty -banners` | | |

### Clients
| `clientlist` `clientinfo` `clientfind` `clientkick` `clientmove` `clientpoke` `clientedit` `clientupdate` | live clients | V | ✓ |
| `clientdbfind` `clientdbinfo` `clientdblist` `clientdbedit` `clientdbdelete` | offline DB | V | ✓ (`clientdblist -homebaseonly` = TS6 flag) |
| `clientgetids` `clientgetuidfromclid` `clientgetnamefromdbid` `clientgetnamefromuid` `clientgetdbidfromuid` | ID mapping | V | ✓ |
| `clientaddperm` `clientdelperm` `clientpermlist` | client permissions | V | ✓ |
| `clientaddservergroup` `clientdelservergroup` | group assignment | V | — (WebQuery: `servergroupaddclient`/`delclient`) |

### Server groups
| `servergroupadd` `del` `rename` `copy` `list` `permlist` | group CRUD | V | ✓ |
| `servergroupaddperm` `delperm` | group permissions | V | ✓ |
| `servergroupaddclient` `delclient` `clientlist` `servergroupsbyclientid` | members | V | ✓ |
| `servergroupautoaddperm` `autodelperm` | **TS6**: perm for ALL regular server groups of all virtual servers (filter `i_group_auto_update_type`) | I | ✓ |

### Channel groups
| `channelgroupadd/del/rename/copy/list/permlist/addperm/delperm` `channelgroupclientlist` | CRUD+perms | V | ✓ |
| `setclientchannelgroup` | client→channel group | V | ✓ |
| `channelclientaddperm` `delperm` `permlist` | client-in-channel perms | V | ✓ |

### Permission metadata (editor core)
| `permissionlist` | all known perms | V | ✓ |
| `permfind` `permget` `permidgetbyname` `permoverview` | lookup/effective rights; `permget` knows `forauthenticationtoken` param | V | ✓ |

### Bans / tokens / complaints / messages / custom
| `banadd` `banclient` `bandel` `bandelall` `banfind` `banlist` | bans (also `mytsid=` filter — TS6) | V | ✓ |
| `privilegekeyadd/delete/list/use` | privilege keys; **`tokenadd/delete/list/use` = documented aliases** | V | ✓ |
| `complainadd/del/delall/list` | complaint list | V | ✓ |
| `messageadd/del/get/list/updateflag` | offline messages | V | ✓ |
| `customset/info/search/delete` | custom client props | V | ✓ |
| `sendtextmessage` `clientpoke` `gm` | direct messages | V | ✓ |

### Files — **SSH only**
| `ftcreatedir` `ftdeletefile` `ftgetfileinfo` `ftgetfilelist` `ftinitdownload` `ftinitupload` `ftlist` `ftrenamefile` `ftstop` | file transfer control | V | — |

### Events — **SSH only**
| `servernotifyregister` `servernotifyunregister` | subscribe to live events | V | — |

### Homebase — **TS6, new**
| `homebaseset` `homebaselist` `homebaseisset` `homebasedel` | mark/list server as a client's Matrix "homebase" | V | ✓ |

## 5. TS3 → TS6 deltas

- **Transport**: raw/telnet gone; SSH + WebQuery remain (both off by default)
- **New**: `homebase*`, `authenticationtoken`, `chatlogintoken`, `licensesignmessage`,
  `bindinglist`, `servergroupautoaddperm/autodelperm`; ban commands extended with `mytsid`
- **Renamed**: `clientaddservergroup`/`delservergroup` → on WebQuery only as
  `servergroupaddclient`/`delclient`; `privilegekey*` is canon, `token*` = alias
- **Snapshots**: `password=` param (encryption); `deploy` validates before stop (beta15.1)
- **New flags**: `clientdblist -homebaseonly`, `channellist -banners`
- **`permget`**: new `forauthenticationtoken` param (perm dumps as signed proof?)
- Still unclear: which TS3 commands were removed entirely → diff `help` on
  both versions when needed (`ft*` is still present and functional in
  beta15.1, with a possible future S3 migration — see §6)

## 6. Implications for tool design

1. **Transport abstraction with 2 backends**: `WebQuery` (JSON, stateless) for
   actions; `Ssh` for events, `ft*`, `help`. Both behind a common
   `ITransport` (send cmd → typed result); the UI knows no protocol details.
2. **Event-driven UI needs SSH**: channel tree/client list live →
   `servernotifyregister` over a persistent SSH session; WebQuery = request/response.
3. **Error model**: WebQuery = HTTP status + `status.code` (+1281 special case);
   SSH = `error id=` line → one common `QueryError` in the core.
4. **Guest probe**: tool can optionally connect keyless → scope "read-only
   preview" per guest group; diagnostically useful.
5. **`help` built in**: only reachable via SSH → bundle the command docs
   (`serverquerydocs\`) as a resource instead of querying live.
6. **File transfer**: `ft*` control commands are SSH-only, but the classic
   ftkey/TCP data transfer works on beta15.1. Upload, download and delete
   were live-verified end-to-end on Linux through `ftinitupload` /
   `ftinitdownload` / `ftdeletefile`; the transfer port defaults to 30033.
   TS6 may evolve toward the S3/HTTP model (`s3ft` config group), so keep
   this behind the transfer abstraction and re-verify on newer betas.
