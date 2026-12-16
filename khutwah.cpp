// khutwah.cpp - Khutwah: Islamic quiz & prayer tracker
// C++17 backend + browser GUI. No Qt, no widgets: the C++ server serves the UI.
//
// Put these files in one folder:
//   khutwah.cpp  schema.sql  ui.html  httplib.h  json.hpp  sqlite3.c  sqlite3.h
//
// Build (Windows, MinGW / MSYS2):
//   g++ -std=c++17 -O2 khutwah.cpp sqlite3.c -o khutwah.exe -lws2_32
// Build (Linux / macOS):
//   g++ -std=c++17 -O2 khutwah.cpp sqlite3.c -o khutwah -lpthread -ldl
// Run:
//   ./khutwah 8080      then open http://localhost:8080

#include "httplib.h"
#include "json.hpp"
#include "sqlite3.h"

#include <cstdint>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using json = nlohmann::json;

// ---------------------------------------------------------------------------
// SHA-256 (salted password hashing)
// ---------------------------------------------------------------------------
namespace sha256 {
static const uint32_t K[64] = {
  0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
  0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
  0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
  0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
  0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
  0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
  0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
  0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
};
inline uint32_t rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

std::string hash(const std::string& input) {
  std::vector<uint8_t> msg(input.begin(), input.end());
  uint64_t bitlen = (uint64_t)msg.size() * 8;
  msg.push_back(0x80);
  while (msg.size() % 64 != 56) msg.push_back(0);
  for (int i = 7; i >= 0; --i) msg.push_back((uint8_t)((bitlen >> (i * 8)) & 0xff));

  uint32_t h[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
  for (size_t chunk = 0; chunk < msg.size(); chunk += 64) {
    uint32_t w[64];
    for (int i = 0; i < 16; ++i)
      w[i] = (msg[chunk + i*4] << 24) | (msg[chunk + i*4 + 1] << 16) | (msg[chunk + i*4 + 2] << 8) | msg[chunk + i*4 + 3];
    for (int i = 16; i < 64; ++i) {
      uint32_t s0 = rotr(w[i-15], 7) ^ rotr(w[i-15], 18) ^ (w[i-15] >> 3);
      uint32_t s1 = rotr(w[i-2], 17) ^ rotr(w[i-2], 19) ^ (w[i-2] >> 10);
      w[i] = w[i-16] + s0 + w[i-7] + s1;
    }
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 64; ++i) {
      uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
      uint32_t ch = (e & f) ^ (~e & g);
      uint32_t t1 = hh + S1 + ch + K[i] + w[i];
      uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
      uint32_t mj = (a & b) ^ (a & c) ^ (b & c);
      uint32_t t2 = S0 + mj;
      hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
  }
  std::ostringstream out;
  for (int i = 0; i < 8; ++i) out << std::hex << std::setw(8) << std::setfill('0') << h[i];
  return out.str();
}
} // namespace sha256

// ---------------------------------------------------------------------------
// Database
// ---------------------------------------------------------------------------
static sqlite3* db = nullptr;

void exec(const std::string& sql) {
  char* err = nullptr;
  if (sqlite3_exec(db, sql.c_str(), nullptr, nullptr, &err) != SQLITE_OK) {
    std::string message = err ? err : "sql error";
    sqlite3_free(err);
    throw std::runtime_error(message);
  }
}

struct Stmt {
  sqlite3_stmt* s = nullptr;
  explicit Stmt(const std::string& sql) {
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &s, nullptr) != SQLITE_OK)
      throw std::runtime_error(sqlite3_errmsg(db));
  }
  ~Stmt() { sqlite3_finalize(s); }
  Stmt& bind(int i, const std::string& v) { sqlite3_bind_text(s, i, v.c_str(), -1, SQLITE_TRANSIENT); return *this; }
  Stmt& bind(int i, int v) { sqlite3_bind_int(s, i, v); return *this; }
  Stmt& bind(int i, double v) { sqlite3_bind_double(s, i, v); return *this; }
  bool row() { return sqlite3_step(s) == SQLITE_ROW; }
  bool done() { return sqlite3_step(s) == SQLITE_DONE; }
  std::string text(int i) { const unsigned char* p = sqlite3_column_text(s, i); return p ? (const char*)p : ""; }
  int integer(int i) { return sqlite3_column_int(s, i); }
  double real(int i) { return sqlite3_column_double(s, i); }
};

