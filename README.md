# CAMS System — PoC B: Smart-Card Clinician Login Demonstrator

> **CAMS PoC v0.1, a single-host demonstrator.** Clinicians log in with a PIV smart card and a PIN
> instead of a username and password. The private key is generated on the card and never leaves it.

![Platform](https://img.shields.io/badge/platform-Windows%2010%20%7C%2011-0078D6)
![Language](https://img.shields.io/badge/C%2B%2B-20-00599C)
![Toolchain](https://img.shields.io/badge/MSVC-2022%20v143-5C2D91)
![Qt](https://img.shields.io/badge/Qt-6%20(LGPL%20base%20modules)-41CD52)
![OpenSSL](https://img.shields.io/badge/OpenSSL-3.5%20libcrypto-721412)
![Standard](https://img.shields.io/badge/PIV-NIST%20SP%20800--73--4-555555)
![Tests](https://img.shields.io/badge/tests-106%20passing-brightgreen)

---

## Contents

1. [Overview](#1-overview)
2. [What the demonstration shows](#2-what-the-demonstration-shows)
3. [Current architecture (PoC B)](#3-current-architecture-poc-b)
4. [Target architecture (Architecture A: a CAMS server in every clinic)](#4-target-architecture-architecture-a-a-cams-server-in-every-clinic)
5. [PoC B compared with Architecture A](#5-poc-b-compared-with-architecture-a)
6. [How it works](#6-how-it-works)
7. [Hardware and cards](#7-hardware-and-cards)
8. [Toolchain and dependencies](#8-toolchain-and-dependencies)
9. [Building and testing](#9-building-and-testing)
10. [Running the demo](#10-running-the-demo)
11. [Command-line reference](#11-command-line-reference)
12. [Login protocol](#12-login-protocol)
13. [Runtime data and logs](#13-runtime-data-and-logs)
14. [Security model and known limitations](#14-security-model-and-known-limitations)
15. [Repository layout](#15-repository-layout)
16. [Project history](#16-project-history)
17. [From PoC B to Architecture A: roadmap](#17-from-poc-b-to-architecture-a-roadmap)
18. [Documents in this repository](#18-documents-in-this-repository)

---

## 1. Overview

**CAMS** is a clinician authentication system: clinicians sign in at clinic workstations with a
PIN-protected smart card instead of a typed password. This repository holds **PoC B**, a small working
demonstrator built to show the core idea and to support funding. It makes no attempt to be a product.

PoC B has two sides. In real life they would sit on different, remote networks. Here they run side by
side on **one Windows host**:

| Side | Role | Window (Qt) | Command line |
|---|---|---|---|
| **Data Center** | Owns the root of trust, issues clinician cards, verifies every login | `cams_datacenter` | `cams_cardtool` |
| **Clinician station** | Where a clinician inserts the card and types the PIN | `cams_station` | `cams_station_cli` |

For the demonstration, the two windows are open next to each other. The audience watches a login happen
at the station, and the same attempt is verified and logged live in the Data Center window.

**Only one security property is implemented properly:** each card generates its own RSA-2048 key pair
on the chip, and the private key never leaves the card. Everything else (plain files, plain TCP, an
unencrypted root key) is deliberately simple. See [section 14](#14-security-model-and-known-limitations).

The full, production-oriented design is **Architecture A**
([`ARCHITECTURE/cams_poc_architecture_a.pdf`](ARCHITECTURE/cams_poc_architecture_a.pdf)). Sections
[4](#4-target-architecture-architecture-a-a-cams-server-in-every-clinic) and
[5](#5-poc-b-compared-with-architecture-a) describe it and set it against what PoC B implements.

---

## 2. What the demonstration shows

| Scenario | What the clinician station shows |
|---|---|
| Issued card, correct PIN | Green dialog **"Successfully logged in"** with the clinician's name; the status line reads `Logged in: <name>` |
| Card pulled out while logged in | **"Clinician logged out"**; back to `Insert your clinician card` |
| Wrong PIN | Red dialog **"Failed login Attempt"**: *Wrong PIN. X tries left.* |
| Clinician record set to `revoked` | Red: *This card has been revoked.* |
| Data Center window closed | Red: *The Data Center could not be reached.* |
| Blank, never-issued card | Red: *This card has not been issued.* |
| Card issued by some other CA | Red: *This card was not issued by CAMS.* |

After any failure the station waits until the card is removed and inserted again. It never re-prompts
for the PIN by itself, and it never retries a PIN on the card.

---

## 3. Current architecture (PoC B)

### 3.1 System view

```mermaid
flowchart LR
    subgraph HOST["One Windows 10/11 host"]
        direction LR
        subgraph DC["DATA CENTER side"]
            direction TB
            DCW["cams_datacenter (Qt window)<br/>Trust root · Issue a card · Verifier · Log"]
            CT["cams_cardtool (CLI)<br/>readers · status · rootinit · issue · selftest · serve"]
            VS["VerifierService + VerifierServer<br/>TCP 127.0.0.1:5050"]
            IS["IssuanceService"]
            FS[("C:\CAMS<br/>root · clinicians · certs · config · log<br/>C:\CAMS-backup\root")]
            OMNI["HID OMNIKEY 3121<br/>issuance reader"]
            DCW --> IS
            DCW --> VS
            CT --> IS
            CT --> VS
            IS --> FS
            VS --> FS
            IS -- "PC/SC" --> OMNI
        end
        subgraph ST["CLINICIAN STATION side"]
            direction TB
            STW["cams_station (Qt window)<br/>reader choice · status line · PIN dialog"]
            SCLI["cams_station_cli (CLI)<br/>readers · login"]
            LS["LoginService + StationSession<br/>+ ReaderWatch"]
            SLOG[("C:\CAMS-Station\log\station.log")]
            LEN["Lenovo USB Smartcard Keyboard<br/>login reader"]
            STW --> LS
            SCLI --> LS
            LS --> SLOG
            LS -- "PC/SC" --> LEN
        end
        LS -- "plain TCP, one JSON object per line<br/>challenge / login" --> VS
    end
    CARD["NXP J3R180 Java Card<br/>PivApplet 0.9.0 (PIV)<br/>RSA-2048 key in slot 9A"]
    OMNI -.- CARD
    LEN -.- CARD
```

The clinician station never reads or writes `C:\CAMS`. Everything it learns about a clinician comes
from the Data Center over the socket, exactly as it would if the two sides were on different machines.

### 3.2 Software layers

All four programs are thin front ends over one static library, **`cams_core`**. The windows contain no
logic of their own: they collect input, call a core service and display the result. A window and its
command-line twin therefore behave identically.

```mermaid
flowchart TB
    subgraph APPS["Programs"]
        A1["cams_datacenter"]
        A2["cams_cardtool"]
        A3["cams_station"]
        A4["cams_station_cli"]
    end
    subgraph SVC["cams_core services (C++ std + Qt Core / Qt Network)"]
        S1["issuance<br/>IssuanceService"]
        S2["verifier<br/>VerifierService · VerifierServer"]
        S3["station<br/>LoginService · StationSession"]
        S4["proto<br/>messages · framing · reason codes"]
        S5["records<br/>clinician JSON · certs"]
        S6["crypto<br/>root · card cert · verify · hash"]
        S7["log"]
    end
    subgraph PORT["Portable card stack (C++ std + winscard + OpenSSL only)"]
        P1["piv<br/>SELECT · VERIFY · CHANGE PIN · mgmt-key auth<br/>GENERATE · PUT/GET DATA · SIGN"]
        P2["tlv<br/>BER-TLV"]
        P3["apdu<br/>chaining · 61xx / 6Cxx · redacted logging"]
        P4["pcsc<br/>readers · connect · transactions · watch"]
    end
    A1 --> S1 & S2
    A2 --> S1 & S2
    A3 --> S3
    A4 --> S3
    S1 --> S5 & S6 & P1
    S2 --> S4 & S5 & S6
    S3 --> S4 & P1
    P1 --> P2 --> P3 --> P4
    P4 --> W["Windows PC/SC (winscard)"]
```

The bottom four modules (`pcsc`, `apdu`, `tlv`, `piv`) depend only on the C++ standard library,
winscard and OpenSSL. This is deliberate, so they can move to **pcsclite on Linux** with minimal work. The
higher modules also use Qt Core (JSON, files) and Qt Network (TCP).

| Module | Responsibility |
|---|---|
| `pcsc` | Reader discovery, card-presence monitoring (`SCardGetStatusChange`), connect, `SCardBeginTransaction`/`EndTransaction`, transmit |
| `apdu` | Short APDUs, command chaining for data > 255 bytes, `61 XX` GET RESPONSE, `6C XX` re-send, logging with PIN data redacted |
| `tlv` | BER-TLV encode/decode (1-, 2- and 3-byte lengths) |
| `piv` | The PIV operations of NIST SP 800-73-4 used by the demo |
| `crypto` | Root generation, card-certificate building, signature and chain verification, SHA-256, randomness |
| `records` | Clinician JSON records, certificate PEM files, username uniqueness |
| `issuance` | The full card-issuance sequence in one PC/SC transaction |
| `proto` | Login protocol messages, line framing and reason codes |
| `verifier` | Data Center login checks and nonce store, plus a Qt TCP server |
| `station` | Station login logic and the login window's state machine |
| `log` | Shared-access, line-per-event log files that never abort an operation |

---

## 4. Target architecture (Architecture A: a CAMS server in every clinic)

The complete proposal is in
**[`ARCHITECTURE/cams_poc_architecture_a.pdf`](ARCHITECTURE/cams_poc_architecture_a.pdf)**. In summary:

> Clinicians sign in at dedicated workstations that are not domain-joined. A CAMS server on our own
> mini-PC in the clinic authenticates them locally and syncs with our datacenter, so an Internet outage
> does not stop the clinic. C++ throughout.

```mermaid
flowchart LR
    subgraph CLINIC["THE CLINIC"]
        direction LR
        subgraph WS["Clinician workstation (not domain-joined)"]
            direction TB
            C1["HID Crescendo 4000 card<br/>PIN, key pair, our certificate"] --> C2["HID OMNIKEY 3121<br/>contact reader, CCID"]
            C2 --> C3["CAMS agent<br/>background service, plain C++"]
            C3 --> C4["CAMS logon tile<br/>Windows credential provider, plain C++"]
            C4 --> C5["Windows signs the clinician in<br/>(OPEN: local account vs. domain session)"]
            C6["Status window (Qt)<br/>shift and card state"]
            C7["Pull the card out: the session locks"]
        end
        subgraph SRV["CAMS server: our mini-PC, Infineon discrete TPM"]
            direction TB
            S1["Front door<br/>gRPC over mutual TLS"]
            S2["Card checker<br/>local copy of the chain"]
            S3["Shift assignment<br/>card bound to a clinician for 4 to 8 h"]
            S4["Policy<br/>from directory groups"]
            S5[("Credential vault<br/>SQLite + SQLCipher, key in TPM")]
            S6["Sync agent"]
            S7["Audit trail<br/>chained, buffered offline"]
            S8["Key custody<br/>keys sealed in TPM"]
            S9["Directory reader<br/>LDAP, read only"]
            S10["Offline limit<br/>(OPEN)"]
        end
        DCTRL["Clinic Domain Controller<br/>theirs, untouched"]
        REG["Regular domain-joined workstations<br/>nothing of ours"]
        C3 -- "clinic LAN" --> S1
        S9 -- "LDAP read only" --> DCTRL
        REG --> DCTRL
    end
    subgraph DCN["OUR DATACENTER: Windows Server 2025, TPM root of trust"]
        direction TB
        subgraph CEN["Central service, C++"]
            D1["Card and revocation registry"]
            D2[("Master credential vault<br/>SQLCipher, key in server TPM")]
            D3["Sync endpoint<br/>never in the sign-in path"]
            D4["Central audit<br/>verifies each clinic's chain"]
        end
        subgraph ISS["Card issuance: offline"]
            I1["Card preparation<br/>on-card key pair, cert, clinic, PIN"]
            I2["Certificate root<br/>key never leaves TPM / HSM"]
        end
    end
    S6 -- "sync over FortiGate IPsec site-to-site" --> D3
    ISS -. "cards carried to the clinic by hand" .-> C1
```

### 4.1 Components of Architecture A

**The clinician workstation** (dedicated: bedside kiosk, examination room, doctor's office; not domain-joined)

| Component | Description |
|---|---|
| HID Crescendo 4000 card | PIN protected; carries a key pair and our certificate |
| HID OMNIKEY 3121 | Contact reader, CCID |
| CAMS agent | Background service in plain C++. It owns the reader, asks the card to sign, talks to the clinic's CAMS server over the LAN, holds the returned credential in memory and watches for card removal |
| CAMS logon tile | A Windows **credential provider** in plain C++. It is the part shown on the Windows sign-in screen: it takes the PIN and hands Windows the credential. Qt cannot be used here |
| Windows sign-in | **Open question:** because the machine is not domain-joined, either it signs in to a local account, or it opens a session on a domain-joined workstation with the clinician's credential |
| Status window (Qt) | Shift and card state, inside the user's session. The only Qt component on the workstation |
| Card removal | Pulling the card out locks the session |

**The CAMS server** (our own mini-PC in the clinic; not joined to the clinic's domain; Infineon discrete TPM, so a copy of its disk is useless elsewhere)

| Component | Description |
|---|---|
| Front door | gRPC over **mutual TLS** on the clinic LAN; the only way in |
| Card checker | Verifies the card against our root, using a local copy of the chain |
| Shift assignment | Binds a card to a clinician for four to eight hours, then releases it |
| Policy | Decides who may do what, from the directory groups read at the clinic |
| Credential vault | SQLite with **SQLCipher**, key in the Infineon TPM; sign-in works with the Internet down |
| Sync agent | Credentials both ways; cards and revocations in; audit out |
| Audit trail | Chained; kept locally when offline, sent when the link returns |
| Key custody | Vault and audit keys sealed in the TPM |
| Directory reader | Reads the clinic's own Domain Controller over LDAP, read only, no Internet needed |
| Offline limit | **Open question:** how long the clinic may run on its last revocation list |

**The clinic's existing estate**: the clinic Domain Controller stays theirs and untouched. Nothing is
installed on it and nothing is written to it. Regular domain-joined workstations keep signing in as
they do today.

**Our datacenter** (Windows Server 2025 Datacenter, with its TPM as the root of trust)

| Component | Description |
|---|---|
| Card and revocation registry | Which cards exist, which clinic each belongs to, which are revoked |
| Master credential vault | SQLite with SQLCipher, key in the server TPM; refills a replacement mini-PC |
| Sync endpoint | The only thing a clinic talks to, and only for sync. **Never in the sign-in path** |
| Central audit | Receives each clinic's chained trail and checks that it is unbroken |
| Card preparation (offline) | The card makes its own key pair; we sign its certificate, write in its clinic and set the PIN |
| Certificate root (offline) | The signing key never leaves the TPM; an HSM is the production answer |

**Clinic to datacenter link**: FortiGate IPsec site-to-site VPN, used only for sync. Cards are carried to
the clinic by hand.

---

## 5. PoC B compared with Architecture A

### 5.1 The main structural difference

Architecture A has **three tiers**: workstation, clinic CAMS server and central datacenter. Sign-in is
decided **inside the clinic**, and the datacenter is never in the sign-in path.

PoC B **collapses this to two processes on one host**. Its "Data Center" combines two Architecture A
roles:

- the datacenter's **card issuance** and **card registry**, and
- the clinic CAMS server's **front door** and **card checker**, which verify each login.

So PoC B's `cams_datacenter` is best read as *Architecture A's datacenter and clinic server folded into
one program*, and `cams_station` as *a visible, windowed stand-in for the CAMS agent and the logon
tile*. The cryptographic core is the same: an on-card key pair, a certificate chained to our root, and
a fresh challenge signed by the card.

### 5.2 Component-by-component mapping

| Architecture A | PoC B (this repository) | Status |
|---|---|---|
| HID Crescendo 4000 card | NXP J3R180 Java Card with PivApplet 0.9.0 (PIV) | **Equivalent principle.** On-card RSA-2048 key, PIN-gated signing. PoC B uses only standard PIV commands, so it should carry to other PIV-compliant cards; the Crescendo 4000 needs validation |
| HID OMNIKEY 3121 at the workstation | Lenovo USB Smartcard Keyboard reader at the station; OMNIKEY 3121 used for issuance | **Equivalent.** Any PC/SC reader works |
| CAMS agent (service; owns the reader, asks the card to sign, holds the credential, watches removal) | `LoginService` + `ReaderWatch` running inside `cams_station` | **Partial.** Same card logic and removal detection, but in-process, not a Windows service, and no credential is handed to Windows |
| CAMS logon tile (credential provider) | `cams_station` Qt window with a modal PIN dialog | **Simulated.** Not a credential provider; does not appear on the Windows sign-in screen |
| Windows signs the clinician in | Green "Successfully logged in" dialog, `Logged in: <name>` | **Simulated.** No Windows session is created |
| Pull the card out, the session locks | Card removal shows "Clinician logged out" | **Simulated** (no OS lock) |
| Status window (Qt) | The station's status line | **Partial** (card state only; no shifts) |
| CAMS server on a mini-PC with Infineon TPM | No separate server; the verifier runs inside `cams_datacenter` / `cams_cardtool serve` | **Not present** as a tier |
| Front door: gRPC over mutual TLS | Plain TCP, one UTF-8 JSON object per line, bound to 127.0.0.1:5050 | **Simplified.** Same request/response roles (challenge, login), no transport security |
| Card checker (local copy of the chain) | `VerifierService`: certificate chained to our root and within validity; card record exists and is `active`; signature over a single-use 60-second nonce | **Implemented** |
| Shift assignment | — | Not implemented |
| Policy (from directory groups) | Only the record `status` (`active` / `revoked` / `superseded`) | Minimal |
| Credential vault (SQLCipher, key in TPM) | Plain JSON files in `C:\CAMS\clinicians\` (the clinician password is stored in plain text) | **Simplified** |
| Sync agent / sync endpoint / FortiGate IPsec | — (single host, shared folder not needed: the station never touches `C:\CAMS`) | Not implemented |
| Audit trail (chained) / central audit | Plain line-per-event logs `datacenter.log` and `station.log`; APDUs logged with PIN data redacted | **Simplified** (no chaining, no integrity) |
| Key custody (TPM-sealed keys) | Root key as an **unencrypted** PKCS#8 PEM file | **Deliberately insecure** |
| Directory reader (LDAP, read only) and clinic Domain Controller | Identity comes from the issued record (name, username, clinic) | Not implemented |
| Offline limit (open question) | Not applicable (no offline mode) | — |
| Datacenter on Windows Server 2025 with TPM | Windows 10 Enterprise 22H2 desktop (also documented for Windows 11 IoT Enterprise LTSC) | Simplified |
| Card and revocation registry | `clinicians\<cardId>.json` with `status`; revocation by editing the file by hand | **Simplified** |
| Card preparation (offline) | `IssuanceService`: on-card key generation, root-signed certificate written to the card, clinic in the subject, PIN changed, end-to-end self-test | **Implemented** |
| Certificate root (TPM / HSM) | RSA-3072 self-signed root in `C:\CAMS\root\`, copied to `C:\CAMS-backup\root\` | **Implemented** (file-based) |
| Cards carried to the clinic by hand | Same host; the card simply moves from the OMNIKEY to the Lenovo reader | Equivalent |

### 5.3 What carries forward into Architecture A

- **The portable card stack** (`pcsc`, `apdu`, `tlv`, `piv`): standard C++, PC/SC and OpenSSL only.
  It is the natural core of the future CAMS agent, the card checker and the issuance station.
- **The issuance sequence** (section 6.2): on-card key generation, certificate profile, PIN change,
  self-test and read-back check. This is exactly Architecture A's "card preparation" step.
- **The challenge-response semantics**: single-use, short-lived nonces, the ordered refusal reasons
  and the chain check against our root. Only the transport changes (gRPC over mTLS instead of
  line-JSON over plain TCP).
- **The PKI shape**: a self-signed root plus per-card end-entity certificates with
  `clientAuth`, identified by the SHA-256 of the card's public key. The root key moves from a PEM file
  into a TPM, then an HSM.
- **The UI-has-no-logic rule**: the same services can sit behind a credential provider, a service or
  a Qt status window.

---

## 6. How it works

### 6.1 Transactions

Every operation that needs more than one card command runs inside a single PC/SC transaction
(`SCardBeginTransaction` … `SCardEndTransaction(SCARD_LEAVE_CARD)`). This gives the program exclusive
use of the card, so Windows smart-card services and other applications cannot interleave commands.

### 6.2 Root of trust and card issuance

The Data Center is a small **certificate authority**. `rootinit` (or *Create root* in the window) creates:

- an **RSA-3072** key (`root-key.pem`, unencrypted PKCS#8) and
- a self-signed X.509 v3 certificate `CN=CAMS Demo Root CA, O=CAMS Demo`, valid for 10 years,
  `basicConstraints CA:TRUE` and `keyUsage keyCertSign, cRLSign`, signed with SHA-256.

The root is copied to `C:\CAMS-backup\root\` and is never silently replaced: replacing it makes every
card issued so far untrusted.

Issuance (`IssuanceService`) runs as **one PC/SC transaction**:

```mermaid
sequenceDiagram
    autonumber
    participant DC as Data Center (IssuanceService)
    participant Card as Card (PIV applet)
    DC->>DC: Load root, validate inputs, check username is unique
    DC->>Card: SELECT PIV applet
    DC->>Card: PIN tries query (no PIN sent), abort if blocked
    DC->>Card: Card management key mutual auth (9B, 3DES), one attempt
    DC->>Card: GENERATE RSA-2048 in slot 9A
    Card-->>DC: Public key (modulus, exponent), private key stays on chip
    DC->>DC: Build card ID = SHA-256(SPKI) and a root-signed certificate
    DC->>Card: PUT DATA certificate (5F C1 05), command chaining
    DC->>Card: VERIFY current PIN, then CHANGE PIN to the new PIN
    DC->>Card: VERIFY new PIN, SIGN a fresh nonce
    DC->>DC: Verify signature and certificate chain (self-test)
    DC->>Card: GET DATA certificate, require byte equality
    DC->>DC: Write the certificate PEM and the clinician JSON record, log success
```

If any step after PUT DATA fails, the tool reports exactly what is now on the card: a new key and
certificate are present, and whether the PIN was changed.

The **card certificate** is X.509 v3: subject `CN=<name>, O=<clinic>, UID=<username>`, issued by the root,
valid for 365 days, `CA:FALSE`, `keyUsage digitalSignature`, `extendedKeyUsage clientAuth`, with subject
and authority key identifiers, signed with SHA-256.

### 6.3 A login, step by step

```mermaid
sequenceDiagram
    autonumber
    actor Clin as Clinician
    participant ST as cams_station (StationSession / LoginService)
    participant Card as Card (PIV)
    participant VF as Data Center (VerifierService)
    Clin->>ST: Inserts card (ReaderWatch detects it)
    ST->>Clin: "Enter your card PIN" (6 to 8 digits)
    Clin->>ST: PIN, OK
    ST->>Card: Begin transaction, SELECT
    ST->>Card: GET DATA certificate
    Note over ST: absent: no_certificate
    ST->>VF: challenge request (10 s timeout)
    VF-->>ST: nonce = 32 random bytes, expires in 60 s
    Note over ST: failure: datacenter_unreachable
    ST->>Card: VERIFY PIN (once, never retried)
    Note over ST: 63 CX: wrong_pin (X tries left) · 69 83: pin_blocked
    ST->>Card: SIGN EMSA-PKCS1-v1_5(SHA-256(nonce)) with key 9A
    Card-->>ST: RSA-2048 signature
    ST->>VF: login request (certificate, nonce, signature)
    VF->>VF: well-formed? nonce known, unexpired (consumed)? cert chains to root and valid?<br/>record exists? status active? signature valid?
    VF-->>ST: ok + name, username, clinic, cardId, or ok:false + reason
    ST->>Clin: Green "Successfully logged in" or red "Failed login Attempt" + reason
    Clin->>ST: Removes card
    ST->>Clin: "Clinician logged out"
```

The private key never leaves the card. The verifier proves possession of the card (signature over a
fresh nonce) and knowledge of the PIN (the card refuses to sign without it). It then checks that our
root issued the card and that the card's record is still active.

### 6.4 The station's state machine

`StationSession` drives the window: **Waiting** → card inserted → **PinEntry** → OK → **LoggingIn** →
**LoggedIn**, or after a failure **AwaitRemoval**, where the card must be removed and reinserted. Cancel
returns to waiting without any attempt. A card that is already present when the window opens must be
reinserted. Removing the card during a login is handled explicitly. The login itself runs on a worker
thread through QtConcurrent, behind a busy indicator, so the window never freezes.

---

## 7. Hardware and cards

| Item | Used for | Notes |
|---|---|---|
| HID OMNIKEY CardMan 3121 | Data Center issuance reader | USB CCID; PC/SC name contains `OMNIKEY` |
| Lenovo USB Smartcard Keyboard | Clinician station reader | PC/SC name contains `Lenovo` |
| NXP J3R180 Java Card | Clinician card | Runs **PivApplet 0.9.0**, an open-source PIV applet |

**PIV** (Personal Identity Verification, NIST SP 800-73-4) is the US government standard for identity
cards. PoC B uses slot **9A** (PIV Authentication key) and its certificate object (`5F C1 05`).

Factory defaults on the demo cards: PIN `123456`, PUK `12345678`, card management key (9B)
`010203040506070801020304050607080102030405060708`, algorithm 3DES (`03`). These are the applet's
well-known defaults. At issuance the clinician's PIN replaces the default.

**Card-safety rules enforced by the code**

- It talks **only** to the PIV applet (AID `A0 00 00 03 08 00 00 10 00 01 00`). It never selects the
  card manager and never sends GlobalPlatform commands.
- It never retries a failed VERIFY. On `63 CX` it stops and reports X tries left. It never sends RESET
  RETRY COUNTER.
- It makes one card-management-key authentication attempt per operation.
- PIN data in INS `20` / `24` is replaced with `<redacted>` in every log.

---

## 8. Toolchain and dependencies

| Component | Version used | Purpose |
|---|---|---|
| Windows | 10 Enterprise 22H2 x64 (development); 11 IoT Enterprise LTSC documented | Host OS |
| MSVC | Visual Studio 2022 Build Tools, toolset v143 | C++20 compiler |
| Windows SDK | 10.0.26100.0 | `winscard` (PC/SC) |
| CMake | ≥ 3.21 (built with 3.28) | Build system, presets, CTest |
| Qt 6 | 6.11.2, MSVC 2022 64-bit; **Core, Gui, Widgets, Concurrent, Network only** | Windows, background work, TCP, JSON |
| OpenSSL | 3.5 (3.5.9), **libcrypto only** | Keys, certificates, hashing, RNG, signatures |

Qt is used only through its LGPL base modules, linked dynamically. Qt HTTP Server and other non-LGPL
modules are deliberately excluded. OpenSSL is used only through non-deprecated 3.x APIs, with every
object owned by an RAII `std::unique_ptr` wrapper.

Compiler settings: C++20, `/permissive- /utf-8 /W4 /EHsc`, `UNICODE`/`_UNICODE`. The build is free
of compiler warnings at `/W4`.

---

## 9. Building and testing

### 9.1 Prerequisites

1. Git for Windows.
2. Visual Studio 2022 Build Tools with *MSVC v143 x64/x86*, a *Windows 11 SDK* and *C++ CMake tools*.
3. CMake ≥ 3.21 on `PATH`.
4. Qt 6.11.2 *MSVC 2022 64-bit* (e.g. `C:\Qt\6.11.2\msvc2022_64`), with its `bin` on `PATH`.
5. OpenSSL 3.5 full Win64 installer from slproweb.com (not the *Light* edition) into
   `C:\Program Files\OpenSSL-Win64`, with DLLs copied to its own `bin` directory.
6. Environment variables:
   - `CMAKE_PREFIX_PATH` = `C:\Qt\6.11.2\msvc2022_64`
   - `OPENSSL_ROOT_DIR` = `C:\Program Files\OpenSSL-Win64`

Step-by-step instructions with screenshots are in the
[CAMS Demo Guide](__DOCS__/CAMS-Demo-Guide-v3.0.docx).

### 9.2 Build and test

```bash
cmake --preset msvc                          # Visual Studio 17 2022, x64, into ./build
cmake --build --preset release               # or --preset debug
ctest --preset release --output-on-failure
```

Executables land in `build/bin/Release/`. `libcrypto-3-x64.dll` is copied next to each one after the
build. Qt DLLs are found through `PATH`. There is no installer: the programs run from that folder.

### 9.3 Automated tests

`core_tests` is a self-contained test program registered with CTest. It uses a **software PIV card**
and **software keys**, so no reader or card is needed. **106 tests, all passing.**

| Area | Tests | Covers |
|---|---:|---|
| `apdu` | 11 | Chaining, `61 XX` / `6C XX`, T=0 handling, redacted logging |
| `tlv` | 8 | BER-TLV lengths and parsing |
| `piv` | 14 | Every PIV operation against the software card |
| `mgmt key`, `admin key` | 9 | 3DES / AES mutual authentication, key file handling |
| `crypto` | 10 | Root and card certificates, chain and validity checks, signatures |
| `records`, `root store`, `root status`, `card status` | 9 | Record files, uniqueness, root persistence |
| `readers` | 3 | `--reader` selection rules |
| `proto` | 6 | Message encoding/decoding and framing |
| `verifier` | 12 | Success and **every refusal reason**, nonce expiry and single use |
| `login` | 7 | `LoginService` outcomes: wrong PIN, blocked, no certificate, unreachable, … |
| `loopback` | 1 | A full login over a real TCP socket on 127.0.0.1 |
| `station`, `station text` | 15 | The window's state machine and the reason-to-text mapping |
| `log` | 1 | Log line format |

---

## 10. Running the demo

1. **Check the readers.** Inserting a card should flip its line to *card present*.
   ```bash
   cams_cardtool readers
   cams_station_cli readers
   ```
2. **Start the Data Center.** Open `cams_datacenter`. The verifier starts with the window and listens
   on `127.0.0.1:5050`.
3. **Create the root (once).** In *Trust root* press **Create root**, or run `cams_cardtool rootinit`.
   On the first issuance, `C:\CAMS\config\card-admin-key.txt` is created with the default management key.
4. **Issue a card.** Put a blank card in the OMNIKEY reader. In *Issue a card*, choose the reader and
   press **Refresh**. Fill in full name, username, password and clinic (default `CLINIC-DEMO-01`), the
   current PIN (`123456` on a new card) and the new PIN twice, then press **Issue**. A progress bar
   shows each step. Alternatively:
   ```bash
   cams_cardtool issue --reader OMNIKEY --name "Jane Example" --username jexample \
                       --password Demo-Pass-1 --pin 246810
   cams_cardtool selftest --reader OMNIKEY --pin 246810     # prints PASS or FAIL
   ```
5. **Log in.** Open `cams_station` beside the Data Center window. The Lenovo reader is preselected.
   Insert the card, type the PIN and watch both windows. From the command line:
   ```bash
   cams_station_cli login --reader Lenovo --pin 246810
   ```
6. **Show the refusals** (see [section 2](#2-what-the-demonstration-shows)):
   - *Revoked*: in `C:\CAMS\clinicians\<cardId>.json` change `"status": "active"` to `"revoked"`.
     The change applies immediately, with no restart. Change it back to restore the card.
   - *Data Center unreachable*: close `cams_datacenter`.
   - *Not issued*: insert a blank card.
   - *Wrong PIN*: type a wrong PIN once. **Each wrong PIN consumes a real card retry.**

---

## 11. Command-line reference

Every card command takes `--reader <case-insensitive substring>`. It is an error if the substring matches
zero readers or more than one. If `--reader` is omitted and exactly one reader holds a card, that reader
is used. Exit code `0` means success. On failure the exit code is non-zero and a one-line reason,
including any status word, is printed.

### `cams_cardtool` (Data Center)

| Command | Description |
|---|---|
| `readers` | List readers and whether each holds a card |
| `status --reader R` | SELECT; PIN tries left; subject and serial of the 9A certificate, or `none` |
| `rootinit [--force]` | Create the root CA (refuses to overwrite without `--force`) |
| `issue --reader R --name N --username U --password P --pin NEW [--current-pin 123456] [--clinic CLINIC-DEMO-01] [--replace]` | Issue a card; `--replace` marks the username's previous active record `superseded` |
| `selftest --reader R --pin PIN` | Verify the card certificate against the root, sign a fresh nonce on the card, verify it; PASS / FAIL |
| `serve [--bind 127.0.0.1] [--port 5050]` | Run the verifier without the window until Ctrl+C |

### `cams_station_cli` (Clinician station)

| Command | Description |
|---|---|
| `readers` | List readers and whether each holds a card |
| `login --reader R --pin PIN [--host 127.0.0.1] [--port 5050]` | One login. On success prints name, username, clinic and card ID; on failure the reason code and, for a wrong PIN, the tries left |

---

## 12. Login protocol

Plain TCP, UTF-8, **one JSON object per line** in each direction. A connection may carry several
request/reply pairs. Binary values are Base64.

| Request | Reply |
|---|---|
| `{"v":1,"op":"challenge"}` | `{"v":1,"ok":true,"nonce":"<base64, 32 bytes>","expiresIn":60}` |
| `{"v":1,"op":"login","cert":"<base64 DER>","nonce":"<base64>","signature":"<base64>"}` | `{"v":1,"ok":true,"name":"…","username":"…","clinic":"…","cardId":"…"}` or `{"v":1,"ok":false,"reason":"<reason>"}` |

Nonces are held in memory, valid for 60 seconds and **single-use**: any login attempt consumes its
nonce, whatever the outcome. The signed message is the 32 raw nonce bytes (RSA PKCS#1 v1.5, SHA-256).

### Reason codes

| Code | Raised by | Meaning | Station text |
|---|---|---|---|
| `malformed` | Verifier | Request not well-formed | The login could not be completed. |
| `unknown_nonce` | Verifier | Nonce never issued or already used | The login could not be completed. |
| `expired_nonce` | Verifier | Nonce older than 60 s | The login could not be completed. |
| `cert_not_trusted` | Verifier | Certificate not issued by our root or outside its validity | This card was not issued by CAMS. |
| `unknown_card` | Verifier | No record for the card ID | This card is not registered. |
| `card_not_active` | Verifier | Record status is not `active` | This card has been revoked. |
| `bad_signature` | Verifier | Signature does not verify | The login could not be completed. |
| `no_card` | Station | No card in the reader | The login could not be completed. |
| `no_certificate` | Station | Card holds no 9A certificate | This card has not been issued. |
| `datacenter_unreachable` | Station | Challenge request failed (10 s timeout) | The Data Center could not be reached. |
| `wrong_pin` | Station | `63 CX` from VERIFY | Wrong PIN. X tries left. |
| `pin_blocked` | Station | `69 83` from VERIFY | This card's PIN is blocked. |
| `card_error` | Station | Any other card failure (status word included in the log) | The login could not be completed. |
| `internal_error` | Verifier | Checks could not be completed (e.g. a corrupt record file) | The login could not be completed. |
| `invalid_pin` | Station | PIN not 6 to 8 digits; nothing sent to the card | The login could not be completed. |
| `invalid_address` | Station | Malformed Data Center address; nothing sent to the card | The login could not be completed. |

---

## 13. Runtime data and logs

Runtime data is **never** written into the repository.

**Data Center**: `C:\CAMS\` (directories are created on first use)

```
C:\CAMS\
  root\root-key.pem            RSA-3072 root key (unencrypted PKCS#8; demo only)
  root\root-cert.pem           self-signed root certificate
  config\card-admin-key.txt    "<alg> <hex key>", e.g. "03 0102…0708" (never overwritten)
  clinicians\<cardId>.json     one record per issued card
  certs\<cardId>.pem           the card certificate
  log\datacenter.log
C:\CAMS-backup\root\           copy of the root
```

Clinician record (`<cardId>` = lowercase hex SHA-256 of the card key's DER SubjectPublicKeyInfo):

```json
{
  "schema": 1, "cardId": "…", "name": "Jane Example", "username": "jexample", "password": "…",
  "clinic": "CLINIC-DEMO-01", "certSerial": "…", "notBefore": "…Z", "notAfter": "…Z",
  "issuedAt": "…Z", "reader": "OMNIKEY CardMan 3x21 0", "status": "active"
}
```

`status` is `active`, `revoked` (set by hand) or `superseded` (set by `issue --replace`).

**Clinician station**: `C:\CAMS-Station\log\station.log` only.

**Log format** (both sides): `<ISO-8601 UTC> <LEVEL> <component> <message>`, one line per event. Files
are opened per write with shared read/write access, so several programs can log at once. A logging
failure never aborts an operation. Every APDU is logged as header, Lc and SW, with PIN data redacted.

---

## 14. Security model and known limitations

> **PoC B is a functional demonstrator and must not be used in production.**

**Implemented properly**

- Each card generates its **own RSA-2048 key pair on the chip**; the private key never leaves the card,
  and nobody, including the Data Center, can obtain it.
- Login is a **challenge-response**: the card signs a fresh, single-use, 60-second nonce only after the
  correct PIN, and the verifier checks the signature, the certificate chain to our root and its validity,
  and the card's record status.
- Card-safety discipline: PIV applet only, no PIN retries, one management-key attempt, PIN redaction in
  logs, PC/SC transactions around every multi-command operation.

**Deliberately left out, and where Architecture A addresses them**

| PoC B shortcut | Architecture A answer |
|---|---|
| Unencrypted TCP between station and Data Center | gRPC over mutual TLS; IPsec site-to-site for sync |
| Root key in an unprotected PEM file | Root key in a TPM; HSM for production |
| Clinician records (including password) as plain JSON | SQLCipher vaults with TPM-sealed keys |
| Revocation by hand-editing a file | Card and revocation registry, synced to every clinic |
| Plain log files | Chained, tamper-evident audit trail with central verification |
| No PIN unblock, no card lifecycle management | Card preparation and registry at our datacenter (lifecycle details still to be specified) |
| No Windows sign-in | CAMS logon tile (credential provider) + CAMS agent |
| No directory integration | Read-only LDAP to the clinic Domain Controller |
| 3DES card management key at its factory default | Not covered by Architecture A; per-card management keys are recommended |

---

## 15. Repository layout

```
CAMS_System_PocB/
├── README.md                          this document
├── CLAUDE.md                          engineering brief v3.1 (requirements, milestones, rules)
├── CMakeLists.txt                     top-level build
├── CMakePresets.json                  msvc configure preset; debug / release build presets; release test preset
├── ARCHITECTURE/
│   └── cams_poc_architecture_a.pdf    full target architecture (Architecture A)
├── __DOCS__/
│   └── CAMS-Demo-Guide-v3.0.docx      architecture, toolchain and setup guide for this PoC
├── libs/cams_core/                    static library shared by all programs
│   ├── include/cams/*.h               public headers
│   └── src/*.cpp                      implementation (one responsibility per file)
├── tools/cams_cardtool/               Data Center CLI
├── tools/cams_station_cli/            Clinician station CLI
├── apps/cams_datacenter/              Data Center window: Trust root, Issue a card, Verifier, Log
├── apps/cams_station/                 Clinician login window: card watcher, PIN and result dialogs
└── tests/                             core_tests (software PIV card, software keys, loopback)
```

Code conventions: C++20, namespace `cams`, `using Bytes = std::vector<std::uint8_t>`; errors as
exceptions (`cams::CardError` carrying the status word, `cams::CryptoError`, `cams::Error`); RAII for
every `SCARDCONTEXT`, `SCARDHANDLE`, transaction and OpenSSL object; no raw `new`/`delete`; no global
mutable state; UTF-8 internally, wide strings only at the Win32 boundary.

---

## 16. Project history

| Milestone | Delivered |
|---|---|
| **M1** | Scaffold; PC/SC, APDU and TLV plumbing; `cams_cardtool readers` / `status` |
| **M2** | Crypto, records, PIV issuance operations, `IssuanceService`; `rootinit`, `issue`, `selftest` |
| **M3** | `cams_datacenter` window, card and root status services, logger sink |
| **M4** | Login protocol, `VerifierService` + TCP server, `cams_cardtool serve`, `LoginService`, `cams_station_cli` |
| **M5** | `cams_station` clinician login window: card monitoring, PIN dialog, result dialogs, logout |

---

## 17. From PoC B to Architecture A: roadmap

A suggested order, reusing as much of PoC B as possible:

1. **Split the verifier out of the Data Center** into a standalone *CAMS server* process, so issuance
   and verification become separate tiers as in Architecture A.
2. **Secure the transport**: replace line-JSON over TCP with gRPC over mutual TLS, keeping the same
   challenge/login semantics and reason codes.
3. **Protect keys**: move the root key and the server keys into the TPM (then an HSM for the root), and
   move records into SQLCipher vaults with TPM-sealed keys.
4. **Windows integration**: turn `LoginService` + `ReaderWatch` into the *CAMS agent* service and build
   the *CAMS logon tile* credential provider. Resolve the open question of a local account versus a
   session on a domain-joined workstation.
5. **Clinic features**: shift assignment, policy from read-only LDAP groups, chained audit trail.
6. **Datacenter**: card and revocation registry, master vault, sync endpoint over FortiGate IPsec,
   central audit verification. Decide the *offline limit*.
7. **Hardware**: validate the PIV stack on the HID Crescendo 4000 and introduce per-card management keys.
8. **Portability**: the card stack already avoids Qt and Windows-specific APIs beyond winscard, so it can
   move to pcsclite on Linux if the clinic server platform requires it.

---

## 18. Documents in this repository

| Document | Description |
|---|---|
| [`ARCHITECTURE/cams_poc_architecture_a.pdf`](ARCHITECTURE/cams_poc_architecture_a.pdf) | **Architecture A**, the complete target architecture proposal: a CAMS server in every clinic, synced with our datacenter |
| [`__DOCS__/CAMS-Demo-Guide-v3.0.docx`](__DOCS__/CAMS-Demo-Guide-v3.0.docx) | **CAMS PoC v0.1 guide**: background, architecture, under-the-hood walkthrough, toolchain, environment setup, build, configuration, demo script and known limitations, with screenshots |
| [`CLAUDE.md`](CLAUDE.md) | Engineering brief v3.1: the exact PIV/ISO 7816 reference, cryptographic profile, file formats, CLI contracts and milestone acceptance criteria this code was built to |

---

<sub>CAMS PoC B — a throwaway demonstrator. Not for clinical or production use.</sub>
