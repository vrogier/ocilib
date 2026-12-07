---
title: Authentication methods
navtitle: Authentication methods
part: 1
level: intermediate
oracle: 12.2
---

# Authentication methods

**Objectives** — by the end of this page you will be able to:

- explain what the authentication information object is and why it exists
- connect with credentials, external authentication, or administrative privileges
- describe middle-tier (proxy) authentication and when to use it
- describe token-based authentication (OAuth2 / IAM) and its version requirements
- predict which combinations the library rejects before any server round-trip

## The authentication information object

In OCILIB, everything a session needs to log on travels in one small object: the
**authentication information** object. User name and password, session mode
(standard, administrative, preliminary), proxy client identity, token material,
sharding keys — all of it is authentication or routing material, and all of it
lives on this one object.

The object is deliberately **write-only**: you create it on an environment,
populate it through setters, hand it to a connection or pool creation call, and
free it. There are no getters — nothing ever reads your secrets back.

Two properties make it easy to live with:

- **scalar values are retained copies** — memory you pass to a setter only needs
  to outlive the setter call, and the connection or pool copies the scalar
  material it needs at creation time. Free the object right after creation, or
  keep it and reuse it for any number of connections;
- **object references are retained borrowed references** — proxy connections,
  sharding keys and token callback context pointers are not owned by the
  authentication object. Keep them alive for the lifetime documented with the
  corresponding setter;
- **it carries its environment with it** — connection and pool creation derive
  the environment from the object, so it never appears in their parameter lists;
- **it can be cloned** — `OCI_AuthInfoClone` and the C++ copy constructor/`Clone()`
  independently copy scalar material such as credentials, modes and tokens. Proxy
  connections, sharding keys and token-callback context pointers remain borrowed
  references and must stay valid for operations performed through the clone.

| C function | C++ method | purpose |
|---|---|---|
| `OCI_AuthInfoCreate` | `AuthInfo` constructor | create the object on an environment |
| `OCI_AuthInfoFree` | destructor | release it |
| `OCI_AuthInfoClone` | copy constructor, `Clone()` | duplicate it independently |
| `OCI_AuthInfoSetCredentials` | `SetCredentials` | user name + password |
| `OCI_AuthInfoSetSessionMode` | `SetSessionMode` | administrative privileges, preliminary authentication |

## Scenario — password authentication (the default)

The everyday case: a database user and a password. The convenience constructor
covers it in C++; in C, one setter call:

:::sample
```c
OCI_AuthInfo *auth = OCI_AuthInfoCreate(env);
OCI_AuthInfoSetCredentials(auth, usr, pwd);

OCI_Connection *cn = OCI_ConnectionCreate(auth, db);
OCI_AuthInfoFree(auth);
```

```cpp
Connection con(AuthInfo(env, usr, pwd), db);
```
:::

## Scenario — external authentication

Oracle can authenticate against the operating system or a network service instead
of a password — the classic `connect /` of SQL*Plus. With no credentials at all,
the session is external: use an **empty** authentication object.

Combined with an administrative session mode, this yields the equivalent of
`connect / as sysdba` — the standard way to administer a local database:

:::sample
```c
/* connect / as sysdba — empty credentials + administrative mode */
OCI_AuthInfo *auth = OCI_AuthInfoCreate(env);
OCI_AuthInfoSetSessionMode(auth, OCI_SESSION_SYSDBA);

OCI_Connection *cn = OCI_ConnectionCreate(auth, db);
OCI_AuthInfoFree(auth);
```

```cpp
AuthInfo auth(env);
auth.SetSessionMode(Environment::SessionSysDba);
Connection con(auth, db);
```
:::

## Scenario — administrative connections

Administrative privileges (`SYSDBA`, `SYSOPER`, `SYSASM`, `SYSBKP`, `SYSDGD`,
`SYSKMT`, `SYSRAC`) are part of the logon ceremony itself — they are not a
property of an established session but a level you authenticate *at*. That is why
they live on the authentication object as the **session mode**.

| C constant | C++ enum | meaning |
|---|---|---|
| `OCI_SESSION_DEFAULT` | `Environment::SessionDefault` | standard session (the zero state — nothing to set) |
| `OCI_SESSION_SYSDBA` | `Environment::SessionSysDba` | SYSDBA administrative privilege |
| `OCI_SESSION_SYSOPER` | `Environment::SessionSysOper` | SYSOPER administrative privilege |
| `OCI_SESSION_SYSASM` | `Environment::SessionSysAsm` | SYSASM (ASM instances) |
| `OCI_SESSION_SYSBKP` | `Environment::SessionSysBkp` | SYSBACKUP privilege |
| `OCI_SESSION_SYSDGD` | `Environment::SessionSysDgD` | SYSDG (Data Guard) privilege |
| `OCI_SESSION_SYSKMT` | `Environment::SessionSysKmt` | SYSKM (key management) privilege |
| `OCI_SESSION_SYSRAC` | `Environment::SessionSysRac` | SYSRAC privilege |
| `OCI_SESSION_PRELIM_AUTH` | `Environment::SessionPreAuth` | preliminary authentication — for database startup |

