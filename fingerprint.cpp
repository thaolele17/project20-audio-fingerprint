#include "fingerprint.h"
#include "config.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <limits>
#include <map>

#if defined(__ARM_NEON)
#include <arm_neon.h>   // Raspberry Pi 4 (ARM64): dùng lệnh SIMD NEON
#endif

using cfg::N_FFT;
using cfg::N_BINS;
using cfg::HOP;

// ---------- FFT radix-2 (Cooley-Tukey, lặp, tại chỗ) ----------
static void fft(std::vector<std::complex<float>>& a) {
    const int n = a.size();
    for (int i = 1, j = 0; i < n; i++) {             // đảo bit (bit-reversal)
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    static std::vector<std::complex<float>> tw;      // hệ số xoay e^(-2πik/n), tính một lần
    if ((int)tw.size() != n / 2) {
        tw.resize(n / 2);
        for (int k = 0; k < n / 2; k++) tw[k] = std::complex<float>(std::polar(1.0, -2.0 * M_PI * k / n));
    }
    for (int len = 2; len <= n; len <<= 1) {         // các tầng "cánh bướm"
        int step = n / len;
        for (int i = 0; i < n; i += len)
            for (int k = 0; k < len / 2; k++) {
                std::complex<float> u = a[i + k], v = a[i + k + len / 2] * tw[k * step];
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
            }
    }
}

// out[i] = in[i] * win[i]  (nhân cửa sổ Hann) — NEON xử lý 4 số float mỗi lệnh
static void mul_window(const float* in, const float* win, float* out, int n) {
    int i = 0;
#if defined(__ARM_NEON)
    for (; i + 4 <= n; i += 4) vst1q_f32(out + i, vmulq_f32(vld1q_f32(in + i), vld1q_f32(win + i)));
#endif
    for (; i < n; i++) out[i] = in[i] * win[i];
}

// pw[i] = re[i]^2 + im[i]^2  (công suất phổ) — NEON 4 số mỗi lệnh
static void power(const float* re, const float* im, float* pw, int n) {
    int i = 0;
#if defined(__ARM_NEON)
    for (; i + 4 <= n; i += 4) {
        float32x4_t r = vld1q_f32(re + i), m = vld1q_f32(im + i);
        vst1q_f32(pw + i, vmlaq_f32(vmulq_f32(r, r), m, m));
    }
#endif
    for (; i < n; i++) pw[i] = re[i] * re[i] + im[i] * im[i];
}

std::vector<float> spectrogram(const std::vector<float>& x_in, int& n_frames) {
    std::vector<float> x = x_in;
    if ((int)x.size() < N_FFT) x.resize(N_FFT, 0.0f);
    n_frames = 1 + (int(x.size()) - N_FFT) / HOP;

    static std::vector<float> win;                    // cửa sổ Hann, tính một lần
    if (win.empty()) {
        win.resize(N_FFT);
        for (int i = 0; i < N_FFT; i++) win[i] = 0.5f - 0.5f * std::cos(2 * float(M_PI) * i / (N_FFT - 1));
    }
    std::vector<float> S(size_t(n_frames) * N_BINS), frame(N_FFT), re(N_BINS), im(N_BINS), pw(N_BINS);
    std::vector<std::complex<float>> a(N_FFT);
    for (int t = 0; t < n_frames; t++) {
        mul_window(&x[size_t(t) * HOP], win.data(), frame.data(), N_FFT);
        for (int i = 0; i < N_FFT; i++) a[i] = {frame[i], 0.0f};
        fft(a);
        for (int f = 0; f < N_BINS; f++) { re[f] = a[f].real(); im[f] = a[f].imag(); }
        power(re.data(), im.data(), pw.data(), N_BINS);
        for (int f = 0; f < N_BINS; f++) S[size_t(t) * N_BINS + f] = 10.0f * std::log10(pw[f] + 1e-12f);  // dB
    }
    return S;
}

std::vector<Peak> find_peaks(const std::vector<float>& S, int T) {
    const int F = cfg::MAX_FREQ_BIN + 1, rf = cfg::NEIGH_F / 2, rt = cfg::NEIGH_T / 2;
    const float NEG = -std::numeric_limits<float>::infinity();
    auto at = [&](int t, int f) { return S[size_t(t) * N_BINS + f]; };

    // lọc cực đại 2D tách thành 2 lần 1D: theo tần số rồi theo thời gian
    std::vector<float> m1(size_t(T) * F), m2(size_t(T) * F);
    for (int t = 0; t < T; t++)
        for (int f = 0; f < F; f++) {
            float m = NEG;
            for (int k = std::max(0, f - rf); k <= std::min(F - 1, f + rf); k++) m = std::max(m, at(t, k));
            m1[size_t(t) * F + f] = m;
        }
    for (int t = 0; t < T; t++)
        for (int f = 0; f < F; f++) {
            float m = NEG;
            for (int k = std::max(0, t - rt); k <= std::min(T - 1, t + rt); k++) m = std::max(m, m1[size_t(k) * F + f]);
            m2[size_t(t) * F + f] = m;
        }

    // ngưỡng = trung vị phổ + 10 dB
    std::vector<float> all;
    all.reserve(size_t(T) * F);
    for (int t = 0; t < T; t++) for (int f = 0; f < F; f++) all.push_back(at(t, f));
    std::nth_element(all.begin(), all.begin() + all.size() / 2, all.end());
    const float thresh = all[all.size() / 2] + cfg::PEAK_MIN_DB;

    // đỉnh = điểm bằng cực đại vùng lân cận và vượt ngưỡng; gom theo từng giây
    std::map<int, std::vector<std::pair<float, Peak>>> by_sec;
    for (int t = 0; t < T; t++)
        for (int f = 0; f < F; f++) {
            float v = at(t, f);
            if (v == m2[size_t(t) * F + f] && v > thresh) by_sec[int(t * cfg::FRAME_SEC)].push_back({v, {t, f}});
        }
    std::vector<Peak> peaks;
    for (auto& [sec, v] : by_sec) {                    // giữ 25 đỉnh mạnh nhất mỗi giây
        std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.first > b.first; });
        for (size_t i = 0; i < v.size() && i < (size_t)cfg::PEAKS_PER_SEC; i++) peaks.push_back(v[i].second);
    }
    std::sort(peaks.begin(), peaks.end(), [](const Peak& a, const Peak& b) { return a.t != b.t ? a.t < b.t : a.f < b.f; });
    return peaks;
}

std::vector<Hash> make_hashes(const std::vector<Peak>& p) {
    std::vector<Hash> out;
    for (size_t i = 0; i < p.size(); i++) {           // p[i] là đỉnh neo
        int cnt = 0;
        for (size_t j = i + 1; j < p.size() && cnt < cfg::FAN_OUT; j++) {
            int dt = p[j].t - p[i].t;
            if (dt < cfg::MIN_DT) continue;
            if (dt > cfg::MAX_DT) break;
            int64_t h = (int64_t(p[i].f) << 16) | (int64_t(p[j].f) << 6) | dt;   // f1 | f2 | dt
            out.push_back({h, p[i].t});
            cnt++;
        }
    }
    return out;
}

std::vector<Hash> fingerprint(const std::vector<float>& x) {
    int T;
    std::vector<float> S = spectrogram(x, T);
    return make_hashes(find_peaks(S, T));
}