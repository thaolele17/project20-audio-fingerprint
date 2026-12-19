#include "oled.h"
#include "font.h"

#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <stdexcept>
#include <sys/ioctl.h>
#include <unistd.h>

static const int W = 128, H = 64;

Oled::Oled(int addr, bool preview) : preview_(preview) {
    memset(buf_, 0, sizeof buf_);
    if (preview_) return;
    fd_ = open("/dev/i2c-1", O_RDWR);
    if (fd_ < 0 || ioctl(fd_, I2C_SLAVE, addr) < 0)
        throw std::runtime_error("Không mở được OLED trên /dev/i2c-1 (đã bật I2C và nối dây chưa?)");
    const uint8_t init[] = {0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0x8D, 0x14, 0x20, 0x00,
                            0xA1, 0xC8, 0xDA, 0x12, 0x81, 0xCF, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0xAF};
    for (uint8_t c : init) cmd(c);
    flush();
}

Oled::~Oled() { if (fd_ >= 0) close(fd_); }

void Oled::cmd(uint8_t c) {
    uint8_t b[2] = {0x00, c};                    // 0x00 = byte điều khiển "lệnh"
    if (write(fd_, b, 2) != 2) throw std::runtime_error("Lỗi ghi I2C");
}

// Vẽ chuỗi ASCII bằng font 6x11 vào bộ đệm. Mỗi byte bộ đệm = 8 điểm ảnh xếp dọc.
void Oled::text(int x, int y, const std::string& s, bool invert) {
    for (char ch : s) {
        if (x + 6 > W) break;
        int c = (ch < 32 || ch > 126) ? '?' : ch;
        for (int col = 0; col < 6; col++)
            for (int row = 0; row < 12; row++) {
                bool on = row < 11 && ((FONT6x11[c - 32][col] >> row) & 1);
                if (invert) on = !on;
                int px = x + col, py = y + row;
                if (py >= H) continue;
                uint8_t& b = buf_[(py / 8) * W + px];
                b = on ? (b | (1 << (py % 8))) : (b & ~(1 << (py % 8)));
            }
        x += 6;
    }
}

void Oled::flush() {
    if (preview_) {                              // in ra Terminal: mỗi ký tự = 2 điểm ảnh xếp dọc
        auto px = [&](int x, int y) { return (buf_[(y / 8) * W + x] >> (y % 8)) & 1; };
        const char* blk[4] = {" ", "\u2584", "\u2580", "\u2588"};   // trống, nửa dưới, nửa trên, đầy
        for (int y = 0; y < H; y += 2) {
            printf("|");
            for (int x = 0; x < W; x++) printf("%s", blk[px(x, y) * 2 + px(x, y + 1)]);
            printf("|\n");
        }
        return;
    }
    const uint8_t win[] = {0x21, 0, W - 1, 0x22, 0, H / 8 - 1};   // ghi toàn màn hình
    for (uint8_t c : win) cmd(c);
    for (int i = 0; i < (int)sizeof buf_; i += 16) {
        uint8_t b[17];
        b[0] = 0x40;                             // 0x40 = byte điều khiển "dữ liệu"
        memcpy(b + 1, buf_ + i, 16);
        if (write(fd_, b, 17) != 17) throw std::runtime_error("Lỗi ghi I2C");
    }
}

void Oled::screen(const std::string& title, const std::string& line1, const std::string& line2,
                  const std::string& note) {
    memset(buf_, 0, sizeof buf_);
    text(0, 0, (title + std::string(21, ' ')).substr(0, 21), true);
    text(0, 16, line1);
    text(0, 30, line2);
    text(0, 50, note);
    flush();
}