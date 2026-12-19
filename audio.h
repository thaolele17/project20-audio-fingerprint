// Đọc âm thanh (FFmpeg), thu âm (arecord), thêm nhiễu và nén MP3/AAC (dùng cho WP3).
#pragma once
#include <string>
#include <vector>

// Giải mã mọi định dạng bằng FFmpeg -> mẫu float mono 16 kHz trong [-1, 1].
// start/duration < 0 nghĩa là không cắt.
std::vector<float> load_audio(const std::string& path, double start = -1, double duration = -1);

// Thu từ micro qua ALSA (arecord), device ví dụ "plughw:3,0".
std::vector<float> record_mic(int seconds, const std::string& device);

// Ghi file WAV 16-bit mono 16 kHz.
void save_wav(const std::string& path, const std::vector<float>& x);

// Cộng nhiễu trắng với tỉ số tín hiệu/nhiễu snr_db.
std::vector<float> add_noise(const std::vector<float>& x, double snr_db, unsigned seed);

// Nén rồi giải nén lại: codec "mp3" hoặc "aac", bitrate ví dụ "32k".
std::vector<float> transcode(const std::vector<float>& x, const std::string& codec, const std::string& bitrate);

// Liệt kê file âm thanh trong thư mục (đệ quy, sắp theo tên).
// max > 0: chỉ lấy max file đầu tiên của mỗi thư mục con.
std::vector<std::string> list_audio_files(const std::string& root, int max);