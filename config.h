// Tham số chung của hệ thống. Đổi tham số vân tay thì PHẢI xoá fp.db và index lại.
#pragma once

namespace cfg {
constexpr int    SAMPLE_RATE   = 16000;  // Hz, mono 16-bit
constexpr int    N_FFT         = 2048;   // cửa sổ Hann 2048 mẫu = 128 ms -> 1025 bin, 7.8125 Hz/bin
constexpr int    HOP           = 512;    // bước nhảy 512 mẫu = 32 ms
constexpr int    N_BINS        = N_FFT / 2 + 1;
constexpr int    MAX_FREQ_BIN  = 1023;   // dùng bin 0..1023 (0-8 kHz) -> 10 bit
constexpr int    NEIGH_F       = 15;     // vùng lân cận tìm đỉnh: 15 bin ...
constexpr int    NEIGH_T       = 15;     // ... x 15 frame
constexpr float  PEAK_MIN_DB   = 10.0f;  // đỉnh phải cao hơn trung vị phổ >= 10 dB
constexpr int    PEAKS_PER_SEC = 25;     // tối đa 25 đỉnh mỗi giây
constexpr int    FAN_OUT       = 8;      // mỗi đỉnh neo ghép với tối đa 8 đỉnh phía sau
constexpr int    MIN_DT        = 1;      // frame
constexpr int    MAX_DT        = 63;     // frame (~2 s) -> 6 bit
constexpr int    MIN_SCORE     = 15;     // ngưỡng: số hash khớp cùng độ lệch
constexpr double MIN_RATIO     = 2.0;    // ngưỡng: gấp >= 2 lần bài thứ hai
constexpr double FRAME_SEC     = double(HOP) / SAMPLE_RATE;
}