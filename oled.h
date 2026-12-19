// Màn hình OLED SSD1306 128x64 qua I2C (/dev/i2c-1). Không cần thư viện ngoài.
#pragma once
#include <cstdint>
#include <string>

class Oled {
public:
    // preview = true: không dùng I2C, in màn hình ra Terminal (để thử khi chưa có OLED)
    Oled(int addr = 0x3C, bool preview = false);
    ~Oled();
    // 4 dòng: tiêu đề (nền sáng), 2 dòng nội dung, 1 dòng chú thích
    void screen(const std::string& title, const std::string& line1,
                const std::string& line2 = "", const std::string& note = "");
private:
    int fd_ = -1;
    bool preview_;
    uint8_t buf_[128 * 64 / 8];
    void cmd(uint8_t c);
    void text(int x, int y, const std::string& s, bool invert = false);
    void flush();
};