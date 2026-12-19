#include "database.h"
#include <stdexcept>

void FingerprintDB::exec(const std::string& sql) {
    char* err = nullptr;
    if (sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &err) != SQLITE_OK) {
        std::string e = err ? err : "?";
        sqlite3_free(err);
        throw std::runtime_error("SQLite: " + e);
    }
}

FingerprintDB::FingerprintDB(const std::string& path) {
    if (sqlite3_open(path.c_str(), &db_) != SQLITE_OK) throw std::runtime_error("Không mở được " + path);
    exec("PRAGMA journal_mode=WAL; PRAGMA synchronous=NORMAL;");
    exec("CREATE TABLE IF NOT EXISTS songs (id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL,"
         " category TEXT NOT NULL DEFAULT 'song', path TEXT UNIQUE, duration REAL);"
         "CREATE TABLE IF NOT EXISTS fingerprints (hash INTEGER NOT NULL, song_id INTEGER NOT NULL,"
         " offset INTEGER NOT NULL);");
}

FingerprintDB::~FingerprintDB() { sqlite3_close(db_); }

bool FingerprintDB::has_path(const std::string& path) {
    sqlite3_stmt* st;
    sqlite3_prepare_v2(db_, "SELECT 1 FROM songs WHERE path=?", -1, &st, nullptr);
    sqlite3_bind_text(st, 1, path.c_str(), -1, SQLITE_TRANSIENT);
    bool found = sqlite3_step(st) == SQLITE_ROW;
    sqlite3_finalize(st);
    return found;
}

int FingerprintDB::add_song(const std::string& name, const std::string& category, const std::string& path,
                            double duration, const std::vector<Hash>& hashes) {
    exec("BEGIN");                                   // gói mọi INSERT vào 1 giao dịch -> nhanh hơn rất nhiều
    sqlite3_stmt* st;
    sqlite3_prepare_v2(db_, "INSERT INTO songs(name, category, path, duration) VALUES (?,?,?,?)", -1, &st, nullptr);
    sqlite3_bind_text(st, 1, name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 2, category.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 3, path.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_double(st, 4, duration);
    sqlite3_step(st);
    sqlite3_finalize(st);
    int id = (int)sqlite3_last_insert_rowid(db_);

    sqlite3_prepare_v2(db_, "INSERT INTO fingerprints(hash, song_id, offset) VALUES (?,?,?)", -1, &st, nullptr);
    for (const Hash& h : hashes) {
        sqlite3_bind_int64(st, 1, h.h);
        sqlite3_bind_int(st, 2, id);
        sqlite3_bind_int(st, 3, h.t);
        sqlite3_step(st);
        sqlite3_reset(st);
    }
    sqlite3_finalize(st);
    exec("COMMIT");
    return id;
}

void FingerprintDB::build_index() { exec("CREATE INDEX IF NOT EXISTS idx_hash ON fingerprints(hash)"); }

std::vector<std::pair<int, int>> FingerprintDB::lookup(const std::vector<Hash>& q) {
    // đưa hash của đoạn ghi vào bảng tạm rồi JOIN với bảng fingerprints (dùng chỉ mục idx_hash)
    exec("CREATE TEMP TABLE IF NOT EXISTS q(hash INTEGER, t INTEGER); DELETE FROM q; BEGIN");
    sqlite3_stmt* st;
    sqlite3_prepare_v2(db_, "INSERT INTO q VALUES (?,?)", -1, &st, nullptr);
    for (const Hash& h : q) {
        sqlite3_bind_int64(st, 1, h.h);
        sqlite3_bind_int(st, 2, h.t);
        sqlite3_step(st);
        sqlite3_reset(st);
    }
    sqlite3_finalize(st);
    exec("COMMIT");
    std::vector<std::pair<int, int>> out;
    sqlite3_prepare_v2(db_, "SELECT f.song_id, f.offset - q.t FROM q JOIN fingerprints f ON f.hash = q.hash",
                       -1, &st, nullptr);
    while (sqlite3_step(st) == SQLITE_ROW) out.push_back({sqlite3_column_int(st, 0), sqlite3_column_int(st, 1)});
    sqlite3_finalize(st);
    return out;
}

Song FingerprintDB::song(int id) {
    Song s;
    sqlite3_stmt* st;
    sqlite3_prepare_v2(db_, "SELECT id, name, category, path FROM songs WHERE id=?", -1, &st, nullptr);
    sqlite3_bind_int(st, 1, id);
    if (sqlite3_step(st) == SQLITE_ROW) {
        s.id = sqlite3_column_int(st, 0);
        s.name = (const char*)sqlite3_column_text(st, 1);
        s.category = (const char*)sqlite3_column_text(st, 2);
        s.path = (const char*)sqlite3_column_text(st, 3);
    }
    sqlite3_finalize(st);
    return s;
}

std::vector<std::string> FingerprintDB::all_paths() {
    std::vector<std::string> v;
    sqlite3_stmt* st;
    sqlite3_prepare_v2(db_, "SELECT path FROM songs", -1, &st, nullptr);
    while (sqlite3_step(st) == SQLITE_ROW) v.push_back((const char*)sqlite3_column_text(st, 0));
    sqlite3_finalize(st);
    return v;
}

long FingerprintDB::count(const std::string& table) {
    sqlite3_stmt* st;
    sqlite3_prepare_v2(db_, ("SELECT COUNT(*) FROM " + table).c_str(), -1, &st, nullptr);
    sqlite3_step(st);
    long n = sqlite3_column_int64(st, 0);
    sqlite3_finalize(st);
    return n;
}