-- Defuse Together — SQLite schema (v1).
--
-- Sessions are primarily kept in memory (SessionManager). The DB acts as
-- a durable audit log: row inserted on creation, state column updated as
-- the session transitions. Restart recovery is a stretch goal — at v1 a
-- server restart drops all live sessions.

PRAGMA journal_mode = WAL;
PRAGMA foreign_keys = ON;

CREATE TABLE IF NOT EXISTS sessions (
    id           TEXT PRIMARY KEY,
    code         TEXT NOT NULL UNIQUE,
    state        TEXT NOT NULL CHECK (state IN (
        'waiting_for_players',
        'in_progress',
        'won',
        'lost'
    )),
    timer_seconds INTEGER NOT NULL,
    created_at   INTEGER NOT NULL,
    ended_at     INTEGER
);

CREATE INDEX IF NOT EXISTS idx_sessions_code ON sessions(code);

CREATE TABLE IF NOT EXISTS players (
    id         TEXT PRIMARY KEY,
    session_id TEXT NOT NULL,
    role       TEXT NOT NULL CHECK (role IN ('A', 'B')),
    token      TEXT NOT NULL UNIQUE,
    joined_at  INTEGER NOT NULL,
    FOREIGN KEY (session_id) REFERENCES sessions(id) ON DELETE CASCADE
);

CREATE INDEX IF NOT EXISTS idx_players_session ON players(session_id);
CREATE INDEX IF NOT EXISTS idx_players_token ON players(token);
