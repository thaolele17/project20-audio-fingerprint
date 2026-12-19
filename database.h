// WP2 — Database SQLite chứa vân tay.
//   songs(id, name, category, path, duration)        category = "song" | "ad"
//   fingerprints(hash, song_id, offset)  + chỉ mục trên hash
#pragma once
#include <sqlite3.h>
#include <string>
#include <utility>
#include <vector>
#include "fingerprint.h"

struct Song { int id = 0; std::string name, category, path; };

class FingerprintDB {
public:
    explicit FingerprintDB(const std::string& path);
    ~FingerprintDB();
    bool has_path(const std::string& path);
    int add_song(const std::string& name, const std::string& category, const std::string& path,
                 double duration, const std::vector<Hash>& hashes);
    void build_index();
    // mọi hash trùng -> cặp (song_id, offset_DB - offset_query)
    std::vector<std::pair<int, int>> lookup(const std::vector<Hash>& q);
    Song song(int id);
    std::vector<std::string> all_paths();
    long count(const std::string& table);
private:
    sqlite3* db_ = nullptr;
    void exec(const std::string& sql);
};