The setter validates the bit combination immediately: the administrative
privileges are mutually exclusive — `SYSDBA|SYSOPER` fails on the spot instead of
at the server — and preliminary authentication requires a privilege bit.

!!! note "Preliminary authentication"
    `OCI_SESSION_PRELIM_AUTH` opens a *limited* session that can only start the
    database up — see [database administration](database-admin.html). It is always
    combined with an administrative privilege, typically `SYSDBA`.

## Scenario — proxy authentication (middle tier)

The classic n-tier problem: hundreds of end users share a handful of pooled
application-server connections, but the database must still know *who is really
there* — for auditing, for grants, for virtual private database policies.

Oracle's answer is proxy authentication: the application server authenticates
with **its own** credentials, then each lightweight session carries the identity
of the end user it serves. The end user needs no password at all — the proxy
user was granted the right to act on their behalf server-side
(`ALTER USER enduser GRANT CONNECT THROUGH appserver`).

The application server's credentials go in the usual setter; the end-user
identity goes in the proxy setters:

| C function | C++ method | purpose |
|---|---|---|
| `OCI_AuthInfoSetProxyClientName` | `SetProxyClientName` | end-user name |
| `OCI_AuthInfoSetProxyDistinguishedName` | `SetProxyDistinguishedName` | X.509 distinguished name |
| `OCI_AuthInfoSetProxyCertificate` | `SetProxyCertificate` | X.509 certificate (DER form) — deprecated by Oracle |
| `OCI_AuthInfoSetProxyInitialRoles` | `SetProxyInitialRoles` | roles activated for the client session — shared sessions only |
| `OCI_AuthInfoSetProxyConnection` | `SetProxyConnection` | multiplex on an existing application server connection |

:::sample
```c
/* application server session on behalf of end user "alice" */
OCI_AuthInfo *auth = OCI_AuthInfoCreate(env);
OCI_AuthInfoSetCredentials(auth, appserver_user, appserver_pwd);
OCI_AuthInfoSetProxyClientName(auth, OCI_TEXT("alice"));

OCI_Connection *cn = OCI_ConnectionCreate(auth, db);
OCI_AuthInfoFree(auth);
```

```cpp
AuthInfo auth(env, appserver_user, appserver_pwd);
auth.SetProxyClientName(OCI_TEXT("alice"));
Connection con(auth, db);
```
:::

The real power shows up with **session pools** — one pool, many users, full
per-user auditing. Oracle only supports proxy sessions on *heterogeneous* pools,
which inverts where the credentials live: create the session pool **without**
base credentials, then hand each checkout an authentication object carrying the
application server's credentials *plus* that checkout's end-user identity. See
[connection pooling](pooling-basics.html).

!!! tip "Shared sessions"
    `SetProxyConnection` goes one step further: the lightweight client session is
    multiplexed on an existing application server connection, sharing its physical
    connection instead of using its own. The proxy connection must be a regular
    standalone connection — not pooled, not itself shared — and the shared session
    cannot carry its own credentials, tokens or sharding keys. This is also the
    *only* configuration honoring initial client roles: Oracle ignores them on
    standalone and pooled proxy logons, so the library rejects the combination.

## Scenario — token authentication

Cloud deployments increasingly authenticate database users with tokens instead of
passwords: OAuth2 access tokens (Microsoft Entra ID) or Oracle Cloud
Infrastructure IAM tokens. The database validates the token against the identity
provider; no password ever exists.

| C function | C++ method | purpose |
|---|---|---|
| `OCI_AuthInfoSetBearerToken` | `SetBearerToken` | OAuth2 / Microsoft Entra ID bearer token |
| `OCI_AuthInfoSetIAMToken` | `SetIAMToken` | OCI IAM proof-of-possession token + PEM private key |
| `OCI_AuthInfoSetTokenCallback` | `SetTokenCallback` | renewal callback invoked when a fresh token is required |

Two token families are supported, each with its own minimum Oracle client version:

| token family | client version |
|---|---|
| OAuth2 / Entra ID **bearer** token | 19.16+ or 23ai+ — **not supported on 21c** |
| OCI IAM **proof-of-possession** token | 19.13+, 21.5+ (limited feature set) or 23ai+ |

The IAM private key is mandatory for proof-of-possession tokens — it is what
*proves* possession — and accepts either the full PEM content or just its base64
body (armor lines and whitespaces are stripped internally). Tokens are limited
to 16K bytes.

:::sample
```c
OCI_AuthInfo *auth = OCI_AuthInfoCreate(env);
OCI_AuthInfoSetBearerToken(auth, token);   /* no credentials — ever */

OCI_Connection *cn = OCI_ConnectionCreate(auth, db);
OCI_AuthInfoFree(auth);
```

```cpp
AuthInfo auth(env);
auth.SetBearerToken(token);
Connection con(auth, db);
```
:::