std::string random_hex(size_t bytes) {
  std::random_device rd;
  std::mt19937 gen(rd());
  std::uniform_int_distribution<int> dist(0, 255);
  std::ostringstream out;
  for (size_t i = 0; i < bytes; ++i) out << std::hex << std::setw(2) << std::setfill('0') << dist(gen);
  return out.str();
}

// ---------------------------------------------------------------------------
// Sessions
// ---------------------------------------------------------------------------
struct User {
  int id = 0;
  std::string email;
  std::string name;
  bool admin = false;
};

std::string create_session(int user_id) {
  std::string token = sha256::hash(random_hex(16) + std::to_string(std::time(nullptr)));
  Stmt st("INSERT INTO sessions(token, user_id) VALUES(?, ?)");
  st.bind(1, token).bind(2, user_id).done();
  return token;
}

bool current_user(const httplib::Request& req, User& out) {
  std::string header = req.get_header_value("Authorization");
  if (header.rfind("Bearer ", 0) != 0) return false;
  Stmt st("SELECT u.id, u.email, u.full_name, u.is_admin FROM sessions s "
          "JOIN users u ON u.id = s.user_id WHERE s.token = ?");
  st.bind(1, header.substr(7));
  if (!st.row()) return false;
  out.id = st.integer(0);
  out.email = st.text(1);
  out.name = st.text(2);
  out.admin = st.integer(3) != 0;
  return true;
}

// ---------------------------------------------------------------------------
// Backend operations
// (the same names as the stored procedures the frontend was designed around)
// ---------------------------------------------------------------------------
json GetDailyPrayers(int user_id, const std::string& date) {
  json prayers = json::object();
  Stmt st("SELECT prayer, status FROM prayers WHERE user_id = ? AND prayer_date = ?");
  st.bind(1, user_id).bind(2, date);
  while (st.row()) prayers[st.text(0)] = st.text(1);
  return {{"date", date}, {"prayers", prayers}};
}

void MarkPrayer(int user_id, const std::string& date, const std::string& prayer, const std::string& status) {
  Stmt st("INSERT INTO prayers(user_id, prayer_date, prayer, status) VALUES(?, ?, ?, ?) "
          "ON CONFLICT(user_id, prayer_date, prayer) DO UPDATE SET status = excluded.status");
  st.bind(1, user_id).bind(2, date).bind(3, prayer).bind(4, status).done();
}

void UndoPrayer(int user_id, const std::string& date, const std::string& prayer) {
  Stmt st("DELETE FROM prayers WHERE user_id = ? AND prayer_date = ? AND prayer = ?");
  st.bind(1, user_id).bind(2, date).bind(3, prayer).done();
}

