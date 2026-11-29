#include <SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "grp/ui/canvas.h"
#include "grp/ui/shell.h"
#include "grp/ui/i18n.h"

namespace {

constexpr int kLogicalW = 800;
constexpr int kLogicalH = 1088;

grp::Key map_key(SDL_Keycode key) {
    switch (key) {
        case SDLK_ESCAPE: return grp::Key::Escape;
        case SDLK_BACKSPACE: return grp::Key::Back;
        case SDLK_HOME: return grp::Key::Home;
        case SDLK_TAB: return grp::Key::Tab;
        case SDLK_RETURN: return grp::Key::Enter;
        case SDLK_LEFT: return grp::Key::Left;
        case SDLK_RIGHT: return grp::Key::Right;
        case SDLK_UP: return grp::Key::Up;
        case SDLK_DOWN: return grp::Key::Down;
        case SDLK_t: return grp::Key::T;
        case SDLK_r: return grp::Key::R;
        case SDLK_d: return grp::Key::D;
        case SDLK_s: return grp::Key::S;
        case SDLK_q: return grp::Key::Q;
        case SDLK_l: return grp::Key::L;
        case SDLK_F1: return grp::Key::D;
        case SDLK_F2: return grp::Key::R;
        default: return grp::Key::None;
    }
}

void save_ppm(const grp::Canvas& canvas, const char* path) {
    FILE* f = std::fopen(path, "wb");
    if (!f) return;
    std::fprintf(f, "P6\n%d %d\n255\n", canvas.pixel_width(), canvas.pixel_height());
    const uint32_t* p = canvas.data();
    for (int i = 0; i < canvas.pixel_width() * canvas.pixel_height(); ++i) {
        unsigned char rgb[3] = {uint8_t(p[i] >> 16), uint8_t(p[i] >> 8), uint8_t(p[i])};
        std::fwrite(rgb, 1, 3, f);
    }
    std::fclose(f);
    std::fprintf(stderr, "screenshot: %s\n", path);
}

}  // namespace

int main(int argc, char** argv) {
    const bool headless = argc > 1 && std::string(argv[1]) == "--headless";
    if (const char* lang = std::getenv("GRP_LANG"); lang && std::string(lang) == "zh") grp::i18n::set_lang(grp::i18n::Lang::Zh);
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }

    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    if (!headless) {
        window = SDL_CreateWindow("GRP · SM7150 prototype", SDL_WINDOWPOS_CENTERED,
                                  SDL_WINDOWPOS_CENTERED, 540, 735,
                                  SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
        if (!window) {
            std::fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
            SDL_Quit();
            return 1;
        }
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
        if (!renderer) {
            renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
        }
        if (!renderer) {
            std::fprintf(stderr, "SDL_CreateRenderer: %s\n", SDL_GetError());
            SDL_DestroyWindow(window);
            SDL_Quit();
            return 1;
        }
        SDL_RenderSetLogicalSize(renderer, kLogicalW, kLogicalH);
    }

    grp::Canvas canvas(kLogicalW, kLogicalH);
    grp::Shell shell;
    shell.resize(kLogicalW, kLogicalH);
    shell.set_animations(true);

    if (headless) {
        const bool tour = argc > 2 && std::string(argv[2]) == "--tour";
        uint64_t demo_ms = 1;
        auto settle = [&]() {
            demo_ms += 400;
            shell.tick(demo_ms);
            shell.tick(demo_ms + 400);
        };
        auto shot = [&](const char* path) {
            settle();
            shell.render(canvas);
            save_ppm(canvas, path);
        };
        if (!tour) {
            shot("grp-headless.ppm");
        } else {
            shot("grp-01-home.ppm");
            shell.on_key(grp::Key::Tab);
            shot("grp-02-drawer.ppm");
            shell.on_key(grp::Key::Escape);
            settle();
            shell.render(canvas);
            shell.on_pointer_down(90, 420);
            shell.on_pointer_up(90, 420);
            shot("grp-03-files.ppm");
            shell.on_key(grp::Key::Back);
            shell.render(canvas);
            settle();
            shell.render(canvas);
            shell.on_pointer_down(215, 420);
            shell.on_pointer_up(215, 420);
            shot("grp-06-disks.ppm");
            shell.on_key(grp::Key::Back);
            shell.render(canvas);
            settle();
            shell.render(canvas);
            shell.on_key(grp::Key::R);
            shot("grp-04-recents.ppm");
            shell.on_key(grp::Key::Escape);
            settle();
            shell.render(canvas);
            shell.on_pointer_down(400, 15);
            shell.on_pointer_up(400, 15);
            shot("grp-05-shade.ppm");
        }
        SDL_Quit();
        return 0;
    }

    SDL_Texture* texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                             SDL_TEXTUREACCESS_STREAMING, kLogicalW, kLogicalH);

    bool running = true;
    bool mouse_down = false;
    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            switch (ev.type) {
                case SDL_QUIT:
                    running = false;
                    break;
                case SDL_KEYDOWN: {
                    grp::Key k = map_key(ev.key.keysym.sym);
                    if (k != grp::Key::None) {
                        if (k == grp::Key::Q) { running = false; break; }
                        if (k == grp::Key::S) save_ppm(canvas, "grp-screenshot.ppm");
                        shell.on_key(k);
                    }
                    break;
                }
                case SDL_MOUSEBUTTONDOWN:
                    if (ev.button.button == SDL_BUTTON_LEFT) {
                        float lx = 0, ly = 0;
                        SDL_RenderWindowToLogical(renderer, ev.button.x, ev.button.y, &lx, &ly);
                        mouse_down = shell.on_pointer_down(int(lx), int(ly));
                    }
                    break;
                case SDL_MOUSEBUTTONUP:
                    if (ev.button.button == SDL_BUTTON_LEFT && mouse_down) {
                        float lx = 0, ly = 0;
                        SDL_RenderWindowToLogical(renderer, ev.button.x, ev.button.y, &lx, &ly);
                        shell.on_pointer_up(int(lx), int(ly));
                        mouse_down = false;
                    }
                    break;
                case SDL_MOUSEMOTION:
                    if (mouse_down) {
                        float lx = 0, ly = 0;
                        SDL_RenderWindowToLogical(renderer, ev.motion.x, ev.motion.y, &lx, &ly);
                        shell.on_pointer_move(int(lx), int(ly));
                    }
                    break;
                case SDL_FINGERDOWN: {
                    bool handled = shell.on_pointer_down(int(ev.tfinger.x * kLogicalW), int(ev.tfinger.y * kLogicalH));
                    (void)handled;
                    break;
                }
                case SDL_FINGERUP:
                    shell.on_pointer_up(int(ev.tfinger.x * kLogicalW), int(ev.tfinger.y * kLogicalH));
                    break;
                case SDL_FINGERMOTION:
                    shell.on_pointer_move(int(ev.tfinger.x * kLogicalW), int(ev.tfinger.y * kLogicalH));
                    break;
                default:
                    break;
            }
        }

        shell.tick(SDL_GetTicks());
        shell.render(canvas);
        SDL_UpdateTexture(texture, nullptr, canvas.data(), canvas.width() * 4);
        SDL_RenderClear(renderer);
        SDL_RenderCopy(renderer, texture, nullptr, nullptr);
        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
