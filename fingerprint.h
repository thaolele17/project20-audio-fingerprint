// WP1 — Trích xuất vân tay: spectrogram -> đỉnh phổ -> hash cặp đỉnh.
#pragma once
#include <cstdint>
#include <vector>

struct Peak { int t, f; };               // frame, bin tần số
struct Hash { int64_t h; int t; };       // hash 26 bit + frame của đỉnh neo

// Spectrogram dB, lưu theo frame: S[t * N_BINS + f]. n_frames trả về số frame.
std::vector<float> spectrogram(const std::vector<float>& x, int& n_frames);
std::vector<Peak> find_peaks(const std::vector<float>& S, int n_frames);
std::vector<Hash> make_hashes(const std::vector<Peak>& peaks);
std::vector<Hash> fingerprint(const std::vector<float>& x);   // gộp 3 bước trên