-- AnimeMMORPG U07 — Authoritative Persistence Schema v1 (SQLite 3.50.4 WAL)
-- Source of truth for Docs/U07/CONTRACTS.md (Batch U07-A0).
-- Every runtime connection MUST execute before queries:
--   PRAGMA journal_mode = WAL;
--   PRAGMA synchronous = FULL;
--   PRAGMA foreign_keys = ON;
--   PRAGMA busy_timeout = 5000;

PRAGMA foreign_keys = ON;

CREATE TABLE IF NOT EXISTS schema_migrations (
    version          INTEGER PRIMARY KEY CHECK (version >= 1),
    name             TEXT    NOT NULL,
    checksum_sha256  TEXT    NOT NULL CHECK (length(checksum_sha256) = 64),
    applied_at_utc   TEXT    NOT NULL
);

CREATE TABLE IF NOT EXISTS invites (
    invite_id        TEXT    PRIMARY KEY,
    code_hash        TEXT    NOT NULL UNIQUE CHECK (length(code_hash) = 64),
    code_hint        TEXT    NOT NULL,
    max_uses         INTEGER NOT NULL CHECK (max_uses >= 1),
    used_count       INTEGER NOT NULL DEFAULT 0 CHECK (used_count >= 0 AND used_count <= max_uses),
    expires_at_utc   TEXT,
    revoked_at_utc   TEXT,
    created_by       TEXT    NOT NULL,
    note             TEXT    NOT NULL DEFAULT '',
    created_at_utc   TEXT    NOT NULL
);

CREATE TABLE IF NOT EXISTS accounts (
    account_id           TEXT PRIMARY KEY,
    username             TEXT NOT NULL CHECK (length(username) BETWEEN 3 AND 24),
    username_normalized  TEXT NOT NULL UNIQUE CHECK (length(username_normalized) BETWEEN 3 AND 24),
    password_hash        TEXT NOT NULL,
    invite_id            TEXT NOT NULL REFERENCES invites(invite_id),
    status               TEXT NOT NULL DEFAULT 'active' CHECK (status IN ('active', 'suspended')),
    created_at_utc       TEXT NOT NULL,
    last_login_utc       TEXT
);

CREATE TABLE IF NOT EXISTS account_sessions (
    session_id       TEXT PRIMARY KEY,
    account_id       TEXT NOT NULL REFERENCES accounts(account_id),
    token_hash       TEXT NOT NULL UNIQUE CHECK (length(token_hash) = 64),
    client_version   TEXT NOT NULL DEFAULT '',
    created_at_utc   TEXT NOT NULL,
    expires_at_utc   TEXT NOT NULL,
    revoked_at_utc   TEXT
);

CREATE INDEX IF NOT EXISTS idx_account_sessions_account
    ON account_sessions(account_id, revoked_at_utc, expires_at_utc);

CREATE TABLE IF NOT EXISTS characters (
    character_id           TEXT    PRIMARY KEY,
    account_id             TEXT    NOT NULL REFERENCES accounts(account_id),
    name                   TEXT    NOT NULL CHECK (length(name) BETWEEN 3 AND 20),
    name_normalized        TEXT    NOT NULL CHECK (length(name_normalized) BETWEEN 3 AND 20),
    appearance_json        TEXT    NOT NULL,
    profession             INTEGER NOT NULL CHECK (profession IN (0, 1)),
    spec_tag               INTEGER NOT NULL DEFAULT 0 CHECK (spec_tag IN (0, 1, 2)),
    slot_codes_json        TEXT    NOT NULL,
    build_revision         INTEGER NOT NULL DEFAULT 1 CHECK (build_revision >= 1),
    level                  INTEGER NOT NULL DEFAULT 1 CHECK (level >= 1 AND level <= 50),
    xp                     INTEGER NOT NULL DEFAULT 0 CHECK (xp >= 0),
    skill_points_unspent   INTEGER NOT NULL DEFAULT 0 CHECK (skill_points_unspent >= 0),
    skill_ranks_json       TEXT    NOT NULL DEFAULT '{}',
    respawn_map            TEXT    NOT NULL DEFAULT '/Game/AnimeMMORPG/Maps/L_NetworkLab',
    respawn_anchor_id      TEXT    NOT NULL DEFAULT 'SAFE_HUB_DEFAULT',
    last_safe_pos_cm_json  TEXT,
    state_version          INTEGER NOT NULL DEFAULT 1 CHECK (state_version >= 1),
    created_at_utc         TEXT    NOT NULL,
    updated_at_utc         TEXT    NOT NULL,
    deleted_at_utc         TEXT
);

