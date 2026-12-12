"""Internal Operations & Audit CLI for AnimeMMORPG U07 (U07.06 Backup/Restore & U07.07 Asset/Error Inspection).

Strictly server/operator-only tool. Never packaged into UE client builds.
"""

from __future__ import annotations

import argparse
import json
import os
import pathlib
import sys
import urllib.error
import urllib.parse
import urllib.request
from typing import Any, Optional

from .db import hot_backup, restore_backup, verify_backup


# Direct no-proxy opener ensures localhost admin traffic (and X-Admin-Key) NEVER routes through an OS HTTP proxy.
_DIRECT_OPENER = urllib.request.build_opener(urllib.request.ProxyHandler({}))


def _http_admin(
    base_url: str,
    admin_key: str,
    method: str,
    path: str,
    body: Optional[dict[str, Any]] = None,
) -> dict[str, Any]:
    if not admin_key:
        raise SystemExit("ERROR: U07_ADMIN_KEY (or --admin-key) is required for live admin API calls.")
    url = base_url.rstrip("/") + path
    data = json.dumps(body).encode("utf-8") if body is not None else None
    headers = {"X-Admin-Key": admin_key}
    if data is not None:
        headers["Content-Type"] = "application/json; charset=utf-8"
    req = urllib.request.Request(url, data=data, headers=headers, method=method)
    try:
        with _DIRECT_OPENER.open(req, timeout=15) as resp:
            return json.loads(resp.read().decode("utf-8"))
    except urllib.error.HTTPError as err:
        raw = err.read().decode("utf-8", errors="replace")
        try:
            return json.loads(raw)
        except Exception:
            raise SystemExit(f"HTTP {err.code}: {raw}")


def build_parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(description="AnimeMMORPG U07 Internal Admin & Audit CLI (localhost-only)")
    p.add_argument("--url", default=os.environ.get("U07_BACKEND_URL", "http://127.0.0.1:8787"))
    p.add_argument("--admin-key", default=os.environ.get("U07_ADMIN_KEY", ""))
    sub = p.add_subparsers(dest="command", required=True)

    # invite
    p_inv = sub.add_parser("invite", help="Manage closed-test invite codes")
    inv_sub = p_inv.add_subparsers(dest="invite_cmd", required=True)
    p_ic = inv_sub.add_parser("create")
    p_ic.add_argument("--max-uses", type=int, default=1)
    p_ic.add_argument("--expires-hours", type=float, default=None)
    p_ic.add_argument("--note", default="")
    inv_sub.add_parser("list")
    p_ir = inv_sub.add_parser("revoke")
    p_ir.add_argument("invite_id")

    # history
    p_hist = sub.add_parser("history", help="Inspect character asset transactions and ledger")
    p_hist.add_argument("character_id")
    p_hist.add_argument("--limit", type=int, default=100)

    # errors
    p_err = sub.add_parser("errors", help="Inspect internal redacted audit error log")
    p_err.add_argument("--character", default=None)
    p_err.add_argument("--code", default=None)
    p_err.add_argument("--limit", type=int, default=100)

    # sessions
    p_sess = sub.add_parser("sessions", help="Inspect active character leases or force-release")
    sess_sub = p_sess.add_subparsers(dest="sess_cmd", required=True)
    sess_sub.add_parser("active")
    p_sf = sess_sub.add_parser("force-release")
    p_sf.add_argument("character_id")
    p_sf.add_argument("--reason", default="admin_cli_force_release")

    # backup
    p_bk = sub.add_parser("backup", help="Trigger hot online SQLite backup")
    p_bk.add_argument("--out", required=True, help="Output directory for backup snapshot + manifest")
    p_bk.add_argument("--db", default=None, help="Optional direct DB path for offline/local backup without live HTTP")

    # verify-backup
    p_vb = sub.add_parser("verify-backup", help="Verify backup SHA-256 and PRAGMA integrity_check")
    p_vb.add_argument("--backup", required=True)
    p_vb.add_argument("--manifest", default=None)

    # restore
    p_rs = sub.add_parser("restore", help="Verified offline restore (clears stale WAL/SHM and runs forward migrations)")
    p_rs.add_argument("--backup", required=True)
    p_rs.add_argument("--target", required=True)
    p_rs.add_argument("--manifest", default=None)
    return p


def main(argv: Optional[list[str]] = None) -> int:
    args = build_parser().parse_args(argv)
    if args.command == "invite":
        if args.invite_cmd == "create":
            payload: dict[str, Any] = {"max_uses": args.max_uses, "note": args.note}
            if args.expires_hours is not None:
                payload["expires_in_hours"] = args.expires_hours
            res = _http_admin(args.url, args.admin_key, "POST", "/admin/v1/invites", payload)
        elif args.invite_cmd == "list":
            res = _http_admin(args.url, args.admin_key, "GET", "/admin/v1/invites")
        else:
            res = _http_admin(args.url, args.admin_key, "POST", f"/admin/v1/invites/{args.invite_id}/revoke", {})
    elif args.command == "history":
        qs = urllib.parse.urlencode({"limit": args.limit})
        res = _http_admin(args.url, args.admin_key, "GET", f"/admin/v1/audit/characters/{args.character_id}/history?{qs}")
    elif args.command == "errors":
        q: dict[str, Any] = {"limit": args.limit}
        if args.character:
            q["character_id"] = args.character
        if args.code:
            q["code"] = args.code
        res = _http_admin(args.url, args.admin_key, "GET", f"/admin/v1/audit/errors?{urllib.parse.urlencode(q)}")
    elif args.command == "sessions":
        if args.sess_cmd == "active":
            res = _http_admin(args.url, args.admin_key, "GET", "/admin/v1/sessions/active")
        else:
            res = _http_admin(
                args.url,
                args.admin_key,
                "POST",
                f"/admin/v1/sessions/{args.character_id}/force-release",
                {"reason": args.reason},
            )
    elif args.command == "backup":
        if args.db:
            res = {"ok": True, "data": hot_backup(pathlib.Path(args.db), pathlib.Path(args.out))}
        else:
            res = _http_admin(args.url, args.admin_key, "POST", "/admin/v1/backup", {"out_dir": str(pathlib.Path(args.out).resolve())})
    elif args.command == "verify-backup":
        manifest = pathlib.Path(args.manifest) if args.manifest else None
        res = {"ok": True, "data": verify_backup(pathlib.Path(args.backup), manifest)}
    elif args.command == "restore":
        manifest = pathlib.Path(args.manifest) if args.manifest else None
        res = {"ok": True, "data": restore_backup(pathlib.Path(args.backup), pathlib.Path(args.target), manifest_path=manifest)}
    else:
        raise SystemExit(f"Unknown command: {args.command}")

    print(json.dumps(res, indent=2, ensure_ascii=False))
    return 0 if res.get("ok", True) else 1


if __name__ == "__main__":
    raise SystemExit(main())
