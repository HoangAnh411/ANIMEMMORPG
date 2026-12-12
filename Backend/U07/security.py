"""Cryptographic primitives, Join Ticket HMAC-SHA256, and strict secret redaction."""

from __future__ import annotations

import base64
import hashlib
import hmac
import json
import secrets
from datetime import datetime, timezone
from typing import Any, Iterable, Optional

from .errors import ApiError

SCRYPT_N = 16384
SCRYPT_R = 8
SCRYPT_P = 1
SCRYPT_DKLEN = 32

REDACT_KEY_NAMES = frozenset({
    "password",
    "password_hash",
    "token",
    "session_token",
    "token_hash",
    "invite_code",
    "code_hash",
    "authorization",
    "x-server-key",
    "x-admin-key",
    "server_key",
    "admin_key",
    "hmac_secret",
    "ticket_hmac_secret",
    "u07_server_key",
    "u07_admin_key",
    "u07_ticket_hmac_secret",
    "ticket",
})


def format_utc(epoch_seconds: float) -> str:
    """Fixed-width ISO-8601 UTC millisecond string so SQLite string ordering matches chronological order."""
    dt = datetime.fromtimestamp(epoch_seconds, tz=timezone.utc)
    ms = dt.microsecond // 1000
    return dt.strftime("%Y-%m-%dT%H:%M:%S.") + f"{ms:03d}Z"


def parse_utc(iso_text: str) -> float:
    text = iso_text.strip()
    if text.endswith("Z"):
        text = text[:-1] + "+00:00"
    return datetime.fromisoformat(text).timestamp()


def canonical_json(obj: Any) -> str:
    """Deterministic UTF-8 canonical JSON used for request_hash and Join Ticket signing."""
    return json.dumps(obj, sort_keys=True, separators=(",", ":"), ensure_ascii=False)


def sha256_hex(text: str) -> str:
    return hashlib.sha256(text.encode("utf-8")).hexdigest()


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def generate_token(nbytes: int = 32) -> str:
    return secrets.token_urlsafe(nbytes)


def generate_invite_code() -> str:
    raw = secrets.token_hex(8).upper()
    return f"INV-{raw[0:4]}-{raw[4:8]}-{raw[8:12]}-{raw[12:16]}"


def normalize_invite_code(code: str) -> str:
    return code.strip().upper()


def invite_code_hint(code: str) -> str:
    norm = normalize_invite_code(code)
    prefix = norm[:8] if len(norm) >= 8 else norm[:4]
    return f"{prefix}****"


def hash_password(password: str) -> str:
    salt = secrets.token_bytes(16)
    dk = hashlib.scrypt(
        password.encode("utf-8"),
        salt=salt,
        n=SCRYPT_N,
        r=SCRYPT_R,
        p=SCRYPT_P,
        dklen=SCRYPT_DKLEN,
    )
    return f"scrypt${SCRYPT_N}${SCRYPT_R}${SCRYPT_P}${salt.hex()}${dk.hex()}"


def verify_password(password: str, stored_hash: str) -> bool:
    try:
        scheme, n_s, r_s, p_s, salt_hex, dk_hex = stored_hash.split("$")
        if scheme != "scrypt":
            return False
        n_val, r_val, p_val = int(n_s), int(r_s), int(p_s)
        salt = bytes.fromhex(salt_hex)
        expected = bytes.fromhex(dk_hex)
        derived = hashlib.scrypt(
            password.encode("utf-8"),
            salt=salt,
            n=n_val,
            r=r_val,
            p=p_val,
            dklen=len(expected),
        )
        return hmac.compare_digest(derived, expected)
    except Exception:
        return False


def constant_time_equals(a: str, b: str) -> bool:
    return hmac.compare_digest(a.encode("utf-8"), b.encode("utf-8"))


def _b64url_encode(raw: bytes) -> str:
    return base64.urlsafe_b64encode(raw).rstrip(b"=").decode("ascii")


def _b64url_decode(encoded: str) -> bytes:
    pad = "=" * ((4 - (len(encoded) % 4)) % 4)
    return base64.urlsafe_b64decode((encoded + pad).encode("ascii"))


def sign_join_ticket(payload: dict[str, Any], hmac_secret: str) -> str:
    payload_bytes = canonical_json(payload).encode("utf-8")
    payload_b64 = _b64url_encode(payload_bytes)
    sig = hmac.new(hmac_secret.encode("utf-8"), payload_b64.encode("ascii"), hashlib.sha256).digest()
    return f"{payload_b64}.{_b64url_encode(sig)}"


def verify_join_ticket(
    ticket: str,
    hmac_secret: str,
    *,
    expected_server_id: Optional[str] = None,
    now_epoch: float,
    clock_skew_seconds: float = 2.0,
) -> dict[str, Any]:
    if not isinstance(ticket, str) or "." not in ticket:
        raise ApiError("ERR_TICKET_INVALID")
    parts = ticket.split(".")
    if len(parts) != 2 or not parts[0] or not parts[1]:
        raise ApiError("ERR_TICKET_INVALID")
    payload_b64, sig_b64 = parts
    expected_sig = hmac.new(hmac_secret.encode("utf-8"), payload_b64.encode("ascii"), hashlib.sha256).digest()
    try:
        actual_sig = _b64url_decode(sig_b64)
    except Exception as exc:
        raise ApiError("ERR_TICKET_INVALID") from exc
    if not hmac.compare_digest(actual_sig, expected_sig):
        raise ApiError("ERR_TICKET_INVALID")
    try:
        payload = json.loads(_b64url_decode(payload_b64).decode("utf-8"))
    except Exception as exc:
        raise ApiError("ERR_TICKET_INVALID") from exc
    if not isinstance(payload, dict) or payload.get("v") != 1:
        raise ApiError("ERR_TICKET_INVALID")
    for req_key in ("jti", "acc", "sid", "cid", "srv", "iat", "exp"):
        if req_key not in payload:
            raise ApiError("ERR_TICKET_INVALID")
    if expected_server_id is not None and payload.get("srv") != expected_server_id:
        raise ApiError("ERR_TICKET_INVALID", "Join Ticket không dành cho máy chủ này.")
    try:
        exp = float(payload["exp"])
    except (TypeError, ValueError) as exc:
        raise ApiError("ERR_TICKET_INVALID") from exc
    if now_epoch > exp + clock_skew_seconds:
        raise ApiError("ERR_TICKET_EXPIRED")
    return payload


def redact_text(text: str, secret_values: Iterable[str] = ()) -> str:
    out = str(text)
    for sec in secret_values:
        if sec and len(sec) >= 4:
            out = out.replace(sec, "[REDACTED]")
    return out


def redact_object(value: Any, secret_values: Iterable[str] = ()) -> Any:
    secrets_tuple = tuple(s for s in secret_values if s and len(s) >= 4)
    if isinstance(value, dict):
        cleaned: dict[str, Any] = {}
        for k, v in value.items():
            if str(k).strip().lower() in REDACT_KEY_NAMES:
                cleaned[k] = "[REDACTED]"
            else:
                cleaned[k] = redact_object(v, secrets_tuple)
        return cleaned
    if isinstance(value, list):
        return [redact_object(item, secrets_tuple) for item in value]
    if isinstance(value, str):
        return redact_text(value, secrets_tuple)
    return value