CREATE INDEX IF NOT EXISTS idx_characters_account
    ON characters(account_id, deleted_at_utc);

CREATE UNIQUE INDEX IF NOT EXISTS idx_characters_name_active
    ON characters(name_normalized)
    WHERE deleted_at_utc IS NULL;

CREATE TABLE IF NOT EXISTS join_tickets (
    jti                    TEXT PRIMARY KEY,
    account_id             TEXT NOT NULL REFERENCES accounts(account_id),
    session_id             TEXT NOT NULL REFERENCES account_sessions(session_id),
    character_id           TEXT NOT NULL REFERENCES characters(character_id),
    target_server_id       TEXT NOT NULL,
    issued_at_utc          TEXT NOT NULL,
    expires_at_utc         TEXT NOT NULL,
    consumed_at_utc        TEXT,
    consumed_by_server_id  TEXT
);

CREATE INDEX IF NOT EXISTS idx_join_tickets_char
    ON join_tickets(character_id, consumed_at_utc, expires_at_utc);

-- Single active session per character (U07.04) enforced by PRIMARY KEY(character_id)
-- plus monotonically increasing lease_epoch (fencing token).
CREATE TABLE IF NOT EXISTS character_leases (
    character_id      TEXT    PRIMARY KEY REFERENCES characters(character_id),
    account_id        TEXT    NOT NULL REFERENCES accounts(account_id),
    session_id        TEXT    NOT NULL REFERENCES account_sessions(session_id),
    server_id         TEXT    NOT NULL,
    lease_id          TEXT    NOT NULL UNIQUE,
    lease_epoch       INTEGER NOT NULL CHECK (lease_epoch >= 1),
    acquired_at_utc   TEXT    NOT NULL,
    heartbeat_at_utc  TEXT    NOT NULL,
    expires_at_utc    TEXT    NOT NULL,
    released_at_utc   TEXT,
    release_reason    TEXT
);

CREATE INDEX IF NOT EXISTS idx_character_leases_server_active
    ON character_leases(server_id, released_at_utc, expires_at_utc);

CREATE TABLE IF NOT EXISTS character_wallets (
    character_id    TEXT    NOT NULL REFERENCES characters(character_id),
    currency_code   TEXT    NOT NULL CHECK (length(currency_code) BETWEEN 1 AND 32),
    balance         INTEGER NOT NULL DEFAULT 0 CHECK (balance >= 0),
    updated_at_utc  TEXT    NOT NULL,
    PRIMARY KEY (character_id, currency_code)
);

CREATE TABLE IF NOT EXISTS character_items (
    item_instance_id    TEXT    PRIMARY KEY,
    character_id        TEXT    NOT NULL REFERENCES characters(character_id),
    item_def_id         TEXT    NOT NULL CHECK (length(item_def_id) BETWEEN 1 AND 64),
    container           TEXT    NOT NULL CHECK (container IN ('equipped', 'bag', 'bank', 'quest_bag', 'reward_overflow')),
    slot_index          INTEGER CHECK (slot_index IS NULL OR slot_index >= 0),
    quantity            INTEGER NOT NULL DEFAULT 1 CHECK (quantity >= 1 AND quantity <= 999),
    enhance_level       INTEGER NOT NULL DEFAULT 0 CHECK (enhance_level >= 0 AND enhance_level <= 10),
    bound_to_character  INTEGER NOT NULL DEFAULT 0 CHECK (bound_to_character IN (0, 1)),
    instance_meta_json  TEXT    NOT NULL DEFAULT '{}',
    created_at_utc      TEXT    NOT NULL,
    updated_at_utc      TEXT    NOT NULL
);

CREATE INDEX IF NOT EXISTS idx_character_items_char_container
    ON character_items(character_id, container);

CREATE UNIQUE INDEX IF NOT EXISTS idx_character_items_slot_unique
    ON character_items(character_id, container, slot_index)
    WHERE slot_index IS NOT NULL;

CREATE TABLE IF NOT EXISTS character_quests (
    character_id      TEXT NOT NULL REFERENCES characters(character_id),
    quest_def_id      TEXT NOT NULL CHECK (length(quest_def_id) BETWEEN 1 AND 64),
    status            TEXT NOT NULL CHECK (status IN ('active', 'completed', 'rewarded')),
    progress_json     TEXT NOT NULL DEFAULT '{}',
    accepted_at_utc   TEXT NOT NULL,
    completed_at_utc  TEXT,
    updated_at_utc    TEXT NOT NULL,
    PRIMARY KEY (character_id, quest_def_id)
);