json GetPrayerStatistics(int user_id, int days) {
  std::string window = "-" + std::to_string(days) + " day";
  json per_prayer = json::object();
  int total = 0, prayed_total = 0;

  Stmt st("SELECT prayer, status, COUNT(*) FROM prayers WHERE user_id = ? AND prayer_date >= date('now', ?) "
          "GROUP BY prayer, status");
  st.bind(1, user_id).bind(2, window);
  while (st.row()) {
    std::string prayer = st.text(0);
    std::string status = st.text(1);
    int count = st.integer(2);
    if (!per_prayer.contains(prayer))
      per_prayer[prayer] = {{"prayed", 0}, {"qada", 0}, {"missed", 0}, {"total", 0}};
    per_prayer[prayer][status] = count;
    per_prayer[prayer]["total"] = per_prayer[prayer]["total"].get<int>() + count;
    total += count;
    if (status == "prayed") prayed_total += count;
  }

  json series = json::array();
  Stmt days_st("SELECT prayer_date, "
               "SUM(CASE WHEN status = 'prayed' THEN 1 ELSE 0 END), "
               "SUM(CASE WHEN status = 'qada' THEN 1 ELSE 0 END), "
               "SUM(CASE WHEN status = 'missed' THEN 1 ELSE 0 END) "
               "FROM prayers WHERE user_id = ? AND prayer_date >= date('now', '-6 day') "
               "GROUP BY prayer_date ORDER BY prayer_date");
  days_st.bind(1, user_id);
  while (days_st.row()) {
    series.push_back({{"date", days_st.text(0)},
                      {"prayed", days_st.integer(1)},
                      {"qada", days_st.integer(2)},
                      {"missed", days_st.integer(3)}});
  }

  int streak = 0, expected = -1;
  Stmt streak_st("SELECT prayer_date, CAST(julianday('now', 'localtime') - julianday(prayer_date) AS INTEGER) AS ago "
                 "FROM prayers WHERE user_id = ? AND status = 'prayed' "
                 "GROUP BY prayer_date HAVING COUNT(*) = 5 ORDER BY prayer_date DESC LIMIT 400");
  streak_st.bind(1, user_id);
  while (streak_st.row()) {
    int ago = streak_st.integer(1);
    if (expected < 0) {
      if (ago == 0) { streak = 1; expected = 1; }
      else if (ago == 1) { streak = 1; expected = 2; }
      else break;
    } else if (ago == expected) {
      ++streak; ++expected;
    } else {
      break;
    }
  }

  return {{"streak", streak},
          {"rate", total ? (int)(prayed_total * 100 / total) : 0},
          {"total", total},
          {"prayed_total", prayed_total},
          {"per_prayer", per_prayer},
          {"series", series}};
}

json GetAllChallenges(bool include_drafts) {
  json list = json::array();
  std::string sql =
      "SELECT c.id, c.title, c.description, c.category, c.difficulty, c.minutes, c.points, c.is_published, "
      "(SELECT COUNT(*) FROM questions q WHERE q.challenge_id = c.id) "
      "FROM challenges c ";
  if (!include_drafts) sql += "WHERE c.is_published = 1 ";
  sql += "ORDER BY c.id DESC";
  Stmt st(sql);
  while (st.row()) {
    list.push_back({{"id", st.integer(0)}, {"title", st.text(1)}, {"description", st.text(2)},
                    {"category", st.text(3)}, {"difficulty", st.text(4)}, {"minutes", st.integer(5)},
                    {"points", st.integer(6)}, {"published", st.integer(7) != 0},
                    {"question_count", st.integer(8)}});
  }
  return list;
}

json GetChallengeQuestions(int challenge_id) {
  json list = json::array();
  Stmt st("SELECT id, prompt, option_a, option_b, option_c, option_d, correct_index, explanation "
          "FROM questions WHERE challenge_id = ? ORDER BY sort_order, id");
  st.bind(1, challenge_id);
  while (st.row()) {
    list.push_back({{"id", st.integer(0)}, {"prompt", st.text(1)},
                    {"options", json::array({st.text(2), st.text(3), st.text(4), st.text(5)})},
                    {"correct_index", st.integer(6)}, {"explanation", st.text(7)}});
  }
  return list;
}

int CreateChallenge(const json& body) {
  exec("BEGIN");
  Stmt st("INSERT INTO challenges(title, description, category, difficulty, minutes, points, is_published) "
          "VALUES(?, ?, ?, ?, ?, ?, ?)");
  st.bind(1, body.value("title", "Untitled"))
    .bind(2, body.value("description", ""))
    .bind(3, body.value("category", "Qur'an"))
    .bind(4, body.value("difficulty", "Beginner"))
    .bind(5, body.value("minutes", 8))
    .bind(6, body.value("points", 50))
    .bind(7, body.value("published", true) ? 1 : 0)
    .done();
  int id = (int)sqlite3_last_insert_rowid(db);

  int order = 0;
  for (const auto& q : body.value("questions", json::array())) {
    auto options = q.value("options", json::array({"", "", "", ""}));
    Stmt qs("INSERT INTO questions(challenge_id, prompt, option_a, option_b, option_c, option_d, "
            "correct_index, explanation, sort_order) VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?)");
    qs.bind(1, id)
      .bind(2, q.value("prompt", ""))
      .bind(3, options.size() > 0 ? options[0].get<std::string>() : "")
      .bind(4, options.size() > 1 ? options[1].get<std::string>() : "")
      .bind(5, options.size() > 2 ? options[2].get<std::string>() : "")
      .bind(6, options.size() > 3 ? options[3].get<std::string>() : "")
      .bind(7, q.value("correct_index", 0))
      .bind(8, q.value("explanation", ""))
      .bind(9, order++)
      .done();
  }
  exec("COMMIT");
  return id;
}

