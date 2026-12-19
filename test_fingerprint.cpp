// Thử WP1: đọc file, spectrogram, đỉnh phổ, hash; kiểm tra tính lặp lại và đoạn cắt giữa bài.
//   ./test_fingerprint data/genres_original/rock/rock.00007.wav
#include <algorithm>
#include <cstdio>
#include <set>
#include "audio.h"
#include "config.h"
#include "fingerprint.h"

int main(int argc, char** argv) {
    if (argc < 2) { printf("Dung: ./test_fingerprint <file>\n"); return 1; }
#if defined(__ARM_NEON)
    printf("NEON: dang dung (ARM)\n");
#else
    printf("NEON: khong co (may x86), dung code thuong\n");
#endif
    std::vector<float> x = load_audio(argv[1]);
    printf("So mau: %zu = %.1f giay\n", x.size(), double(x.size()) / cfg::SAMPLE_RATE);

    int T;
    std::vector<float> S = spectrogram(x, T);
    printf("Spectrogram: %d frame x %d bin (moi frame %.0f ms, moi bin %.4f Hz)\n",
           T, cfg::N_BINS, cfg::FRAME_SEC * 1000, double(cfg::SAMPLE_RATE) / cfg::N_FFT);

    std::vector<Peak> peaks = find_peaks(S, T);
    std::vector<Hash> h = make_hashes(peaks);
    double sec = double(x.size()) / cfg::SAMPLE_RATE;
    printf("Dinh pho: %zu (%.1f dinh/giay) -> %zu hash\n", peaks.size(), peaks.size() / sec, h.size());
    printf("Hash dau tien: %lld -> f1=%lld f2=%lld dt=%lld tai frame %d\n", (long long)h[0].h,
           (long long)(h[0].h >> 16), (long long)((h[0].h >> 6) & 1023), (long long)(h[0].h & 63), h[0].t);

    std::vector<Hash> h2 = fingerprint(load_audio(argv[1]));
    bool same = h.size() == h2.size();
    for (size_t i = 0; same && i < h.size(); i++) same = h[i].h == h2[i].h && h[i].t == h2[i].t;
    printf("Chay lai lan 2 giong het: %s\n", same ? "true" : "false");

    std::set<long long> all;
    for (auto& e : h) all.insert(e.h);
    std::vector<Hash> q = fingerprint(load_audio(argv[1], 10, 5));
    size_t common = std::count_if(q.begin(), q.end(), [&](const Hash& e) { return all.count(e.h); });
    printf("Doan 10-15 s: %zu hash, %.0f%% co trong van tay ca bai\n", q.size(), 100.0 * common / q.size());
    return 0;
}