"""SQLite 3.50.4 WAL connection factory, MigrationRunner, and Hot Backup / Verified Restore (U07.06)."""

from __future__ import annotations

import json
import pathlib
import re
import shutil
import sqlite3
import time
from typing import Any, Optional

from . import APP_SCHEMA_VERSION
from .errors import ApiError
from .security import format_utc, sha256_bytes

MIGRATION_FILE_RE = re.compile(r"^(\d{4})_([a-zA-Z0-9_]+)\.sql$")

ALL_TABLES_ORDER = (
    "schema_migrations",
    "invites",
    "accounts",
    "account_sessions",
    "characters",
    "join_tickets",
    "character_leases",
    "character_wallets",
    "character_items",
    "character_quests",
    "asset_transactions",
    "asset_ledger_entries",
    "audit_errors",
)


def default_migrations_dir() -> pathlib.Path:
    return pathlib.Path(__file__).resolve().parent / "migrations"


def open_sqlite_connection(db_path: pathlib.Path, *, busy_timeout_ms: int = 15000) -> sqlite3.Connection:
    conn = sqlite3.connect(
        str(db_path),
        timeout=busy_timeout_ms / 1000.0,
        isolation_level=None,  # Explicit BEGIN IMMEDIATE / COMMIT / ROLLBACK
        check_same_thread=False,
    )
    conn.row_factory = sqlite3.Row
    conn.execute(f"PRAGMA busy_timeout = {int(busy_timeout_ms)};")
    conn.execute("PRAGMA foreign_keys = ON;")
    conn.execute("PRAGMA synchronous = FULL;")
    return conn


def _discover_migrations(migrations_dir: pathlib.Path) -> list[tuple[int, str, pathlib.Path, str, str]]:
    entries: list[tuple[int, str, pathlib.Path, str, str]] = []
    if not migrations_dir.is_dir():
        raise ApiError("ERR_SCHEMA_MISMATCH", f"Không tìm thấy thư mục migrations: {migrations_dir}")
    for path in sorted(migrations_dir.iterdir()):
        if not path.is_file():
            continue
        match = MIGRATION_FILE_RE.match(path.name)
        if not match:
            continue
        version = int(match.group(1))
        name = match.group(2)
        sql_bytes = path.read_bytes()
        checksum = sha256_bytes(sql_bytes)
        sql_text = sql_bytes.decode("utf-8")
        entries.append((version, name, path, checksum, sql_text))
    entries.sort(key=lambda item: item[0])
    if not entries:
        raise ApiError("ERR_SCHEMA_MISMATCH", "Không có tệp migration SQL hợp lệ.")
    return entries


def initialize_and_migrate(
    db_path: pathlib.Path,
    *,
    migrations_dir: Optional[pathlib.Path] = None,
    expected_app_version: Optional[int] = None,
    now_epoch: Optional[float] = None,
) -> dict[str, Any]:
    """Initialize SQLite WAL mode, verify existing migration checksums, and apply forward migrations atomically."""
    db_path = pathlib.Path(db_path)
    db_path.parent.mkdir(parents=True, exist_ok=True)
    mig_dir = pathlib.Path(migrations_dir) if migrations_dir is not None else default_migrations_dir()
    available = _discover_migrations(mig_dir)
    max_available = available[-1][0]
    target_version = expected_app_version if expected_app_version is not None else max(APP_SCHEMA_VERSION, max_available)

    conn = open_sqlite_connection(db_path)
    try:
        mode = conn.execute("PRAGMA journal_mode = WAL;").fetchone()[0]
        if str(mode).lower() != "wal":
            raise ApiError("ERR_INTERNAL", f"Không thể bật SQLite WAL mode (got {mode}).")

        # Ensure schema_migrations table exists before reading version state.
        has_mig_table = conn.execute(
            "SELECT 1 FROM sqlite_master WHERE type='table' AND name='schema_migrations'"
        ).fetchone() is not None

        applied_rows: dict[int, tuple[str, str]] = {}
        if has_mig_table:
            for row in conn.execute("SELECT version, name, checksum_sha256 FROM schema_migrations ORDER BY version"):
                applied_rows[int(row["version"])] = (str(row["name"]), str(row["checksum_sha256"]))

        current_version = max(applied_rows.keys()) if applied_rows else 0
        if current_version > target_version:
            raise ApiError(
                "ERR_SCHEMA_MISMATCH",
                f"DB schema version ({current_version}) mới hơn mã nguồn ({target_version}).",
            )

        available_by_ver = {v: (name, path, chk, sql_text) for v, name, path, chk, sql_text in available}
        for ver, (db_name, db_checksum) in applied_rows.items():
            if ver not in available_by_ver:
                raise ApiError("ERR_SCHEMA_MISMATCH", f"Thiếu tệp migration cho version đã cài đặt: {ver}.")
            _, _, file_checksum, _ = available_by_ver[ver]
            if db_checksum != file_checksum:
                raise ApiError(
                    "ERR_SCHEMA_MISMATCH",
                    f"Checksum migration v{ver} ({db_name}) không khớp với tệp SQL hiện tại.",
                )

        newly_applied: list[int] = []
        ts_str = format_utc(now_epoch if now_epoch is not None else time.time())
        for ver, name, _, checksum, sql_text in available:
            if ver <= current_version or ver > target_version:
                continue
            conn.execute("BEGIN IMMEDIATE;")
            try:
                # Execute statements individually so isolation_level=None preserves our explicit transaction.
                _execute_sql_script_in_tx(conn, sql_text)
                conn.execute(
                    "INSERT INTO schema_migrations(version, name, checksum_sha256, applied_at_utc) VALUES (?, ?, ?, ?)",
                    (ver, name, checksum, ts_str),
                )
                conn.execute("COMMIT;")
                newly_applied.append(ver)
                current_version = ver
            except Exception:
                conn.execute("ROLLBACK;")
                raise

        integrity = conn.execute("PRAGMA integrity_check;").fetchone()[0]
        if integrity != "ok":
            raise ApiError("ERR_SCHEMA_MISMATCH", f"PRAGMA integrity_check thất bại: {integrity}")
        return {
            "schema_version": current_version,
            "newly_applied": newly_applied,
            "journal_mode": str(mode).lower(),
        }
    finally:
        conn.close()