void UpdateChallenge(int id, const json& body) {
  exec("BEGIN");
  Stmt st("UPDATE challenges SET title = ?, description = ?, category = ?, difficulty = ?, "
          "minutes = ?, points = ?, is_published = ? WHERE id = ?");
  st.bind(1, body.value("title", "Untitled"))
    .bind(2, body.value("description", ""))
    .bind(3, body.value("category", "Qur'an"))
    .bind(4, body.value("difficulty", "Beginner"))
    .bind(5, body.value("minutes", 8))
    .bind(6, body.value("points", 50))
    .bind(7, body.value("published", true) ? 1 : 0)
    .bind(8, id)
    .done();
  Stmt del("DELETE FROM questions WHERE challenge_id = ?");
  del.bind(1, id).done();
  exec("COMMIT");
  if (body.contains("questions")) {
    json copy = body;
    copy.erase("questions");
    exec("BEGIN");
    int order = 0;
    for (const auto& q : body["questions"]) {
      auto options = q.value("options", json::array({"", "", "", ""}));
      Stmt qs("INSERT INTO questions(challenge_id, prompt, option_a, option_b, option_c, option_d, "
              "correct_index, explanation, sort_order) VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?)");
      qs.bind(1, id)
        .bind(2, q.value("prompt", ""))
        .bind(3, options.size() > 0 ? options[0].get<std::string>() : "")
        .bind(4, options.size() > 1 ? options[1].get<std::string>() : "")
        .bind(5, options.size() > 2 ? options[2].get<std::string>() : "")
        .bind(6, options.size() > 3 ? options[3].get<std::string>() : "")
        .bind(7, q.value("correct_index", 0))
        .bind(8, q.value("explanation", ""))
        .bind(9, order++)
        .done();
    }
    exec("COMMIT");
  }
}

void DeleteChallenge(int id) {
  exec("BEGIN");
  Stmt q("DELETE FROM questions WHERE challenge_id = ?");
  q.bind(1, id).done();
  Stmt c("DELETE FROM user_challenges WHERE challenge_id = ?");
  c.bind(1, id).done();
  Stmt d("DELETE FROM challenges WHERE id = ?");
  d.bind(1, id).done();
  exec("COMMIT");
}

json GetUserChallenges(int user_id) {
  json list = json::array();
  Stmt st("SELECT id, challenge_id, challenge_title, category, difficulty, status, current_index, "
          "correct_count, total_questions, score FROM user_challenges WHERE user_id = ? ORDER BY id DESC");
  st.bind(1, user_id);
  while (st.row()) {
    list.push_back({{"id", st.integer(0)}, {"challenge_id", st.integer(1)}, {"title", st.text(2)},
                    {"category", st.text(3)}, {"difficulty", st.text(4)}, {"status", st.text(5)},
                    {"current_index", st.integer(6)}, {"correct_count", st.integer(7)},
                    {"total_questions", st.integer(8)}, {"score", st.integer(9)}});
  }
  return list;
}

json GetUserChallengeByID(int user_id, int id) {
  Stmt st("SELECT id, challenge_id, challenge_title, category, difficulty, status, current_index, "
          "correct_count, total_questions, score FROM user_challenges WHERE id = ? AND user_id = ?");
  st.bind(1, id).bind(2, user_id);
  if (!st.row()) throw std::runtime_error("not found");
  return {{"id", st.integer(0)}, {"challenge_id", st.integer(1)}, {"title", st.text(2)},
          {"category", st.text(3)}, {"difficulty", st.text(4)}, {"status", st.text(5)},
          {"current_index", st.integer(6)}, {"correct_count", st.integer(7)},
          {"total_questions", st.integer(8)}, {"score", st.integer(9)}};
}

