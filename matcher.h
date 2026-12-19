// WP2 — Khớp theo độ lệch thời gian.
#pragma once
#include <vector>
#include "database.h"

struct Result {
    bool found = false;
    int score = 0;          // số hash trùng cùng một độ lệch
    double ratio = 0;       // điểm bài tốt nhất / điểm bài thứ hai
    double offset_sec = 0;  // đoạn ghi nằm ở giây thứ mấy trong bài
    Song song;
    int n_hashes = 0;
    double ms = 0;          // thời gian xử lý
};

Result recognize(FingerprintDB& db, const std::vector<float>& x);