CREATE TABLE IF NOT EXISTS asset_transactions (
    idempotency_key  TEXT    PRIMARY KEY CHECK (length(idempotency_key) BETWEEN 8 AND 160),
    tx_id            TEXT    NOT NULL UNIQUE,
    character_id     TEXT    NOT NULL REFERENCES characters(character_id),
    account_id       TEXT    NOT NULL REFERENCES accounts(account_id),
    server_id        TEXT    NOT NULL,
    lease_id         TEXT,
    lease_epoch      INTEGER NOT NULL DEFAULT 0 CHECK (lease_epoch >= 0),
    tx_type          TEXT    NOT NULL CHECK (tx_type IN (
                                'char_create',
                                'reward_grant',
                                'currency_delta',
                                'item_grant',
                                'item_consume',
                                'item_move',
                                'xp_grant',
                                'build_switch',
                                'quest_update',
                                'respawn_update',
                                'composite'
                             )),
    request_hash     TEXT    NOT NULL CHECK (length(request_hash) = 64),
    status           TEXT    NOT NULL DEFAULT 'committed' CHECK (status = 'committed'),
    response_json    TEXT    NOT NULL,
    created_at_utc   TEXT    NOT NULL
);

CREATE INDEX IF NOT EXISTS idx_asset_tx_char_time
    ON asset_transactions(character_id, created_at_utc DESC);

CREATE TABLE IF NOT EXISTS asset_ledger_entries (
    ledger_id        INTEGER PRIMARY KEY AUTOINCREMENT,
    tx_id            TEXT    NOT NULL REFERENCES asset_transactions(tx_id),
    idempotency_key  TEXT    NOT NULL REFERENCES asset_transactions(idempotency_key),
    character_id     TEXT    NOT NULL REFERENCES characters(character_id),
    account_id       TEXT    NOT NULL REFERENCES accounts(account_id),
    asset_kind       TEXT    NOT NULL CHECK (asset_kind IN (
                                'currency',
                                'item',
                                'xp',
                                'level',
                                'skill_points',
                                'build',
                                'quest',
                                'respawn'
                             )),
    asset_ref        TEXT    NOT NULL,
    delta_json       TEXT    NOT NULL,
    before_json      TEXT    NOT NULL,
    after_json       TEXT    NOT NULL,
    reason           TEXT    NOT NULL,
    created_at_utc   TEXT    NOT NULL
);

CREATE INDEX IF NOT EXISTS idx_ledger_char_id
    ON asset_ledger_entries(character_id, ledger_id DESC);

CREATE INDEX IF NOT EXISTS idx_ledger_tx
    ON asset_ledger_entries(tx_id);

-- Enforce strict append-only immutability on audit ledger entries.
CREATE TRIGGER IF NOT EXISTS trg_ledger_no_update
BEFORE UPDATE ON asset_ledger_entries
BEGIN
    SELECT RAISE(ABORT, 'asset_ledger_entries is append-only');
END;

CREATE TRIGGER IF NOT EXISTS trg_ledger_no_delete
BEFORE DELETE ON asset_ledger_entries
BEGIN
    SELECT RAISE(ABORT, 'asset_ledger_entries is append-only');
END;

CREATE TABLE IF NOT EXISTS audit_errors (
    error_id         INTEGER PRIMARY KEY AUTOINCREMENT,
    occurred_at_utc  TEXT    NOT NULL,
    severity         TEXT    NOT NULL CHECK (severity IN ('INFO', 'WARN', 'ERROR', 'SECURITY')),
    error_code       TEXT    NOT NULL,
    request_id       TEXT    NOT NULL,
    account_id       TEXT,
    character_id     TEXT,
    server_id        TEXT,
    endpoint         TEXT    NOT NULL,
    summary          TEXT    NOT NULL,
    detail_json      TEXT    NOT NULL DEFAULT '{}'
);

CREATE INDEX IF NOT EXISTS idx_audit_errors_time
    ON audit_errors(occurred_at_utc DESC);

CREATE INDEX IF NOT EXISTS idx_audit_errors_char
    ON audit_errors(character_id, occurred_at_utc DESC);

CREATE INDEX IF NOT EXISTS idx_audit_errors_code
    ON audit_errors(error_code, occurred_at_utc DESC);
