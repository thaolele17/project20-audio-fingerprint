// Chương trình chính:
//   ./fp index  <thư_mục> [--max 90] [--ad]                  tạo database
//   ./fp recog  <file> [--start 10] [--dur 5]                 nhận diện từ file
//   ./fp listen [--device plughw:3,0] [--seconds 8] [--loop] [--oled | --preview] [--file f]
//                                                              thiết bị: micro -> nhận diện -> màn hình
// Thêm --db <file> để đổi database (mặc định fp.db).
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "audio.h"
#include "config.h"
#include "database.h"
#include "fingerprint.h"
#include "matcher.h"
#include "oled.h"

namespace fs = std::filesystem;

void print_result(const Result& r) {
    if (r.found)
        printf("==> %s: %s  (diem %d, gap %.1f lan bai thu 2, dang o giay %.1f)\n",
               r.song.category == "ad" ? "QUANG CAO" : "BAI HAT", r.song.name.c_str(), r.score, r.ratio, r.offset_sec);
    else
        printf("==> Khong nhan ra (diem cao nhat %d, ti le %.1f)\n", r.score, r.ratio);
    printf("    %d hash, thoi gian xu ly %.0f ms\n", r.n_hashes, r.ms);
}

int main(int argc, char** argv) {
    if (argc < 2) { printf("Dung: ./fp index|recog|listen ... (xem dau file fp.cpp)\n"); return 1; }
    std::string mode = argv[1], target;
    std::map<std::string, std::string> opt;          // --khoa gia_tri  hoac  --co
    for (int i = 2; i < argc; i++) {
        std::string a = argv[i];
        if (a.rfind("--", 0) == 0) opt[a] = (i + 1 < argc && std::string(argv[i + 1]).rfind("--", 0) != 0) ? argv[++i] : "1";
        else target = a;
    }
    auto get = [&](const std::string& k, const std::string& def) { return opt.count(k) ? opt[k] : def; };
    FingerprintDB db(get("--db", "fp.db"));

    if (mode == "index") {
        auto files = list_audio_files(target, std::stoi(get("--max", "0")));
        std::string cat = opt.count("--ad") ? "ad" : "song";
        int done = 0;
        for (auto& f : files) {
            if (db.has_path(f)) continue;
            try {
                auto x = load_audio(f);
                db.add_song(fs::path(f).stem().string(), cat, f, double(x.size()) / cfg::SAMPLE_RATE, fingerprint(x));
            } catch (std::exception& e) {
                printf("  [bo qua] %s\n", f.c_str());   // file hỏng (VD jazz.00054.wav)
            }
            if (++done % 50 == 0) printf("  %d/%zu file\n", done, files.size());
        }
        db.build_index();
        printf("Xong. Database: %ld bai, %ld hash\n", db.count("songs"), db.count("fingerprints"));
    } else if (mode == "recog") {
        double start = std::stod(get("--start", "-1")), dur = std::stod(get("--dur", "-1"));
        print_result(recognize(db, load_audio(target, start, dur)));
    } else if (mode == "listen") {
        int sec = std::stoi(get("--seconds", "8"));
        std::unique_ptr<Oled> oled;
        if (opt.count("--oled") || opt.count("--preview")) oled = std::make_unique<Oled>(0x3C, opt.count("--preview"));
        do {
            if (oled) oled->screen("SONG/AD ID", "Dang nghe...", std::to_string(sec) + " giay");
            auto x = opt.count("--file") ? load_audio(get("--file", ""), 10, sec) : record_mic(sec, get("--device", ""));
            Result r = recognize(db, x);
            print_result(r);
            if (oled) {
                if (r.found) oled->screen(r.song.category == "ad" ? "QUANG CAO" : "BAI HAT", r.song.name,
                                          "diem " + std::to_string(r.score), std::to_string(int(r.ms)) + " ms");
                else oled->screen("KHONG NHAN RA", "Bai la", "diem " + std::to_string(r.score));
            }
            if (opt.count("--loop")) std::this_thread::sleep_for(std::chrono::seconds(3));
        } while (opt.count("--loop"));
    } else {
        printf("Che do khong hop le: %s\n", mode.c_str());
        return 1;
    }
    return 0;
}