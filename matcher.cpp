#include "matcher.h"
#include "config.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <unordered_map>

// Nếu đoạn ghi là bài X bắt đầu ở giây s thì mọi hash trùng có offset_DB - offset_query ≈ s.
// Đếm histogram (bài, độ lệch): bài có một cột cao vượt trội là bài đúng.
Result recognize(FingerprintDB& db, const std::vector<float>& x) {
    auto t0 = std::chrono::steady_clock::now();
    std::vector<Hash> q = fingerprint(x);
    auto pairs = db.lookup(q);

    auto key = [](int sid, int d) { return (int64_t(sid) << 32) | uint32_t(d + (1 << 30)); };
    std::unordered_map<int64_t, int> hist;
    for (auto& [sid, d] : pairs) hist[key(sid, d)]++;

    std::unordered_map<int, std::pair<int, int>> best;   // song_id -> (điểm, độ lệch)
    for (auto& [k, c] : hist) {
        int sid = int(k >> 32), d = int(uint32_t(k)) - (1 << 30);
        int score = c;                                   // cộng 2 cột hàng xóm (±1 frame)
        auto a = hist.find(key(sid, d - 1)), b = hist.find(key(sid, d + 1));
        if (a != hist.end()) score += a->second;
        if (b != hist.end()) score += b->second;
        auto it = best.find(sid);
        if (it == best.end() || score > it->second.first) best[sid] = {score, d};
    }
    Result r;
    r.n_hashes = q.size();
    int top_id = -1, top = 0, second = 0, top_d = 0;
    for (auto& [sid, sd] : best) {
        if (sd.first > top) { second = top; top = sd.first; top_id = sid; top_d = sd.second; }
        else if (sd.first > second) second = sd.first;
    }
    if (top_id >= 0) {
        r.score = top;
        r.ratio = double(top) / std::max(second, 1);
        r.offset_sec = top_d * cfg::FRAME_SEC;
        r.song = db.song(top_id);
        r.found = r.score >= cfg::MIN_SCORE && r.ratio >= cfg::MIN_RATIO;
    }
    r.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return r;
}