Tokens expire — sometimes within the hour. Rather than handing the library a
dying token, register a **renewal callback**: when a session pool needs a fresh
token (pool expansion, reconnection), the library invokes it with a
zero-initialized carrier structure, and the callback *points* it at the new
token (and, for IAM, the new private key). The values are retained as copies as soon as the
callback returns — they only need to stay valid for the duration of the call,
and sizes are optional for null-terminated strings:

:::sample
```c
void renew_token(void *ctx, OCI_AuthTokenRenewal *renewal)
{
    /* the token cache keeps the string alive — retained as a copy on return.
       Leave renewal->token unset if renewal cannot be performed */
    renewal->token = fetch_token_from_identity_provider(ctx);
}

OCI_AuthInfoSetTokenCallback(auth, renew_token, my_ctx);
```

```cpp
auth.SetTokenCallback([](TokenRenewal &renewal)
{
    try
    {
        renewal.SetToken(fetch_token_from_identity_provider());
    }
    catch (...)
    {
        // log/diagnose here; leaving the token unset reports renewal failure
    }
});
```
:::

The C++ callback type is a plain function pointer, like the HA/TAF and
notification callbacks. Capturing lambdas, bound member functions and stateful
function objects cannot be passed; use a non-capturing lambda or a free/static
function. It has no user-context parameter: application state must be reached
through static/global state or another mechanism owned by the application.

!!! warning "C++ renewal callbacks must not throw"
    The callback is invoked through a C/Oracle callback boundary. A C++ exception
    must never escape it: OCILIB does not catch it for you, and letting one cross
    the boundary is undefined behavior. Catch all exceptions inside the callback,
    perform any logging or diagnostics there, and leave the token unset when
    renewal cannot be performed.

!!! note "Renewal is a session-pool feature"
    Oracle only invokes token renewal when a session pool creates a new
    session — a callback set on authentication used for a *standalone*
    connection or a connection pool is rejected at creation time. The callback
    also requires an initial token on the same object. In C, the callback context
    is a retained borrowed reference and must remain valid for the pool's lifetime. The C++
    callback API intentionally has no context pointer.

!!! oracle "Version gates are checked client-side"
    Token support is validated against the runtime Oracle client version *before
    any server round-trip* — IAM tokens need 19.13+/21.5+/23ai+, bearer tokens
    need 19.16+ or 23ai+ and are *never* supported on a 21c client. On an older
    client the connection fails immediately with an OCILIB error, not an obscure
    server error. And tokens can never be combined with password credentials:
    they *are* the credential.

## Putting it together — the typical sequence

1. **Create the object on the environment** — it starts empty, meaning external
   authentication in the default session mode.
2. **Add exactly one authentication method** — credentials, token, or nothing
   (external). They are alternatives: the library rejects mixtures.
3. **Add modifiers if needed** — session mode for administrative work, proxy
   identity for middle tiers, sharding keys for shard routing.
4. **Create the connection or pool** — then free the object, or reuse it.

!!! tip "Hints"
    The most common mistake is mixing methods — a password *and* a token, or
    credentials on a shared proxy session. The library rejects these at creation
    time with a clear error, so prefer fixing the combination over debugging the
    server response. And remember the empty object is meaningful: it is how you
    say "external authentication" — `NULL` is not a valid authentication object.

## Try it yourself

1. Connect with `SYSDBA` mode (you need a privileged account) and query
   `select sys_context('userenv','sysdba') from dual` — expect `TRUE`.
2. Set up `ALTER USER … GRANT CONNECT THROUGH` on a sandbox and proxy-authenticate
   as another user — then inspect `sys_context('userenv','proxy_user')`.
3. Deliberately set both credentials and a token on the same object and observe
   the error you get — compare it with a server-side failure.

## Common pitfalls

- **Passing `NULL` instead of an empty object** — `NULL` is invalid input, not
  external authentication. Create the object and set nothing on it.
- **Freeing the object before creation** — values are copied at *creation* time;
  the object must still exist when you create the connection or pool.
- **Combining administrative privileges** — `SYSDBA` and `SYSOPER` are mutually
  exclusive; the setter rejects the combination immediately.
- **Token on the wrong client** — the library gates tokens by exact client
  version, and the two families differ: bearer tokens are the stricter one —
  a 21c client supports IAM tokens (limited) but *never* bearer tokens.
- **Proxy identity without credentials** — the mainstream proxy pattern needs the
  application server's credentials *plus* the client identity, not either alone.
- **Tokens or sharding keys with administrative modes** — only plain `SYSDBA`
  combines with them; preliminary authentication and the other administrative
  modes force a legacy logon path that cannot carry either.

## Recap

- One object carries all authentication material; it is write-only, copies
  everything internally, and can be reused or freed right after creation.
- Credentials, tokens and external authentication are mutually exclusive methods;
  session mode, proxy identity and sharding keys are modifiers.
- Invalid combinations are rejected before the server ever sees them.

**Next:** [connection attributes](connection-attrs.html) — tuning an established
session: caches, timeouts, trace fields.
