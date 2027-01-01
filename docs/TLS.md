# Secure connections (TLS)

Added in 0.82. Original code written from the published standards; no
library is included. It is what `https://` and Tin Cans use.

| File | What it does |
| --- | --- |
| `src/net/crypto.c` | SHA-256/384/512, HMAC, HKDF, ChaCha20-Poly1305, AES-128-GCM, the key exchanges X25519 and P-256, and the checking of RSA (PKCS #1, PSS) and ECDSA (P-256, P-384) signatures |
| `src/net/tls.c` | a TLS 1.3 client (RFC 8446), with TLS 1.2 (RFC 5246) for servers that have nothing newer (2.1), and the checking of certificates (RFC 5280); it touches no network, bytes go in and out |
| `src/net/secure.c` | joins it to TCP, looks up the name, asks for the date |
| `src/net/roots.c` | the authorities that are trusted: 115, made by `tools/mkroots.py` from Debian's `ca-certificates`, which is Mozilla's list |
| `src/drivers/rng.c` | random numbers from the chip's own generator; without them no connection is made |

Programs call `NetTLSConnect(host, port)`, `NetTLSState`, `NetTLSSend`,
`NetTLSReceive`, `NetTLSClose` and `NetTLSErrorText` (`src/toolbox/nfnet.h`).

Some servers begin in the clear and change to TLS part of the way through
(`STARTTLS`, mail on port 587): `NetTLSStart(connection, host)` (0.89) does
that on a connection that is already open. Nothing the program received
before that may be trusted afterwards.

## What is checked

The server must show a chain of certificates that leads to a trusted
authority, is in date, allows what it is used for, keeps to any limits on
names, and has the name that was asked for (`*.` covers one label). It must
prove that it holds the certificate's key. Any byte changed on the way ends
the connection, and one cut short is told apart from one that ended.

The Pi 400 has no clock that runs while it is off, so the date comes from
`pool.ntp.org` when the first secure connection is made. Time servers are not
themselves secure; if none answers within four seconds this computer's own
clock is used, and a wrong clock then gives "out of date".

## What it does not do

- TLS 1.3 and 1.2 only. Older ones are not safe and are refused, with a message.
- In TLS 1.2, only the good half of it: a fresh key each time (ECDHE) and
  sealed records (ChaCha20-Poly1305, AES-128-GCM). No CBC, no RSA key
  exchange, no SHA-1, no second handshake. If a server that has TLS 1.3 is
  made to use 1.2 by somebody on the way, that is noticed.
- Key exchange over X25519 or P-256. P-384 is not offered, so a server that
  has only TLS 1.2 and a P-384 certificate is refused.
- No check that a certificate has been revoked.
- No certificates for bare IP addresses, and no client certificates.
- It has been tested hard, but nobody outside the project has audited it. The
  elliptic curve code that handles our own secret (X25519, P-256) takes the same
  steps whatever the key; the AES code uses tables, and so is not hardened
  against another program on the same computer timing it.

## Tests

`tests/host/test_tls.py` compares every primitive with Python's
`cryptography`, checks the real authorities' own signatures, and talks to
OpenSSL's server: honest servers that must be believed, dishonest ones that
must be refused, a machine in the middle that changes a byte, and 60,000
damaged certificates; then TLS 1.2 in the same way, with each cipher, both
master secrets, and a downgrade. `make test-net` does it through Ninefold's own network
code in QEMU, with frames lost on the way.