def _execute_sql_script_in_tx(conn: sqlite3.Connection, sql_text: str) -> None:
    """Split and execute SQL statements inside an active BEGIN IMMEDIATE transaction (supports triggers)."""
    buffer = ""
    in_trigger = False
    for raw_line in sql_text.splitlines(keepends=True):
        stripped = raw_line.strip()
        if not stripped or stripped.startswith("--"):
            continue
        upper = stripped.upper()
        if upper.startswith("PRAGMA "):
            continue
        buffer += raw_line
        if re.search(r"\bCREATE\s+TRIGGER\b", buffer, flags=re.IGNORECASE):
            in_trigger = True
        if in_trigger:
            if upper.endswith("END;"):
                conn.execute(buffer)
                buffer = ""
                in_trigger = False
        elif sqlite3.complete_statement(buffer):
            conn.execute(buffer)
            buffer = ""
    if buffer.strip():
        conn.execute(buffer)


def _table_row_counts(conn: sqlite3.Connection) -> dict[str, int]:
    existing = {
        r[0]
        for r in conn.execute("SELECT name FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%'")
    }
    counts: dict[str, int] = {}
    for table in sorted(existing):
        counts[table] = int(conn.execute(f'SELECT COUNT(*) FROM "{table}"').fetchone()[0])
    return counts


