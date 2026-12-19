#include "display.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <stdexcept>

static const int W = 1024, H = 600;                         // độ phân giải màn 7 inch
static const char* FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
static const char* FONT_B = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf";
// vị trí 2 nút cảm ứng
static const SDL_Rect BTN_LISTEN = {60, 470, 420, 100}, BTN_AUTO = {544, 470, 420, 100};

Display::Display(bool fullscreen) {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) throw std::runtime_error(std::string("SDL: ") + SDL_GetError());
    if (TTF_Init() != 0) throw std::runtime_error("SDL_ttf lỗi");
    win_ = SDL_CreateWindow("Song/Ad Identifier", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, W, H,
                            fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
    if (!win_) throw std::runtime_error(std::string("Không mở được cửa sổ: ") + SDL_GetError());
    ren_ = SDL_CreateRenderer(win_, -1, 0);
    SDL_RenderSetLogicalSize(ren_, W, H);                   // vẽ theo toạ độ 1024x600 dù màn hình khác cỡ
    if (fullscreen) SDL_ShowCursor(SDL_DISABLE);
    f_small_ = TTF_OpenFont(FONT, 24);
    f_mid_ = TTF_OpenFont(FONT_B, 30);
    f_big_ = TTF_OpenFont(FONT_B, 40);
    f_huge_ = TTF_OpenFont(FONT_B, 60);
    if (!f_small_ || !f_huge_) throw std::runtime_error("Thiếu font DejaVu: sudo apt install fonts-dejavu-core");
}

Display::~Display() {
    TTF_CloseFont(f_small_); TTF_CloseFont(f_mid_); TTF_CloseFont(f_big_); TTF_CloseFont(f_huge_);
    SDL_DestroyRenderer(ren_);
    SDL_DestroyWindow(win_);
    TTF_Quit();
    SDL_Quit();
}

static bool inside(const SDL_Rect& r, int x, int y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }

Display::Event Display::poll() {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) return QUIT;
        if (e.type == SDL_KEYDOWN) {
            if (e.key.keysym.sym == SDLK_ESCAPE || e.key.keysym.sym == SDLK_q) return QUIT;
            if (e.key.keysym.sym == SDLK_SPACE || e.key.keysym.sym == SDLK_RETURN) return LISTEN;
            if (e.key.keysym.sym == SDLK_a) return TOGGLE_AUTO;
        }
        if (e.type == SDL_MOUSEBUTTONDOWN) {               // chạm màn hình cảm ứng cũng đến dưới dạng chuột
            if (inside(BTN_LISTEN, e.button.x, e.button.y)) return LISTEN;
            if (inside(BTN_AUTO, e.button.x, e.button.y)) return TOGGLE_AUTO;
            if (e.button.x > W - 70 && e.button.y < 60) return QUIT;   // chạm góc trên phải để thoát
        }
    }
    return NONE;
}

// Vẽ một dòng chữ UTF-8 (có dấu) căn giữa tại cx; tự thu nhỏ nếu dài hơn max_w
void Display::text(TTF_Font* f, const std::string& s, int cx, int y, int r, int g, int b, int max_w) {
    if (s.empty()) return;
    SDL_Surface* surf = TTF_RenderUTF8_Blended(f, s.c_str(), SDL_Color{Uint8(r), Uint8(g), Uint8(b), 255});
    if (!surf) return;
    SDL_Texture* tex = SDL_CreateTextureFromSurface(ren_, surf);
    int w = surf->w, h = surf->h;
    if (w > max_w) { h = h * max_w / w; w = max_w; }
    SDL_Rect dst = {cx - w / 2, y, w, h};
    SDL_RenderCopy(ren_, tex, nullptr, &dst);
    SDL_DestroyTexture(tex);
    SDL_FreeSurface(surf);
}

void Display::button(int x, int y, int w, int h, const std::string& label, bool active) {
    SDL_Rect r = {x, y, w, h};
    if (active) SDL_SetRenderDrawColor(ren_, 43, 108, 176, 255); else SDL_SetRenderDrawColor(ren_, 45, 55, 72, 255);
    SDL_RenderFillRect(ren_, &r);
    text(f_mid_, label, x + w / 2, y + h / 2 - 18, 255, 255, 255, w - 20);
}

void Display::draw(const Screen& s, bool busy, bool auto_mode) {
    SDL_SetRenderDrawColor(ren_, 16, 20, 24, 255);
    SDL_RenderClear(ren_);
    text(f_mid_, "SONG / AD IDENTIFIER", W / 2, 24, 232, 238, 242);
    text(f_small_, "x", W - 36, 16, 120, 130, 140);
    text(f_small_, s.status, W / 2, 80, 154, 167, 176);
    int r = 232, g = 238, b = 242;                          // màu dòng loại kết quả
    if (s.color == 1) { r = 61; g = 220; b = 132; }
    if (s.color == 2) { r = 255; g = 176; b = 32; }
    if (s.color == 3) { r = 255; g = 92; b = 92; }
    text(f_big_, s.kind, W / 2, 160, r, g, b);
    text(f_huge_, s.name, W / 2, 230, 255, 255, 255);
    text(f_small_, s.detail, W / 2, 330, 154, 167, 176);
    button(BTN_LISTEN.x, BTN_LISTEN.y, BTN_LISTEN.w, BTN_LISTEN.h, busy ? "ĐANG NGHE..." : "NGHE", !busy);
    button(BTN_AUTO.x, BTN_AUTO.y, BTN_AUTO.w, BTN_AUTO.h, auto_mode ? "TỰ ĐỘNG: BẬT" : "TỰ ĐỘNG: TẮT", auto_mode);
    SDL_RenderPresent(ren_);
}

bool Display::save_bmp(const std::string& path) {
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!s) return false;
    SDL_RenderReadPixels(ren_, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
    bool ok = SDL_SaveBMP(s, path.c_str()) == 0;
    SDL_FreeSurface(s);
    return ok;
}