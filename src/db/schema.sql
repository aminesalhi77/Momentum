-- src/db/schema.sql — Momentum schema v1 (SQLite). Offline-first, sync-ready:
-- every user-owned row carries a stable UUID / sync_id and an updated_at stamp.
-- Statements are separated by ';' at line end; no triggers so the loader can split safely.

CREATE TABLE IF NOT EXISTS meta (
    key   TEXT PRIMARY KEY,
    value TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS profiles (
    id               INTEGER PRIMARY KEY AUTOINCREMENT,
    username         TEXT NOT NULL UNIQUE COLLATE NOCASE,
    display_name     TEXT NOT NULL,
    password_hash    TEXT NOT NULL,
    sync_id          TEXT NOT NULL UNIQUE,
    birth_date       TEXT,
    height_cm        REAL NOT NULL DEFAULT 175,
    weight_kg        REAL NOT NULL DEFAULT 75,
    goal             INTEGER NOT NULL DEFAULT 4,
    weekly_target    INTEGER NOT NULL DEFAULT 4,
    language         TEXT NOT NULL DEFAULT '',
    avatar_json      TEXT NOT NULL DEFAULT '{}',
    muscle_def_level INTEGER NOT NULL DEFAULT 0,
    aura_level       INTEGER NOT NULL DEFAULT 0,
    pose_id          INTEGER NOT NULL DEFAULT 0,
    outfit_id        INTEGER NOT NULL DEFAULT 0,
    decay_checked_on TEXT,
    created_at       TEXT NOT NULL,
    updated_at       TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS exercises (
    id     INTEGER PRIMARY KEY AUTOINCREMENT,
    slug   TEXT NOT NULL UNIQUE,
    json   TEXT NOT NULL,
    custom INTEGER NOT NULL DEFAULT 0
);

CREATE TABLE IF NOT EXISTS sessions (
    id                INTEGER PRIMARY KEY AUTOINCREMENT,
    uuid              TEXT NOT NULL UNIQUE,
    profile_id        INTEGER NOT NULL REFERENCES profiles(id) ON DELETE CASCADE,
    mode              TEXT NOT NULL,
    started_at        TEXT NOT NULL,
    ended_at          TEXT,
    xp                INTEGER NOT NULL DEFAULT 0,
    streak_mult       REAL NOT NULL DEFAULT 1,
    consistency_bonus REAL NOT NULL DEFAULT 1,
    volume_kg         REAL NOT NULL DEFAULT 0,
    notes             TEXT NOT NULL DEFAULT '',
    updated_at        TEXT NOT NULL,
    dirty             INTEGER NOT NULL DEFAULT 1
);

CREATE INDEX IF NOT EXISTS idx_sessions_profile_start ON sessions(profile_id, started_at);

CREATE TABLE IF NOT EXISTS session_sets (
    id           INTEGER PRIMARY KEY AUTOINCREMENT,
    session_id   INTEGER NOT NULL REFERENCES sessions(id) ON DELETE CASCADE,
    exercise_id  INTEGER NOT NULL REFERENCES exercises(id),
    set_index    INTEGER NOT NULL,
    reps         INTEGER NOT NULL,
    weight_kg    REAL NOT NULL DEFAULT 0,
    form_score   INTEGER NOT NULL DEFAULT 0,
    score        REAL NOT NULL DEFAULT 0,
    completed_at TEXT NOT NULL
);

CREATE INDEX IF NOT EXISTS idx_sets_session ON session_sets(session_id);
CREATE INDEX IF NOT EXISTS idx_sets_exercise ON session_sets(exercise_id);

CREATE TABLE IF NOT EXISTS xp_ledger (
    id         INTEGER PRIMARY KEY AUTOINCREMENT,
    profile_id INTEGER NOT NULL REFERENCES profiles(id) ON DELETE CASCADE,
    at         TEXT NOT NULL,
    delta      INTEGER NOT NULL,
    reason     TEXT NOT NULL,
    ref        TEXT NOT NULL DEFAULT ''
);

CREATE INDEX IF NOT EXISTS idx_ledger_profile ON xp_ledger(profile_id, at);

CREATE TABLE IF NOT EXISTS measurements (
    id         INTEGER PRIMARY KEY AUTOINCREMENT,
    profile_id INTEGER NOT NULL REFERENCES profiles(id) ON DELETE CASCADE,
    date       TEXT NOT NULL,
    weight_kg  REAL NOT NULL DEFAULT 0,
    waist_cm   REAL NOT NULL DEFAULT 0,
    arm_cm     REAL NOT NULL DEFAULT 0,
    chest_cm   REAL NOT NULL DEFAULT 0,
    body_fat   REAL NOT NULL DEFAULT 0,
    UNIQUE(profile_id, date)
);

CREATE TABLE IF NOT EXISTS trophies (
    profile_id  INTEGER NOT NULL REFERENCES profiles(id) ON DELETE CASCADE,
    trophy_key  TEXT NOT NULL,
    unlocked_at TEXT NOT NULL,
    seen        INTEGER NOT NULL DEFAULT 0,
    PRIMARY KEY(profile_id, trophy_key)
);

CREATE TABLE IF NOT EXISTS quest_claims (
    profile_id   INTEGER NOT NULL REFERENCES profiles(id) ON DELETE CASCADE,
    quest_key    TEXT NOT NULL,
    period_start TEXT NOT NULL,
    xp           INTEGER NOT NULL,
    claimed_at   TEXT NOT NULL,
    PRIMARY KEY(profile_id, quest_key, period_start)
);

CREATE TABLE IF NOT EXISTS friends (
    profile_id   INTEGER NOT NULL REFERENCES profiles(id) ON DELETE CASCADE,
    sync_id      TEXT NOT NULL,
    display_name TEXT NOT NULL,
    league_index INTEGER NOT NULL DEFAULT 0,
    rank_xp      INTEGER NOT NULL DEFAULT 0,
    streak       INTEGER NOT NULL DEFAULT 0,
    avatar_json  TEXT NOT NULL DEFAULT '{}',
    updated_at   TEXT NOT NULL,
    PRIMARY KEY(profile_id, sync_id)
);

CREATE TABLE IF NOT EXISTS session_drafts (
    profile_id INTEGER PRIMARY KEY REFERENCES profiles(id) ON DELETE CASCADE,
    json       TEXT NOT NULL,
    updated_at TEXT NOT NULL
);
