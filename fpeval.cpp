// WP3 — Đánh giá độ bền dưới nhiễu và nén MP3/AAC.
//   ./fpeval <thư_mục_nhạc> [--n 20] [--db fp.db]
// Bài đã có trong database: cắt ngẫu nhiên đoạn 5 s và 10 s, làm hỏng, đếm tỉ lệ nhận đúng.
// Bài KHÔNG có trong database: đếm tỉ lệ nhận nhầm. Ghi bảng ra màn hình và results.csv.
#include <algorithm>
#include <cstdio>
#include <functional>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>

#include "audio.h"
#include "config.h"
#include "database.h"
#include "matcher.h"

int main(int argc, char** argv) {
    if (argc < 2) { printf("Dung: ./fpeval <thu_muc> [--n 20] [--db fp.db]\n"); return 1; }
    std::string root = argv[1], dbpath = "fp.db";
    int N = 20;
    for (int i = 2; i + 1 < argc; i += 2) {
        if (std::string(argv[i]) == "--n") N = std::stoi(argv[i + 1]);
        if (std::string(argv[i]) == "--db") dbpath = argv[i + 1];
    }
    FingerprintDB db(dbpath);
    auto paths = db.all_paths();
    std::set<std::string> indexed(paths.begin(), paths.end());
    std::vector<std::string> known, unknown;
    for (auto& f : list_audio_files(root, 0)) (indexed.count(f) ? known : unknown).push_back(f);
    printf("%zu bai trong database, %zu bai la\n", known.size(), unknown.size());

    std::mt19937 rng(1);
    std::map<std::string, std::vector<float>> cache;
    // lấy ngẫu nhiên một đoạn dài L giây từ một file trong danh sách
    auto segment = [&](std::vector<std::string>& files, double L, std::string& which) {
        while (true) {
            which = files[rng() % files.size()];
            if (!cache.count(which)) {
                try { cache[which] = load_audio(which); } catch (...) { cache[which] = {}; }
            }
            auto& x = cache[which];
            size_t n = size_t(L * cfg::SAMPLE_RATE);
            if (x.size() <= n) continue;
            size_t s = rng() % (x.size() - n);
            return std::vector<float>(x.begin() + s, x.begin() + s + n);
        }
    };
    using Cond = std::function<std::vector<float>(const std::vector<float>&)>;
    std::vector<std::pair<std::string, Cond>> conds = {
        {"clean",          [](auto& x) { return x; }},
        {"white SNR 20dB", [&](auto& x) { return add_noise(x, 20, rng()); }},
        {"white SNR 10dB", [&](auto& x) { return add_noise(x, 10, rng()); }},
        {"white SNR 0dB",  [&](auto& x) { return add_noise(x, 0, rng()); }},
        {"MP3 64k",        [](auto& x) { return transcode(x, "mp3", "64k"); }},
        {"MP3 32k",        [](auto& x) { return transcode(x, "mp3", "32k"); }},
        {"AAC 64k",        [](auto& x) { return transcode(x, "aac", "64k"); }},
        {"AAC 32k",        [](auto& x) { return transcode(x, "aac", "32k"); }},
    };
    const std::vector<double> lengths = {5, 10};

    FILE* csv = fopen("results.csv", "w");
    fprintf(csv, "condition,length_s,truth,predicted,correct,score,ms\n");
    printf("\n| Dieu kien | doan 5 s | doan 10 s |\n|---|---|---|\n");
    double total_ms = 0;
    int total_q = 0;
    for (auto& [name, apply] : conds) {
        printf("| %s |", name.c_str());
        for (double L : lengths) {
            int ok = 0;
            for (int i = 0; i < N; i++) {
                std::string f;
                Result r = recognize(db, apply(segment(known, L, f)));
                bool correct = r.found && r.song.path == f;
                ok += correct;
                total_ms += r.ms;
                total_q++;
                fprintf(csv, "%s,%g,%s,%s,%d,%d,%.1f\n", name.c_str(), L, f.c_str(),
                        r.found ? r.song.name.c_str() : "-", correct, r.score, r.ms);
            }
            printf(" %.0f%% |", 100.0 * ok / N);
            fflush(stdout);
        }
        printf("\n");
    }
    if (!unknown.empty()) {
        printf("| bai la: nhan nham |");
        for (double L : lengths) {
            int wrong = 0;
            for (int i = 0; i < N; i++) {
                std::string f;
                Result r = recognize(db, segment(unknown, L, f));
                wrong += r.found;
                fprintf(csv, "unknown,%g,%s,%s,%d,%d,%.1f\n", L, f.c_str(), r.found ? r.song.name.c_str() : "-",
                        !r.found, r.score, r.ms);
            }
            printf(" %.0f%% |", 100.0 * wrong / N);
        }
        printf("\n");
    }
    fclose(csv);
    printf("\nMoi o = %d doan thu. Thoi gian xu ly trung binh %.0f ms/doan. Da luu results.csv\n", N, total_ms / total_q);
    return 0;
}