int CreateUserChallenge(int user_id, int challenge_id) {
  Stmt ch("SELECT title, category, difficulty, (SELECT COUNT(*) FROM questions WHERE challenge_id = c.id) "
          "FROM challenges c WHERE c.id = ?");
  ch.bind(1, challenge_id);
  if (!ch.row()) throw std::runtime_error("challenge not found");
  Stmt st("INSERT INTO user_challenges(user_id, challenge_id, challenge_title, category, difficulty, "
          "status, current_index, correct_count, total_questions, score) VALUES(?, ?, ?, ?, ?, 'active', 0, 0, ?, 0)");
  st.bind(1, user_id).bind(2, challenge_id).bind(3, ch.text(0)).bind(4, ch.text(1)).bind(5, ch.text(2))
    .bind(6, ch.integer(3)).done();
  return (int)sqlite3_last_insert_rowid(db);
}

void UpdateUserChallenge(int user_id, int id, const json& body) {
  json current = GetUserChallengeByID(user_id, id);
  int index = body.value("current_index", current["current_index"].get<int>());
  int correct = body.value("correct_count", current["correct_count"].get<int>());
  std::string status = body.value("status", current["status"].get<std::string>());
  int total = current["total_questions"].get<int>();
  int score = total ? (correct * 100 / total) : 0;
  Stmt st("UPDATE user_challenges SET current_index = ?, correct_count = ?, status = ?, score = ? WHERE id = ? AND user_id = ?");
  st.bind(1, index).bind(2, correct).bind(3, status).bind(4, score).bind(5, id).bind(6, user_id).done();
}

void AbandonUserChallenge(int user_id, int id) {
  Stmt st("UPDATE user_challenges SET status = 'abandoned' WHERE id = ? AND user_id = ?");
  st.bind(1, id).bind(2, user_id).done();
}

void DeleteUserChallenge(int user_id, int id) {
  Stmt st("DELETE FROM user_challenges WHERE id = ? AND user_id = ?");
  st.bind(1, id).bind(2, user_id).done();
}

// ---------------------------------------------------------------------------
// HTTP plumbing
// ---------------------------------------------------------------------------
void send_json(httplib::Response& res, const json& body, int status = 200) {
  res.status = status;
  res.set_content(body.dump(), "application/json");
}

void send_error(httplib::Response& res, int status, const std::string& message) {
  send_json(res, {{"error", message}}, status);
}

bool require_user(const httplib::Request& req, httplib::Response& res, User& user) {
  if (current_user(req, user)) return true;
  send_error(res, 401, "Please sign in");
  return false;
}

bool require_admin(const httplib::Request& req, httplib::Response& res, User& user) {
  if (!require_user(req, res, user)) return false;
  if (user.admin) return true;
  send_error(res, 403, "Admins only");
  return false;
}

bool valid_prayer(const std::string& p) {
  return p == "Fajr" || p == "Dhuhr" || p == "Asr" || p == "Maghrib" || p == "Isha";
}

bool valid_status(const std::string& s) {
  return s == "prayed" || s == "qada" || s == "missed";
}

