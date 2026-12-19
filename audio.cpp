#include "audio.h"
#include "config.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <random>
#include <stdexcept>
#include <unistd.h>

// Chạy một lệnh và đọc toàn bộ dữ liệu nó in ra (PCM 16-bit) thành float.
static std::vector<float> read_pcm(const std::string& cmd) {
    FILE* p = popen(cmd.c_str(), "r");
    if (!p) throw std::runtime_error("Không chạy được: " + cmd);
    std::vector<float> x;
    int16_t buf[4096];
    size_t n;
    while ((n = fread(buf, sizeof(int16_t), 4096, p)) > 0)
        for (size_t i = 0; i < n; i++) x.push_back(buf[i] / 32768.0f);
    int rc = pclose(p);
    if (rc != 0 || x.empty()) throw std::runtime_error("Lỗi khi chạy: " + cmd);
    return x;
}

std::vector<float> load_audio(const std::string& path, double start, double duration) {
    std::string cmd = "ffmpeg -nostdin -hide_banner -loglevel error";
    if (start >= 0) cmd += " -ss " + std::to_string(start);
    if (duration > 0) cmd += " -t " + std::to_string(duration);
    cmd += " -i '" + path + "' -ac 1 -ar " + std::to_string(cfg::SAMPLE_RATE) + " -f s16le -";
    return read_pcm(cmd);
}

std::vector<float> record_mic(int seconds, const std::string& device) {
    std::string cmd = "arecord -q -f S16_LE -r " + std::to_string(cfg::SAMPLE_RATE) +
                      " -c 1 -t raw -d " + std::to_string(seconds);
    if (!device.empty()) cmd += " -D " + device;
    return read_pcm(cmd);
}

void save_wav(const std::string& path, const std::vector<float>& x) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) throw std::runtime_error("Không ghi được " + path);
    uint32_t sr = cfg::SAMPLE_RATE, data = x.size() * 2, riff = 36 + data, fmt = 16, byte_rate = sr * 2;
    uint16_t pcm = 1, ch = 1, align = 2, bits = 16;
    fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
    fwrite(&fmt, 4, 1, f); fwrite(&pcm, 2, 1, f); fwrite(&ch, 2, 1, f); fwrite(&sr, 4, 1, f);
    fwrite(&byte_rate, 4, 1, f); fwrite(&align, 2, 1, f); fwrite(&bits, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f);
    for (float v : x) {
        int16_t s = (int16_t)std::lround(std::fmax(-1.0f, std::fmin(1.0f, v)) * 32767);
        fwrite(&s, 2, 1, f);
    }
    fclose(f);
}

std::vector<float> add_noise(const std::vector<float>& x, double snr_db, unsigned seed) {
    std::mt19937 rng(seed);
    std::normal_distribution<float> gauss(0.0f, 1.0f);
    std::vector<float> n(x.size());
    double ps = 1e-12, pn = 1e-12;
    for (size_t i = 0; i < x.size(); i++) { n[i] = gauss(rng); ps += x[i] * x[i]; pn += n[i] * n[i]; }
    double k = std::sqrt(ps / (pn * std::pow(10.0, snr_db / 10.0)));   // P_tin_hieu / P_nhieu = 10^(SNR/10)
    std::vector<float> y(x.size());
    float peak = 0;
    for (size_t i = 0; i < x.size(); i++) { y[i] = x[i] + float(k) * n[i]; peak = std::fmax(peak, std::fabs(y[i])); }
    if (peak > 1) for (float& v : y) v = v / peak * 0.99f;   // tránh bị cắt (clipping)
    return y;
}

std::vector<float> transcode(const std::vector<float>& x, const std::string& codec, const std::string& bitrate) {
    std::string base = "/tmp/fp_" + std::to_string(getpid());
    std::string wav = base + ".wav", enc = base + (codec == "mp3" ? ".mp3" : ".m4a");
    save_wav(wav, x);
    std::string lib = codec == "mp3" ? "libmp3lame" : "aac";
    std::string cmd = "ffmpeg -nostdin -loglevel error -y -i " + wav + " -ar 44100 -c:a " + lib +
                      " -b:a " + bitrate + " " + enc;
    if (system(cmd.c_str()) != 0) throw std::runtime_error("Lỗi nén: " + cmd);
    std::vector<float> y = load_audio(enc);
    remove(wav.c_str());
    remove(enc.c_str());
    return y;
}

std::vector<std::string> list_audio_files(const std::string& root, int max) {
    namespace fs = std::filesystem;
    const std::vector<std::string> exts = {".wav", ".mp3", ".m4a", ".aac", ".flac", ".ogg", ".au"};
    if (fs::is_regular_file(root)) return {root};             // cho phép truyền 1 file
    std::map<std::string, std::vector<std::string>> groups;   // thư mục con -> các file
    for (auto& e : fs::recursive_directory_iterator(root))
        if (e.is_regular_file() && std::find(exts.begin(), exts.end(), e.path().extension().string()) != exts.end())
            groups[e.path().parent_path().string()].push_back(e.path().string());
    std::vector<std::string> out;
    for (auto& [dir, files] : groups) {
        std::sort(files.begin(), files.end());
        for (size_t i = 0; i < files.size() && (max <= 0 || (int)i < max); i++) out.push_back(files[i]);
    }
    return out;
}