# CAMS Demo - brief v3.1

## 1. What this is

A throwaway demonstrator used to secure funding. It has two sides:

- **Data Center**: issues clinician smart cards and verifies clinician logins. Programs: `cams_datacenter` (window) and `cams_cardtool` (command line).
- **Clinician station**: where a clinician logs in with an issued card and its PIN. Programs: `cams_station` (window) and `cams_station_cli` (command line).

Both sides run on the same Windows 10 host. The demonstration is the two windows, `cams_datacenter` and `cams_station`, open side by side at the same time. There is no deployment to other machines.

The only security property implemented is this: card key pairs are generated on the card and the private key never leaves it. Everything else is deliberately insecure: plain files, plain TCP, the root private key as an unencrypted PEM file. Do not add security features that are not asked for.

## 2. Hard rules

### 2.1 Card safety
- Talk only to the PIV applet, AID `A0 00 00 03 08 00 00 10 00 01 00`. Never select the card manager (`A0 00 00 01 51 00 00 00`) and never send GlobalPlatform commands (INSTALL, LOAD, DELETE, SET STATUS, PUT KEY, INITIALIZE UPDATE, EXTERNAL AUTHENTICATE). Never run `gp`, `gp.exe` or `gp.jar`.
- Never send VERIFY with a PIN the user did not supply in the current request. Never retry a failed VERIFY. On SW `63 CX` stop and report X tries remaining. Never send RESET RETRY COUNTER (INS `2C`).
- Card management key authentication: one attempt per operation; on failure stop and report.
- You may run `cams_cardtool readers`, `cams_cardtool status`, `cams_station_cli readers`, and `cams_cardtool serve` bound to 127.0.0.1 only. Run `rootinit`, `issue`, `selftest` and `cams_station_cli login`, and perform logins through the `cams_station` window, only when the user explicitly asks, with the values the user gives.

### 2.2 Environment
- No elevated commands, no system-wide installs, no registry, service or environment-variable changes.
- Dependencies are fixed: Qt 6 qtbase modules only (Core, Gui, Widgets, Concurrent, Network), OpenSSL 3.5 (libcrypto), Windows SDK (winscard). Add nothing else. Never use Qt HTTP Server or any other Qt module that is not LGPL.
- Data Center runtime data lives in `C:\CAMS` and `C:\CAMS-backup` only. Clinician station runtime data lives in `C:\CAMS-Station` only. Never write keys, certificates, clinician records or logs into the repository.

### 2.3 Workflow
- One milestone at a time (section 12). Plan first, wait for approval, then implement.
- After every change: build Release and run the tests. Keep the build free of warnings at /W4 where practical.
- Commit at the end of each milestone with message `M<n>: <summary>`.

## 3. Environment
- Windows 10 Enterprise 22H2 x64, Git Bash shell, MSVC 2022 (v143).
- Already set: `CMAKE_PREFIX_PATH` (Qt 6 msvc2022_64), `OPENSSL_ROOT_DIR` = `C:\Program Files\OpenSSL-Win64` (OpenSSL 3.5). Qt `bin` is on PATH.
- Readers: the Data Center uses the HID OMNIKEY CardMan 3121 (PC/SC name contains `OMNIKEY`). The clinician station uses the Lenovo USB Smartcard Keyboard reader (name contains `Lenovo`). Get exact names from `cams_cardtool readers`.
- Cards: NXP J3R180 with PivApplet 0.9.0 installed. Defaults: PIN `123456`, PUK `12345678`, card management key (9B) `010203040506070801020304050607080102030405060708`, algorithm 3DES (`03`), confirmed on the cards. Issued cards have the PIN chosen at issuance.

## 4. Build
- CMake >= 3.21 with `CMakePresets.json`:
  - configure preset `msvc`: generator `Visual Studio 17 2022`, architecture `x64`, binaryDir `${sourceDir}/build`
  - build presets `debug` and `release`
  - test preset `release`
- Commands: `cmake --preset msvc`, `cmake --build --preset release`, `ctest --preset release --output-on-failure`.
- `CMAKE_RUNTIME_OUTPUT_DIRECTORY` = `${CMAKE_BINARY_DIR}/bin`, so executables land in `build/bin/<Config>/`.
- Post-build: copy `$ENV{OPENSSL_ROOT_DIR}/bin/libcrypto-3-x64.dll` next to each executable.
- C++20; MSVC flags `/permissive- /utf-8 /W4 /EHsc`; define `UNICODE` and `_UNICODE`.
- `find_package(Qt6 REQUIRED COMPONENTS Core Widgets Concurrent Network)`, `qt_standard_project_setup()`, `find_package(OpenSSL 3 REQUIRED COMPONENTS Crypto)`, link `winscard`.

