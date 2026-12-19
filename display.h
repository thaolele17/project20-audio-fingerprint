// Giao diện trên màn HDMI 7 inch 1024x600 (cảm ứng USB), dùng SDL2 + SDL2_ttf.
#pragma once
#include <string>

struct SDL_Window;
struct SDL_Renderer;
typedef struct _TTF_Font TTF_Font;

struct Screen {
    std::string status;   // dòng trạng thái: "Đang nghe...", "Sẵn sàng"
    std::string kind;     // "BÀI HÁT" / "QUẢNG CÁO" / "KHÔNG NHẬN RA"
    std::string name;     // tên bài
    std::string detail;   // điểm, thời gian xử lý
    int color = 0;        // 0 trung tính, 1 bài hát, 2 quảng cáo, 3 không nhận ra
};

class Display {
public:
    enum Event { NONE, QUIT, LISTEN, TOGGLE_AUTO };
    explicit Display(bool fullscreen);
    ~Display();
    Event poll();                                         // đọc chạm / chuột / phím
    void draw(const Screen& s, bool busy, bool auto_mode);
    bool save_bmp(const std::string& path);               // chụp màn hình giao diện (cho báo cáo)
private:
    SDL_Window* win_ = nullptr;
    SDL_Renderer* ren_ = nullptr;
    TTF_Font *f_small_ = nullptr, *f_mid_ = nullptr, *f_big_ = nullptr, *f_huge_ = nullptr;
    void text(TTF_Font* f, const std::string& s, int cx, int y, int r, int g, int b, int max_w = 980);
    void button(int x, int y, int w, int h, const std::string& label, bool active);
};