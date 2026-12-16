-- schema.sql - SQLite schema for Khutwah (C++ edition)
-- Run automatically at startup by khutwah.cpp.

CREATE TABLE IF NOT EXISTS users (
  id            INTEGER PRIMARY KEY AUTOINCREMENT,
  email         TEXT NOT NULL UNIQUE,
  full_name     TEXT NOT NULL DEFAULT '',
  password_hash TEXT NOT NULL,
  salt          TEXT NOT NULL,
  is_admin      INTEGER NOT NULL DEFAULT 0,
  created_at    TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
);

CREATE TABLE IF NOT EXISTS sessions (
  token      TEXT PRIMARY KEY,
  user_id    INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,
  created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
);

CREATE TABLE IF NOT EXISTS prayers (
  id          INTEGER PRIMARY KEY AUTOINCREMENT,
  user_id     INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,
  prayer_date TEXT NOT NULL,
  prayer      TEXT NOT NULL,
  status      TEXT NOT NULL DEFAULT 'prayed',
  UNIQUE(user_id, prayer_date, prayer)
);

CREATE TABLE IF NOT EXISTS challenges (
  id           INTEGER PRIMARY KEY AUTOINCREMENT,
  title        TEXT NOT NULL,
  description  TEXT NOT NULL DEFAULT '',
  category     TEXT NOT NULL DEFAULT 'Qur''an',
  difficulty   TEXT NOT NULL DEFAULT 'Beginner',
  minutes      INTEGER NOT NULL DEFAULT 8,
  points       INTEGER NOT NULL DEFAULT 50,
  is_published INTEGER NOT NULL DEFAULT 1,
  created_at   TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
);

CREATE TABLE IF NOT EXISTS questions (
  id            INTEGER PRIMARY KEY AUTOINCREMENT,
  challenge_id  INTEGER NOT NULL REFERENCES challenges(id) ON DELETE CASCADE,
  prompt        TEXT NOT NULL,
  option_a      TEXT NOT NULL,
  option_b      TEXT NOT NULL,
  option_c      TEXT NOT NULL,
  option_d      TEXT NOT NULL,
  correct_index INTEGER NOT NULL DEFAULT 0,
  explanation   TEXT NOT NULL DEFAULT '',
  sort_order    INTEGER NOT NULL DEFAULT 0
);

CREATE TABLE IF NOT EXISTS user_challenges (
  id              INTEGER PRIMARY KEY AUTOINCREMENT,
  user_id         INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,
  challenge_id    INTEGER NOT NULL REFERENCES challenges(id) ON DELETE CASCADE,
  challenge_title TEXT NOT NULL,
  category        TEXT NOT NULL DEFAULT '',
  difficulty      TEXT NOT NULL DEFAULT '',
  status          TEXT NOT NULL DEFAULT 'active',
  current_index   INTEGER NOT NULL DEFAULT 0,
  correct_count   INTEGER NOT NULL DEFAULT 0,
  total_questions INTEGER NOT NULL DEFAULT 0,
  score           INTEGER NOT NULL DEFAULT 0,
  started_at      TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,
  completed_at    TEXT
);

CREATE INDEX IF NOT EXISTS idx_prayers_user_date ON prayers(user_id, prayer_date);
CREATE INDEX IF NOT EXISTS idx_questions_challenge ON questions(challenge_id);
CREATE INDEX IF NOT EXISTS idx_user_challenges_user ON user_challenges(user_id);

-- Starter content
INSERT OR IGNORE INTO challenges(id, title, description, category, difficulty, minutes, points, is_published)
VALUES (1, 'Foundations of Salah', 'The conditions, pillars and everyday details of the five daily prayers.', 'Fiqh', 'Beginner', 8, 50, 1);

INSERT OR IGNORE INTO questions(id, challenge_id, prompt, option_a, option_b, option_c, option_d, correct_index, explanation, sort_order)
VALUES
 (1, 1, 'How many prayers are obligatory each day?', 'Three', 'Five', 'Seven', 'Nine', 1, 'The five daily prayers are Fajr, Dhuhr, Asr, Maghrib and Isha.', 0),
 (2, 1, 'Which prayer is offered before sunrise?', 'Fajr', 'Dhuhr', 'Isha', 'Maghrib', 0, 'Fajr begins at true dawn and ends before sunrise.', 1),
 (3, 1, 'What is the first thing a Muslim is asked about on the Day of Judgement?', 'Fasting', 'Charity', 'Salah', 'Hajj', 2, 'The prayer is the first act of worship a person is questioned about.', 2);

INSERT OR IGNORE INTO challenges(id, title, description, category, difficulty, minutes, points, is_published)
VALUES (2, 'Names of Allah', 'Know the meanings of the beautiful names of Allah.', 'Aqeedah', 'Intermediate', 7, 60, 1);

INSERT OR IGNORE INTO questions(id, challenge_id, prompt, option_a, option_b, option_c, option_d, correct_index, explanation, sort_order)
VALUES
 (4, 2, 'What does Ar-Rahman mean?', 'The Most Merciful', 'The All-Knowing', 'The Provider', 'The Judge', 0, 'Ar-Rahman is the Most Compassionate, the Most Merciful.', 0),
 (5, 2, 'Which name means the All-Hearing?', 'Al-Basir', 'As-Sami', 'Al-Alim', 'Al-Khabir', 1, 'As-Sami is the All-Hearing; Al-Basir is the All-Seeing.', 1);
