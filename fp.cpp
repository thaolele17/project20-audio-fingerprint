// Chương trình chính:
//   ./fp index  <thư_mục> [--max 90] [--ad]                  tạo database
//   ./fp recog  <file> [--start 10] [--dur 5]                 nhận diện từ file
//   ./fp listen [--device plughw:3,0] [--seconds 8] [--loop] [--file f]   nghe micro, in ra Terminal
//   ./fp listen --gui [--device plughw:3,0] [--window] [--file f] [--shot anh.bmp]
//                                                              thiết bị: micro -> nhận diện -> màn HDMI
// Thêm --db <file> để đổi database (mặc định fp.db).
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "audio.h"
#include "config.h"
#include "database.h"
#include "fingerprint.h"
#include "matcher.h"
#include "display.h"
#include <SDL2/SDL.h>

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
    } else if (mode == "listen" && !opt.count("--gui")) {          // chế độ Terminal
        int sec = std::stoi(get("--seconds", "8"));
        do {
            printf("Dang nghe %d giay...\n", sec);
            auto x = opt.count("--file") ? load_audio(get("--file", ""), 10, sec) : record_mic(sec, get("--device", ""));
            print_result(recognize(db, x));
        } while (opt.count("--loop"));
    } else if (mode == "listen") {                                   // chế độ màn hình HDMI cảm ứng
        int sec = std::stoi(get("--seconds", "8"));
        Display disp(!opt.count("--window"));
        std::mutex m;
        Screen scr{"Chạm NGHE, hoặc bật TỰ ĐỘNG để nghe liên tục", "", "Sẵn sàng",
                   "Database: " + std::to_string(db.count("songs")) + " bài", 0};
        std::atomic<bool> busy{false}, auto_mode{opt.count("--loop") > 0}, done_once{false};
        std::thread worker;
        auto job = [&] {                                             // chạy ở luồng phụ để màn hình không bị đứng
            { std::lock_guard<std::mutex> l(m); scr.status = "Đang nghe " + std::to_string(sec) + " giây..."; }
            Screen out;
            try {
                auto x = opt.count("--file") ? load_audio(get("--file", ""), 10, sec) : record_mic(sec, get("--device", ""));
                Result r = recognize(db, x);
                print_result(r);
                if (r.found) out = {"Đã nhận diện", r.song.category == "ad" ? "QUẢNG CÁO" : "BÀI HÁT", r.song.name,
                                    "điểm " + std::to_string(r.score) + "  ·  vị trí " + std::to_string(int(r.offset_sec + 0.5)) +
                                    " s  ·  xử lý " + std::to_string(int(r.ms)) + " ms", r.song.category == "ad" ? 2 : 1};
                else out = {"Thử lại gần loa hơn", "KHÔNG NHẬN RA", "—", "điểm cao nhất " + std::to_string(r.score), 3};
            } catch (std::exception& e) {
                out = {"Lỗi", "LỖI", "", e.what(), 3};
            }
            { std::lock_guard<std::mutex> l(m); scr = out; }
            done_once = true;
            busy = false;
        };
        auto last_end = std::chrono::steady_clock::now();
        bool was_busy = false;
        while (true) {
            Display::Event ev = disp.poll();
            if (ev == Display::QUIT) break;
            if (ev == Display::TOGGLE_AUTO) auto_mode = !auto_mode;
            if (was_busy && !busy) last_end = std::chrono::steady_clock::now();
            was_busy = busy;
            bool pause_over = std::chrono::steady_clock::now() - last_end > std::chrono::seconds(2);
            if (!busy && (ev == Display::LISTEN || (auto_mode && pause_over))) {
                if (worker.joinable()) worker.join();
                busy = true;
                was_busy = true;
                worker = std::thread(job);
            }
            Screen copy;
            { std::lock_guard<std::mutex> l(m); copy = scr; }
            disp.draw(copy, busy, auto_mode);
            if (opt.count("--shot") && done_once && !busy) {         // chụp giao diện rồi thoát (dùng cho báo cáo)
                { std::lock_guard<std::mutex> l(m); copy = scr; }
                disp.draw(copy, busy, auto_mode);
                disp.save_bmp(get("--shot", "screen.bmp"));
                break;
            }
            SDL_Delay(30);
        }
        if (worker.joinable()) worker.join();
    } else {
        printf("Che do khong hop le: %s\n", mode.c_str());
        return 1;
    }
    return 0;
}