## 5. Layout
```
CAMS-Demo/
  CLAUDE.md
  CMakeLists.txt
  CMakePresets.json
  .gitignore                      build/, .vs/, *.user
  libs/cams_core/                 static library shared by all programs
    include/cams/*.h
    src/*.cpp
  tools/cams_cardtool/            Data Center, command line
  apps/cams_datacenter/           Data Center, window (M3, verifier panel in M4)
  tools/cams_station_cli/         Clinician station, command line (M4)
  apps/cams_station/              Clinician station, window (M5)
  tests/                          core_tests, registered with CTest
```

## 6. Architecture
- `cams_core` modules: `pcsc` (readers, card-presence monitoring, connect, transactions, transmit), `apdu` (building, chaining, 61xx/6Cxx handling, logging), `tlv` (BER-TLV), `piv` (section 7 operations), `crypto` (section 8), `records` (section 9 files), `issuance` (section 11), `proto` (M4, message types and framing), `verifier` (M4, `VerifierService`), `station` (M4, `LoginService`), `log`.
- `pcsc`, `apdu`, `tlv` and `piv` use only the C++ standard library, winscard and OpenSSL. They must stay portable to pcsclite later. The other modules may use Qt Core and Qt Network.
- Data Center programs use `issuance` and `verifier`. Clinician station programs use `station` and never touch `C:\CAMS`.
- Windows contain no logic of their own; they call the core services.

## 7. ISO 7816 / PIV reference (NIST SP 800-73-4). Use exactly this.

### 7.1 General
- Short APDUs only. Lc <= 255. Le `00` means 256.
- Command chaining for data longer than 255 bytes: send 255-byte chunks with CLA `10`, the final chunk with CLA `00`. Le only on the final chunk. Every intermediate response must be `90 00`.
- Responses: SW1 `61`: send GET RESPONSE `00 C0 00 00 <SW2>` (SW2 `00` = 256), append, repeat until `90 00`. SW1 `6C`: resend the same command with Le = SW2.
- Connect with `SCARD_SHARE_SHARED` and `SCARD_PROTOCOL_T0 | SCARD_PROTOCOL_T1`; use the matching `SCARD_PCI_T0` / `SCARD_PCI_T1`. If the active protocol is T=0, omit Le on case-4 commands and rely on `61 XX`.
- Wrap every multi-command operation in `SCardBeginTransaction` / `SCardEndTransaction(SCARD_LEAVE_CARD)`, so Windows smart card services cannot interleave commands.
- BER-TLV lengths: 0..127 as one byte; 128..255 as `81 LL`; 256..65535 as `82 HH LL`.

### 7.2 Status words
| SW | Meaning |
|---|---|
| `90 00` | OK |
| `61 XX` | more data, use GET RESPONSE |
| `63 CX` | wrong PIN, X tries left |
| `69 82` | security status not satisfied |
| `69 83` | PIN blocked |
| `6A 80` | incorrect data |
| `6A 81` | function not supported |
| `6A 82` | not found |
| `6A 86` | incorrect P1/P2 |
| `6D 00` | instruction not supported |

### 7.3 Constants
- Key references: `9A` PIV Authentication key, `9B` card management key, `80` PIN, `81` PUK.
- Algorithm identifiers: `03` 3DES, `08` AES-128, `0A` AES-192, `07` RSA 2048.
- Slot 9A certificate object tag: `5F C1 05`.

### 7.4 Commands
1. SELECT: `00 A4 04 00 0B A0 00 00 03 08 00 00 10 00 01 00 00`
2. PIN tries query (sends no PIN): `00 20 00 80` with no data. `90 00` = already verified; `63 CX` = X tries left; `69 83` = blocked.
3. VERIFY: `00 20 00 80 08 <PIN as ASCII, padded with FF to 8 bytes>`
4. CHANGE PIN: `00 24 00 80 10 <old PIN padded to 8><new PIN padded to 8>`
5. Card management key mutual authentication. Algorithm A and key K come from `card-admin-key.txt`. Block size B: 8 for `03` (3DES, |K| = 24), 16 for `08` (AES-128, |K| = 16) and `0A` (AES-192, |K| = 24). ECB mode, no padding.
   1. `00 87 A 9B 04 7C 02 80 00 00` returns `7C <B+2> 80 <B> W(B)`
   2. D = decrypt(K, W); C = B random bytes; send `00 87 A 9B <2B+6> 7C <2B+4> 80 <B> D 81 <B> C 00`, which returns `7C <B+2> 82 <B> R(B)`
   3. Require R == encrypt(K, C), otherwise fail.

   Concretely: 3DES step 2 is `00 87 03 9B 16 7C 14 80 08 D 81 08 C 00`; AES step 2 is `00 87 <08|0A> 9B 26 7C 24 80 10 D 81 10 C 00`.
