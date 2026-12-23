"""Certificates for pretend servers: GOOD is for "localhost", OTHER for
somebody else; ROOTS is a file with the authority that signed them."""
import datetime as dt
import os
import ssl
import sys
import tempfile

try:
    from cryptography import x509
    from cryptography.hazmat.primitives import hashes, serialization
    from cryptography.hazmat.primitives.asymmetric import ec
except ImportError:
    print(os.path.basename(sys.argv[0]) + ": skipped (python3-cryptography is not here)")
    sys.exit(0)
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools"))
import mkroots  # noqa: E402

now = dt.datetime.now(dt.timezone.utc)
rk, lk = ec.generate_private_key(ec.SECP384R1()), ec.generate_private_key(ec.SECP256R1())


def cert(cn, key, names):
    def name(s):
        return x509.Name([x509.NameAttribute(x509.NameOID.COMMON_NAME, s)])
    b = (x509.CertificateBuilder().subject_name(name(cn)).issuer_name(name("Test Root")).public_key(key.public_key()).serial_number(7)
         .not_valid_before(now - dt.timedelta(days=1)).not_valid_after(now + dt.timedelta(days=9)).add_extension(x509.BasicConstraints(not names, None), True))
    if names:
        b = b.add_extension(x509.SubjectAlternativeName([x509.DNSName(n) for n in names]), False)
    return b.sign(rk, hashes.SHA384())


tmp = tempfile.mkdtemp()
ROOTS = os.path.join(tmp, "roots")
with open(ROOTS, "wb") as f:
    f.write(mkroots.entry(cert("Test Root", rk, [])))


def tls(name):
    p = os.path.join(tmp, name)
    with open(p, "wb") as f:
        f.write(cert(name, lk, [name]).public_bytes(serialization.Encoding.PEM) +
                lk.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8, serialization.NoEncryption()))
    c = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    c.load_cert_chain(p)
    return c


ROOT_PEM = cert("Test Root", rk, []).public_bytes(serialization.Encoding.PEM).decode()
GOOD, OTHER = tls("localhost"), tls("elsewhere.test")