def hot_backup(
    db_path: pathlib.Path,
    out_dir: pathlib.Path,
    *,
    now_epoch: Optional[float] = None,
) -> dict[str, Any]:
    """Perform a consistent online SQLite backup while the database is actively serving WAL traffic."""
    db_path = pathlib.Path(db_path)
    out_dir = pathlib.Path(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    ts = now_epoch if now_epoch is not None else time.time()
    utc_str = format_utc(ts)
    stamp = utc_str.replace(":", "").replace("-", "").replace(".", "_")
    backup_file = out_dir / f"backup_{stamp}.sqlite"
    manifest_file = out_dir / f"backup_{stamp}.manifest.json"

    src_conn = open_sqlite_connection(db_path)
    dst_conn = sqlite3.connect(str(backup_file), isolation_level=None)
    try:
        src_conn.backup(dst_conn)
        dst_conn.execute("PRAGMA wal_checkpoint(TRUNCATE);")
        dst_conn.execute("PRAGMA journal_mode = DELETE;")
        integrity = dst_conn.execute("PRAGMA integrity_check;").fetchone()[0]
        fk_errors = dst_conn.execute("PRAGMA foreign_key_check;").fetchall()
        schema_ver_row = dst_conn.execute("SELECT COALESCE(MAX(version), 0) FROM schema_migrations").fetchone()
        schema_version = int(schema_ver_row[0]) if schema_ver_row else 0
        row_counts = _table_row_counts(dst_conn)
    finally:
        dst_conn.close()
        src_conn.close()

    if integrity != "ok" or fk_errors:
        raise ApiError("ERR_INTERNAL", f"Sao lưu không đạt kiểm tra toàn vẹn: integrity={integrity}, fk={len(fk_errors)}")

    # Remove any transient sidecar files on backup snapshot if created.
    for suffix in ("-wal", "-shm"):
        sidecar = pathlib.Path(str(backup_file) + suffix)
        if sidecar.exists():
            sidecar.unlink()

    raw_bytes = backup_file.read_bytes()
    digest = sha256_bytes(raw_bytes)
    manifest = {
        "backup_file": backup_file.name,
        "backup_path": str(backup_file),
        "manifest_path": str(manifest_file),
        "created_at_utc": utc_str,
        "schema_version": schema_version,
        "bytes": len(raw_bytes),
        "sha256": digest,
        "integrity_check": integrity,
        "foreign_key_errors": len(fk_errors),
        "row_counts": row_counts,
    }
    manifest_file.write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    return manifest


def verify_backup(
    backup_path: pathlib.Path,
    manifest_path: Optional[pathlib.Path] = None,
) -> dict[str, Any]:
    backup_path = pathlib.Path(backup_path)
    if not backup_path.is_file():
        raise ApiError("ERR_NOT_FOUND", f"Không tìm thấy tệp sao lưu: {backup_path}")
    raw_bytes = backup_path.read_bytes()
    actual_sha = sha256_bytes(raw_bytes)

    expected_sha: Optional[str] = None
    if manifest_path is not None:
        manifest_data = json.loads(pathlib.Path(manifest_path).read_text(encoding="utf-8"))
        expected_sha = str(manifest_data.get("sha256", ""))
        if expected_sha != actual_sha:
            raise ApiError("ERR_VALIDATION", "SHA-256 tệp sao lưu không khớp manifest.json.")

    conn = sqlite3.connect(f"file:{backup_path.as_posix()}?mode=ro", uri=True)
    try:
        integrity = conn.execute("PRAGMA integrity_check;").fetchone()[0]
        fk_errors = conn.execute("PRAGMA foreign_key_check;").fetchall()
        schema_version = int(conn.execute("SELECT COALESCE(MAX(version), 0) FROM schema_migrations").fetchone()[0])
        row_counts = _table_row_counts(conn)
    finally:
        conn.close()

    if integrity != "ok" or fk_errors:
        raise ApiError("ERR_VALIDATION", f"Tệp sao lưu bị hỏng: integrity={integrity}, fk={len(fk_errors)}")

    return {
        "ok": True,
        "backup_path": str(backup_path),
        "sha256": actual_sha,
        "sha256_verified": expected_sha is not None,
        "bytes": len(raw_bytes),
        "schema_version": schema_version,
        "integrity_check": integrity,
        "row_counts": row_counts,
    }


def restore_backup(
    backup_path: pathlib.Path,
    target_db_path: pathlib.Path,
    *,
    manifest_path: Optional[pathlib.Path] = None,
    migrations_dir: Optional[pathlib.Path] = None,
    now_epoch: Optional[float] = None,
) -> dict[str, Any]:
    """Offline verified restore: validate backup -> clear stale -wal/-shm -> swap DB -> run forward migrations."""
    verified = verify_backup(backup_path, manifest_path)
    backup_path = pathlib.Path(backup_path)
    target_db_path = pathlib.Path(target_db_path)
    target_db_path.parent.mkdir(parents=True, exist_ok=True)

    # Preserve pre-restore copy if target currently exists.
    pre_restore_copy: Optional[str] = None
    if target_db_path.exists():
        stamp = format_utc(now_epoch if now_epoch is not None else time.time()).replace(":", "").replace("-", "").replace(".", "_")
        pre_path = target_db_path.with_name(f"{target_db_path.stem}.pre_restore_{stamp}{target_db_path.suffix}")
        shutil.copy2(target_db_path, pre_path)
        pre_restore_copy = str(pre_path)

    # Critical SQLite WAL rule: remove stale -wal and -shm files so old WAL never corrupts restored DB.
    for suffix in ("-wal", "-shm"):
        sidecar = pathlib.Path(str(target_db_path) + suffix)
        if sidecar.exists():
            sidecar.unlink()

    tmp_target = target_db_path.with_name(target_db_path.name + ".restoring")
    shutil.copy2(backup_path, tmp_target)
    if sha256_bytes(tmp_target.read_bytes()) != verified["sha256"]:
        tmp_target.unlink(missing_ok=True)
        raise ApiError("ERR_INTERNAL", "Lỗi đối chiếu SHA-256 sau khi sao chép tệp khôi phục.")
    tmp_target.replace(target_db_path)

    mig_result = initialize_and_migrate(
        target_db_path,
        migrations_dir=migrations_dir,
        now_epoch=now_epoch,
    )
    post_check = verify_backup(target_db_path)
    return {
        "restored": True,
        "target_db_path": str(target_db_path),
        "pre_restore_copy": pre_restore_copy,
        "backup_sha256": verified["sha256"],
        "schema_version": mig_result["schema_version"],
        "newly_applied_migrations": mig_result["newly_applied"],
        "row_counts": post_check["row_counts"],
    }