6. GENERATE (requires 5 in the same transaction): `00 47 00 9A 05 AC 03 80 01 07 00` returns `7F 49 82 01 09 81 82 01 00 <modulus 256> 82 03 01 00 01`, usually through `61 XX`. Parse tags `81` and `82` inside `7F 49`. May take up to 60 seconds.
7. PUT DATA certificate (requires 5): `00 DB 3F FF <Lc> 5C 03 5F C1 05 53 <L> [ 70 <L> <certificate DER> 71 01 00 FE 00 ]`, with command chaining.
8. GET DATA certificate: `00 CB 3F FF 05 5C 03 5F C1 05 00` returns `53 <L> [ 70 <L> <certificate DER> 71 01 00 FE 00 ]`. `6A 82` = no certificate.
9. SIGN with 9A (requires 3 in the same transaction): `00 87 07 9A <Lc> 7C 82 01 06 82 00 81 82 01 00 <EM, 256 bytes>`, with command chaining and Le `00` on the final chunk. Returns `7C 82 01 04 82 82 01 00 <signature, 256 bytes>`.

   EM (EMSA-PKCS1-v1_5 with SHA-256) = `00 01` || `FF` x 202 || `00` || `30 31 30 0D 06 09 60 86 48 01 65 03 04 02 01 05 00 04 20` || SHA-256(message).

### 7.5 APDU logging
Log each APDU as header, Lc and SW. Replace the data field of INS `20` and `24` with `<redacted>`.

## 8. Cryptography
OpenSSL 3.5, non-deprecated APIs only, every object owned through `std::unique_ptr` with the matching free function.

### 8.1 Root
- RSA-3072 key (`EVP_PKEY_Q_keygen`).
- Self-signed X.509 v3 certificate:
  - subject = issuer = `CN=CAMS Demo Root CA, O=CAMS Demo`
  - 16-byte random positive serial
  - validity now minus 5 minutes to plus 10 years
  - basicConstraints critical CA:TRUE; keyUsage critical keyCertSign, cRLSign; subjectKeyIdentifier
  - signed with SHA-256
