// Offscreen test harness (not part of the project): renders chosen frames of the
// mock-up with the software renderer and saves them as PNG screenshots.
#define main mockup_main
#include "main.cpp"
#undef main
#include <cstdlib>
int main(int argc, char** argv)
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    if (!SDL_Init(SDL_INIT_VIDEO)) { std::cout << SDL_GetError() << "\n"; return 1; }
    Sdl sdl;
    if (!SDL_CreateWindowAndRenderer("h", SCREEN_W, SCREEN_H, 0, &sdl.win, &sdl.ren)) { std::cout << SDL_GetError() << "\n"; return 1; }
    Assets a;
    if (!loadAssets(sdl.ren, a)) return 1;
    validateScript();
    std::cout << "round1_end=" << roundEnd(0) << " round2_end=" << roundEnd(1) << " money_end=" << moneyAt(5000) << "\n";
    for (int i = 1; i < argc; ++i) {
        int f = std::atoi(argv[i]);
        draw(sdl.ren, a, f);   // draw() presents; read back what was rendered before present
        SDL_Surface* s = SDL_RenderReadPixels(sdl.ren, nullptr);
        if (!s) { std::cout << SDL_GetError() << "\n"; continue; }
        char name[64]; std::snprintf(name, sizeof name, "shot_%04d.png", f);
        IMG_SavePNG(s, name);
        SDL_DestroySurface(s);
    }
    return 0;
}