int main(int argc, char** argv) {
  int port = argc > 1 ? std::stoi(argv[1]) : 8080;

  if (sqlite3_open("khutwah.db", &db) != SQLITE_OK) {
    std::cerr << "Could not open khutwah.db\n";
    return 1;
  }
  {
    std::ifstream schema("schema.sql");
    if (schema) {
      std::stringstream buffer;
      buffer << schema.rdbuf();
      exec(buffer.str());
    }
  }

  httplib::Server server;

  server.set_exception_handler([](const httplib::Request&, httplib::Response& res, std::exception_ptr ep) {
    try { std::rethrow_exception(ep); }
    catch (const std::exception& e) { send_error(res, 500, e.what()); }
    catch (...) { send_error(res, 500, "server error"); }
  });

  // ---- accounts -----------------------------------------------------------
  server.Post("/api/register", [](const httplib::Request& req, httplib::Response& res) {
    json body = json::parse(req.body);
    std::string email = body.value("email", "");
    std::string password = body.value("password", "");
    std::string name = body.value("name", "");
    if (email.size() < 5 || password.size() < 6) {
      send_error(res, 400, "Email and a password of at least 6 characters are required");
      return;
    }
    Stmt check("SELECT id FROM users WHERE email = ?");
    check.bind(1, email);
    if (check.row()) { send_error(res, 409, "That email already has an account"); return; }

    int count = 0;
    { Stmt c("SELECT COUNT(*) FROM users"); if (c.row()) count = c.integer(0); }

    std::string salt = random_hex(8);
    std::string hash = sha256::hash(salt + password);
    Stmt st("INSERT INTO users(email, full_name, password_hash, salt, is_admin) VALUES(?, ?, ?, ?, ?)");
    st.bind(1, email).bind(2, name.empty() ? email : name).bind(3, hash).bind(4, salt).bind(5, count == 0 ? 1 : 0).done();
    int id = (int)sqlite3_last_insert_rowid(db);
    send_json(res, {{"token", create_session(id)},
                    {"user", {{"id", id}, {"email", email}, {"name", name}, {"admin", count == 0}}}});
  });

  server.Post("/api/login", [](const httplib::Request& req, httplib::Response& res) {
    json body = json::parse(req.body);
    Stmt st("SELECT id, email, full_name, password_hash, salt, is_admin FROM users WHERE email = ?");
    st.bind(1, body.value("email", ""));
    if (!st.row() || sha256::hash(st.text(4) + body.value("password", "")) != st.text(3)) {
      send_error(res, 401, "Wrong email or password");
      return;
    }
    send_json(res, {{"token", create_session(st.integer(0))},
                    {"user", {{"id", st.integer(0)}, {"email", st.text(1)}, {"name", st.text(2)},
                              {"admin", st.integer(5) != 0}}}});
  });

  server.Post("/api/logout", [](const httplib::Request& req, httplib::Response& res) {
    std::string header = req.get_header_value("Authorization");
    if (header.rfind("Bearer ", 0) == 0) {
      Stmt st("DELETE FROM sessions WHERE token = ?");
      st.bind(1, header.substr(7)).done();
    }
    send_json(res, {{"ok", true}});
  });

  server.Get("/api/me", [](const httplib::Request& req, httplib::Response& res) {
    User user;
    if (!require_user(req, res, user)) return;
    send_json(res, {{"id", user.id}, {"email", user.email}, {"name", user.name}, {"admin", user.admin}});
  });

  // ---- prayer tracker -----------------------------------------------------
  server.Get("/api/prayers", [](const httplib::Request& req, httplib::Response& res) {
    User user;
    if (!require_user(req, res, user)) return;
    send_json(res, GetDailyPrayers(user.id, req.get_param_value("date")));
  });

  server.Post("/api/prayers", [](const httplib::Request& req, httplib::Response& res) {
    User user;
    if (!require_user(req, res, user)) return;
    json body = json::parse(req.body);
    std::string date = body.value("date", "");
    std::string prayer = body.value("prayer", "");
    std::string status = body.value("status", "prayed");
    if (date.size() != 10 || !valid_prayer(prayer) || !valid_status(status)) {
      send_error(res, 400, "Invalid prayer entry");
      return;
    }
    MarkPrayer(user.id, date, prayer, status);
    send_json(res, GetDailyPrayers(user.id, date));
  });

  server.Delete("/api/prayers", [](const httplib::Request& req, httplib::Response& res) {
    User user;
    if (!require_user(req, res, user)) return;
    std::string date = req.get_param_value("date");
    std::string prayer = req.get_param_value("prayer");
    if (date.size() != 10 || !valid_prayer(prayer)) { send_error(res, 400, "Invalid prayer entry"); return; }
    UndoPrayer(user.id, date, prayer);
    send_json(res, GetDailyPrayers(user.id, date));
  });

  server.Get("/api/prayers/stats", [](const httplib::Request& req, httplib::Response& res) {
    User user;
    if (!require_user(req, res, user)) return;
    int days = req.has_param("days") ? std::stoi(req.get_param_value("days")) : 30;
    if (days < 1 || days > 365) days = 30;
    send_json(res, GetPrayerStatistics(user.id, days));
  });

  // ---- challenges ---------------------------------------------------------
  server.Get("/api/challenges", [](const httplib::Request& req, httplib::Response& res) {
    User user;
    if (!require_user(req, res, user)) return;
    send_json(res, {{"challenges", GetAllChallenges(user.admin)}});
  });

  server.Get(R"(/api/challenges/(\d+)/questions)", [](const httplib::Request& req, httplib::Response& res) {
    User user;
    if (!require_user(req, res, user)) return;
    send_json(res, {{"questions", GetChallengeQuestions(std::stoi(req.matches[1]))}});
  });

  server.Post("/api/challenges", [](const httplib::Request& req, httplib::Response& res) {
    User user;
    if (!require_admin(req, res, user)) return;
    send_json(res, {{"id", CreateChallenge(json::parse(req.body))}}, 201);
  });

  server.Put(R"(/api/challenges/(\d+))", [](const httplib::Request& req, httplib::Response& res) {
    User user;
    if (!require_admin(req, res, user)) return;
    UpdateChallenge(std::stoi(req.matches[1]), json::parse(req.body));
    send_json(res, {{"ok", true}});
  });

  server.Delete(R"(/api/challenges/(\d+))", [](const httplib::Request& req, httplib::Response& res) {
    User user;
    if (!require_admin(req, res, user)) return;
    DeleteChallenge(std::stoi(req.matches[1]));
    send_json(res, {{"ok", true}});
  });

  // ---- my challenges ------------------------------------------------------
  server.Get("/api/my-challenges", [](const httplib::Request& req, httplib::Response& res) {
    User user;
    if (!require_user(req, res, user)) return;
    send_json(res, {{"challenges", GetUserChallenges(user.id)}});
  });

  server.Get(R"(/api/my-challenges/(\d+))", [](const httplib::Request& req, httplib::Response& res) {
    User user;
    if (!require_user(req, res, user)) return;
    send_json(res, GetUserChallengeByID(user.id, std::stoi(req.matches[1])));
  });

  server.Post("/api/my-challenges", [](const httplib::Request& req, httplib::Response& res) {
    User user;
    if (!require_user(req, res, user)) return;
    json body = json::parse(req.body);
    int id = CreateUserChallenge(user.id, body.value("challenge_id", 0));
    send_json(res, GetUserChallengeByID(user.id, id), 201);
  });

  server.Put(R"(/api/my-challenges/(\d+))", [](const httplib::Request& req, httplib::Response& res) {
    User user;
    if (!require_user(req, res, user)) return;
    int id = std::stoi(req.matches[1]);
    UpdateUserChallenge(user.id, id, json::parse(req.body));
    send_json(res, GetUserChallengeByID(user.id, id));
  });

  server.Post(R"(/api/my-challenges/(\d+)/abandon)", [](const httplib::Request& req, httplib::Response& res) {
    User user;
    if (!require_user(req, res, user)) return;
    AbandonUserChallenge(user.id, std::stoi(req.matches[1]));
    send_json(res, {{"ok", true}});
  });

  server.Delete(R"(/api/my-challenges/(\d+))", [](const httplib::Request& req, httplib::Response& res) {
    User user;
    if (!require_user(req, res, user)) return;
    DeleteUserChallenge(user.id, std::stoi(req.matches[1]));
    send_json(res, {{"ok", true}});
  });

  // ---- the GUI ------------------------------------------------------------
  server.Get("/", [](const httplib::Request&, httplib::Response& res) {
    std::ifstream file("ui.html");
    if (!file) {
      res.status = 500;
      res.set_content("ui.html was not found. Run the server from the folder that holds it.", "text/plain");
      return;
    }
    std::stringstream buffer;
    buffer << file.rdbuf();
    res.set_content(buffer.str(), "text/html");
  });

  std::cout << "Khutwah is running: http://localhost:" << port << "\n";
  server.listen("0.0.0.0", port);
  sqlite3_close(db);
  return 0;
}