- Files `root-key.pem` (unencrypted PKCS#8) and `root-cert.pem` in `C:\CAMS\root\`, copied to `C:\CAMS-backup\root\`.
- Refuse to overwrite an existing root unless `--force`.

### 8.2 Card certificate
- X.509 v3. Issuer = root subject. Subject `CN=<name>, O=<clinic>, UID=<username>`.
- 16-byte random positive serial. Validity now minus 5 minutes to plus 365 days.
- Public key built from the card's modulus and exponent (`EVP_PKEY_fromdata`).
- basicConstraints critical CA:FALSE; keyUsage critical digitalSignature; extendedKeyUsage clientAuth; subjectKeyIdentifier; authorityKeyIdentifier (the root's key identifier).
- Signed with the root key, SHA-256.

### 8.3 Other rules
- Card ID: lowercase hex SHA-256 of the DER SubjectPublicKeyInfo of the card key.
- Signature check: `EVP_DigestVerify`, SHA-256, PKCS#1 v1.5, with the card certificate's public key. Also verify the card certificate against the root certificate, including its validity period.
- Randomness: `RAND_bytes`.

## 9. Files
### 9.1 Data Center
- Directories: `C:\CAMS\root\`, `C:\CAMS\clinicians\`, `C:\CAMS\certs\`, `C:\CAMS\config\`, `C:\CAMS\log\`, `C:\CAMS-backup\root\`. Create any that are missing.
- `config\card-admin-key.txt`: one line, `<algorithm as two hex digits> <key as hex>`, for example `03 010203040506070801020304050607080102030405060708`. If the file is missing, create it with exactly that example line. Never overwrite an existing file.
- `clinicians\<cardId>.json`, UTF-8, indented:
  ```json
  { "schema": 1, "cardId": "", "name": "", "username": "", "password": "",
    "clinic": "CLINIC-DEMO-01", "certSerial": "<hex>", "notBefore": "<ISO-8601 UTC>",
    "notAfter": "<ISO-8601 UTC>", "issuedAt": "<ISO-8601 UTC>", "reader": "<PC/SC name>",
    "status": "active" }
  ```
- `certs\<cardId>.pem`: the card certificate.
- `log\datacenter.log`: one line per event.
- Username uniqueness: refuse issuance if an active record has the same username, unless `--replace`, which marks the old record `"superseded"`.

### 9.2 Clinician station
- `C:\CAMS-Station\log\station.log`: one line per event. Create the directories if missing.

### 9.3 Logging rules (both sides)
- Line format: `<ISO-8601 UTC> <LEVEL> <component> <message>`.
- Several programs may write the same log file at the same time. Open the file for each write with shared read and write access, and never let a logging failure abort an operation.

## 10. Command-line programs
Reader selection for every card command: `--reader <case-insensitive substring>`. It is an error if it matches zero readers or more than one. If `--reader` is omitted and exactly one reader holds a card, use that reader. Exit code 0 on success. On failure, a non-zero exit code and a one-line reason that includes any status word.

### 10.1 cams_cardtool (Data Center)
| Command | What it does |
|---|---|
| `readers` | List readers and whether each has a card present. |
| `status --reader R` | SELECT; print PIN tries left; print the 9A certificate's subject and serial, or `none`. |
| `rootinit [--force]` | Create the root (section 8.1). |
| `issue --reader R --name "<full name>" --username U --password P --pin NEW [--current-pin 123456] [--clinic CLINIC-DEMO-01] [--replace]` | Issue a card (section 11). |
| `selftest --reader R --pin PIN` | Read the certificate, verify it against the root, sign a fresh 32-byte nonce on the card, verify the signature. Print PASS or FAIL. |
| `serve [--bind 127.0.0.1] [--port 5050]` | M4. Run the verifier without the window until Ctrl+C. |

### 10.2 cams_station_cli (Clinician station, M4)
| Command | What it does |
|---|---|
| `readers` | List readers and whether each has a card present. |
| `login --reader R --pin PIN [--host 127.0.0.1] [--port 5050]` | Perform one login through `LoginService` and print the result: on success the clinician's name, username, clinic and card ID; on failure the reason code and, for a wrong PIN, the tries left. Exit 0 only on success. |

## 11. Issuance sequence (IssuanceService, one transaction)
1. Load the root. Fail with "run rootinit first" if it is missing.
2. Validate inputs: name, username and password non-empty; new PIN and current PIN 6 to 8 digits; username unique (section 9.1).
3. Connect, begin the transaction, SELECT.
4. PIN tries query. Abort if blocked.
5. Card management key authentication.
6. GENERATE an RSA-2048 key in 9A.
7. Build the public key, the card ID and the certificate.
8. PUT DATA the certificate.
9. VERIFY the current PIN, then CHANGE PIN to the new PIN.
10. Self-test: VERIFY the new PIN, SIGN a fresh nonce, verify the signature and the certificate chain.
11. GET DATA the certificate and require byte-equality with the issued certificate.
12. Write the certificate PEM and the JSON record. Log success with the card ID.
13. End the transaction.

If any step after step 8 fails, report exactly what is now on the card: a new key and certificate are present, and whether the PIN was changed.

## 12. Milestones
M1 to M3 are complete. Do not change their behaviour unless a later milestone requires it.

### M4: the verifier (Data Center) and the station's command line

**Protocol.** Plain TCP, UTF-8, one JSON object per line in each direction. A connection may carry several request and reply pairs.

| Request | Reply |
|---|---|
| `{"v":1,"op":"challenge"}` | `{"v":1,"ok":true,"nonce":"<base64 of 32 random bytes>","expiresIn":60}` |
| `{"v":1,"op":"login","cert":"<base64 DER>","nonce":"<base64>","signature":"<base64>"}` | `{"v":1,"ok":true,"name":"","username":"","clinic":"","cardId":""}` or `{"v":1,"ok":false,"reason":"<reason>"}` |

**Verifier (`VerifierService`, Data Center side).**
- The signed message is the 32 raw nonce bytes; EM is computed over SHA-256 of those bytes (section 7.4, item 9).
- Nonces are kept in memory, valid for 60 seconds and single-use: any login attempt consumes its nonce, whatever the outcome.
- Login checks, in order, each with its reason code: request well-formed (`malformed`); nonce known (`unknown_nonce`) and not expired (`expired_nonce`); certificate issued by our root and within its validity period (`cert_not_trusted`); a record exists for the certificate's card ID (`unknown_card`) and has status `active` (`card_not_active`); signature valid (`bad_signature`).
- Every request and its outcome is logged to `datacenter.log`.
- `cams_cardtool serve` runs it without the window.
- `cams_datacenter`: the verifier starts with the window, on 127.0.0.1 port 5050 (both sides run on the same host, so nothing listens on the network). A new Verifier panel shows listening status, counters of successful and refused logins, and each attempt (clinician or reason) as it happens. The existing M3 parts of the window are unchanged.

**Login (`LoginService`, clinician station side).** One call performs one login and returns a result: success with name, username, clinic and card ID, or failure with a reason code and, for a wrong PIN, the tries left.
1. Connect to the reader. If there is no card: `no_card`.
2. Begin the transaction, then SELECT.
3. GET DATA the certificate. If it is absent: `no_certificate`.
4. Connect to the Data Center (10-second timeout) and request a challenge. If that fails: `datacenter_unreachable`.
5. VERIFY the PIN supplied by the user. On `63 CX`: `wrong_pin` with X tries left. On `69 83`: `pin_blocked`. Never retry.
6. SIGN the nonce, then send the login request.
7. Return the verifier's result; its reason codes pass through unchanged.

Any other card failure: `card_error`, including the status word. Log every attempt to `station.log`.

**Program.** `cams_station_cli` (section 10.2).

**Tests added.**
- `VerifierService` with a software key and a test root, covering success and every refusal reason.
- One loopback test over a real socket on 127.0.0.1.

**Done when:**
- tests pass
- with the Data Center window running and an issued card in the Lenovo reader, the user's `cams_station_cli login --reader Lenovo --pin <PIN>` succeeds and prints the clinician
- after the user sets that clinician's record status to `revoked` by hand, the same login fails with `card_not_active`

### M5: the clinician login window (`cams_station`)
- **Main window**, titled `CAMS Clinician Login (demo)`:
  - a reader choice, preselecting the reader whose name contains `Lenovo`
  - a Data Center address field, default `127.0.0.1:5050`
  - a large status line, `Insert your clinician card`
- **Card monitoring:** watch the selected reader for card insertion and removal (`SCardGetStatusChange` on a worker thread).
- **When a card is inserted:** open a modal PIN dialog with the label `Enter your card PIN`, a masked text box accepting 6 to 8 digits, and OK and Cancel buttons.
  - OK runs `LoginService` through QtConcurrent while showing a busy indicator.
  - Cancel returns to waiting; no attempt is made.
- **Result, as a modal dialog:**
  - Success: green background, the text exactly `Successfully logged in`, the clinician's name below it.
  - Failure: red background, the text exactly `Failed login Attempt`, with a plain-language reason below it:

  | Reason code | Text shown |
  |---|---|
  | `wrong_pin` | Wrong PIN. X tries left. |
  | `pin_blocked` | This card's PIN is blocked. |
  | `card_not_active` | This card has been revoked. |
  | `unknown_card` | This card is not registered. |
  | `cert_not_trusted` | This card was not issued by CAMS. |
  | `no_certificate` | This card has not been issued. |
  | `datacenter_unreachable` | The Data Center could not be reached. |
  | any other | The login could not be completed. |
- **After a failed attempt,** the next attempt starts only after the card is removed and inserted again. Nothing ever re-prompts for the PIN automatically.
- **Logged-in state:** the status line shows `Logged in: <name>`. When the card is removed while logged in, show a modal dialog `Clinician logged out` and return to `Insert your clinician card`.
- Every attempt and logout is logged to `station.log`.

**Done when:** with the Data Center window running:
- inserting an issued card and entering its PIN shows the green dialog
- a revoked record, a closed Data Center, and an unissued card each show the red dialog with the right reason
- removing the card after a successful login shows `Clinician logged out`

## 13. Code conventions
- C++20, namespace `cams`, `using Bytes = std::vector<std::uint8_t>`.
- Errors as exceptions: `cams::CardError` (carries the SW), `cams::CryptoError`, `cams::Error`.
- RAII wrappers for SCARDCONTEXT, SCARDHANDLE, transactions and every OpenSSL object. No raw new/delete. No global mutable state.
- UTF-8 internally; wide strings only at the Win32 boundary.
- Small files, one responsibility each.
- Any PowerShell script starts with `Set-StrictMode -Version Latest` and `$ErrorActionPreference = 'Stop'`.
