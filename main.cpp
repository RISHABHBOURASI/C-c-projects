#include <SDL.h>
#include <cstdio>
#include <vector>
#include <cmath>

enum class Tool { Brush, Line, Rect, Circle, Eraser };

struct Color { Uint8 r,g,b,a; };
static const Color PALETTE[] = {
    {0,0,0,255},{255,255,255,255},{255,0,0,255},{0,255,0,255},
    {0,0,255,255},{255,165,0,255},{255,0,255,255},{0,255,255,255}
};

struct App {
    SDL_Window* window = nullptr;
    SDL_Renderer* ren = nullptr;
    SDL_Texture* canvas = nullptr; // persistent drawing surface
    int W = 800, H = 600;
    bool running = true;

    Tool tool = Tool::Brush;
    int colorIdx = 0;
    int brush = 6;

    bool mouseDown = false;
    SDL_Point p0{0,0}, p1{0,0}; // for shapes
};

void putPixel(SDL_Renderer* r, int x, int y) {
    SDL_RenderDrawPoint(r, x, y);
}

void drawCircle(SDL_Renderer* r, int cx, int cy, int radius, bool filled) {
    if (radius <= 0) return;
    if (!filled) {
        // Midpoint circle (outline)
        int x = radius, y = 0, err = 0;
        while (x >= y) {
            SDL_RenderDrawPoint(r, cx + x, cy + y);
            SDL_RenderDrawPoint(r, cx + y, cy + x);
            SDL_RenderDrawPoint(r, cx - y, cy + x);
            SDL_RenderDrawPoint(r, cx - x, cy + y);
            SDL_RenderDrawPoint(r, cx - x, cy - y);
            SDL_RenderDrawPoint(r, cx - y, cy - x);
            SDL_RenderDrawPoint(r, cx + y, cy - x);
            SDL_RenderDrawPoint(r, cx + x, cy - y);
            y += 1;
            if (err <= 0) err += 2*y + 1;
            if (err > 0) { x -= 1; err -= 2*x + 1; }
        }
        return;
    }
    // Filled circle by horizontal scanlines
    for (int dy = -radius; dy <= radius; ++dy) {
        int dx = (int)std::floor(std::sqrt(radius*radius - dy*dy));
        SDL_RenderDrawLine(r, cx - dx, cy + dy, cx + dx, cy + dy);
    }
}

void drawThickLine(SDL_Renderer* r, int x0, int y0, int x1, int y1, int thickness) {
    // Approximate thick line by many parallel lines perpendicular to main line
    if (thickness <= 1) { SDL_RenderDrawLine(r, x0, y0, x1, y1); return; }
    double dx = x1 - x0, dy = y1 - y0;
    double len = std::hypot(dx, dy); if (len == 0) return;
    double nx = -dy / len, ny = dx / len;
    int half = thickness/2;
    for (int i = -half; i <= half; ++i) {
        int ox = (int)std::round(nx * i);
        int oy = (int)std::round(ny * i);
        SDL_RenderDrawLine(r, x0 + ox, y0 + oy, x1 + ox, y1 + oy);
    }
}

void drawThickRect(SDL_Renderer* r, SDL_Rect rect, int thickness, bool filled) {
    if (filled) { SDL_RenderFillRect(r, &rect); return; }
    for (int i = 0; i < thickness; ++i) {
        SDL_Rect rr{rect.x - i, rect.y - i, rect.w + 2*i, rect.h + 2*i};
        SDL_RenderDrawRect(r, &rr);
    }
}

void setDrawColor(SDL_Renderer* ren, Color c) { SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, c.a); }

void clearCanvas(SDL_Renderer* ren, SDL_Texture* canvas) {
    SDL_SetRenderTarget(ren, canvas);
    SDL_SetRenderDrawColor(ren, 255,255,255,255); // white background
    SDL_RenderClear(ren);
    SDL_SetRenderTarget(ren, nullptr);
}

void commitStrokeToCanvas(App& app, std::function<void()> drawFn) {
    SDL_SetRenderTarget(app.ren, app.canvas);
    drawFn();
    SDL_SetRenderTarget(app.ren, nullptr);
}

int main(int argc, char** argv) {
    App app;
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::fprintf(stderr, "SDL_Init Error: %s\n", SDL_GetError());
        return 1;
    }

    app.window = SDL_CreateWindow("2D Drawing Tool (C++/SDL2)", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                  app.W, app.H, SDL_WINDOW_SHOWN);
    app.ren = SDL_CreateRenderer(app.window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE);
    if (!app.window || !app.ren) {
        std::fprintf(stderr, "SDL_Create* Error: %s\n", SDL_GetError());
        return 1;
    }

    app.canvas = SDL_CreateTexture(app.ren, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, app.W, app.H);
    clearCanvas(app.ren, app.canvas);

    SDL_Event e;
    SDL_Point lastBrush{-1,-1};

    while (app.running) {
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) app.running = false;
            else if (e.type == SDL_KEYDOWN) {
                SDL_Keycode k = e.key.keysym.sym;
                if (k == SDLK_ESCAPE) app.running = false;
                else if (k == SDLK_1) app.tool = Tool::Brush;
                else if (k == SDLK_2) app.tool = Tool::Line;
                else if (k == SDLK_3) app.tool = Tool::Rect;
                else if (k == SDLK_4) app.tool = Tool::Circle;
                else if (k == SDLK_e) app.tool = Tool::Eraser;
                else if (k == SDLK_c) app.colorIdx = (app.colorIdx + 1) % (sizeof(PALETTE)/sizeof(PALETTE[0]));
                else if (k == SDLK_EQUALS || k == SDLK_PLUS) app.brush = std::min(128, app.brush + 1);
                else if (k == SDLK_MINUS) app.brush = std::max(1, app.brush - 1);
                else if (k == SDLK_z) clearCanvas(app.ren, app.canvas);
                else if (k == SDLK_s) {
                    // Save canvas to BMP
                    SDL_Surface* target = SDL_CreateRGBSurfaceWithFormat(0, app.W, app.H, 32, SDL_PIXELFORMAT_RGBA32);
                    SDL_SetRenderTarget(app.ren, app.canvas);
                    SDL_RenderReadPixels(app.ren, nullptr, SDL_PIXELFORMAT_RGBA32, target->pixels, target->pitch);
                    SDL_SetRenderTarget(app.ren, nullptr);
                    SDL_SaveBMP(target, "canvas.bmp");
                    SDL_FreeSurface(target);
                    std::puts("Saved canvas.bmp");
                }
            }
            else if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
                app.mouseDown = true;
                lastBrush = {e.button.x, e.button.y};
                app.p0 = app.p1 = lastBrush;
                if (app.tool == Tool::Brush || app.tool == Tool::Eraser) {
                    // Start a dot immediately
                    commitStrokeToCanvas(app, [&]() {
                        Color col = (app.tool == Tool::Eraser) ? Color{255,255,255,255} : PALETTE[app.colorIdx];
                        setDrawColor(app.ren, col);
                        drawCircle(app.ren, lastBrush.x, lastBrush.y, app.brush/2, true);
                    });
                }
            }
            else if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT) {
                app.mouseDown = false;
                // Commit shapes to canvas
                SDL_Point up{e.button.x, e.button.y};
                Color col = (app.tool == Tool::Eraser) ? Color{255,255,255,255} : PALETTE[app.colorIdx];
                commitStrokeToCanvas(app, [&]() {
                    setDrawColor(app.ren, col);
                    switch (app.tool) {
                        case Tool::Brush: case Tool::Eraser: break; // already drew while moving
                        case Tool::Line:
                            drawThickLine(app.ren, app.p0.x, app.p0.y, up.x, up.y, app.brush);
                            break;
                        case Tool::Rect: {
                            SDL_Rect r{std::min(app.p0.x, up.x), std::min(app.p0.y, up.y),
                                       std::abs(up.x - app.p0.x), std::abs(up.y - app.p0.y)};
                            drawThickRect(app.ren, r, app.brush, false);
                        } break;
                        case Tool::Circle: {
                            int dx = up.x - app.p0.x, dy = up.y - app.p0.y;
                            int radius = (int)std::round(std::hypot(dx, dy));
                            if (app.brush <= 2) drawCircle(app.ren, app.p0.x, app.p0.y, radius, false);
                            else {
                                // outline thickness approximation
                                for (int i = 0; i < app.brush; ++i)
                                    drawCircle(app.ren, app.p0.x, app.p0.y, radius + i/2, false);
                            }
                        } break;
                    }
                });
            }
            else if (e.type == SDL_MOUSEMOTION && app.mouseDown) {
                SDL_Point m{e.motion.x, e.motion.y};
                if (app.tool == Tool::Brush || app.tool == Tool::Eraser) {
                    Color col = (app.tool == Tool::Eraser) ? Color{255,255,255,255} : PALETTE[app.colorIdx];
                    commitStrokeToCanvas(app, [&]() {
                        setDrawColor(app.ren, col);
                        drawThickLine(app.ren, lastBrush.x, lastBrush.y, m.x, m.y, app.brush);
                    });
                    lastBrush = m;
                } else {
                    app.p1 = m; // for live preview
                }
            }
        }

        // ----- DRAW FRAME -----
        SDL_SetRenderDrawColor(app.ren, 50,50,50,255);
        SDL_RenderClear(app.ren);

        // Draw persistent canvas
        SDL_RenderCopy(app.ren, app.canvas, nullptr, nullptr);

        // Live preview for shapes
        if (app.mouseDown && (app.tool == Tool::Line || app.tool == Tool::Rect || app.tool == Tool::Circle)) {
            Color col = (app.tool == Tool::Eraser) ? Color{255,255,255,255} : PALETTE[app.colorIdx];
            setDrawColor(app.ren, col);
            switch (app.tool) {
                case Tool::Line:
                    drawThickLine(app.ren, app.p0.x, app.p0.y, app.p1.x, app.p1.y, app.brush);
                    break;
                case Tool::Rect: {
                    SDL_Rect r{std::min(app.p0.x, app.p1.x), std::min(app.p0.y, app.p1.y),
                               std::abs(app.p1.x - app.p0.x), std::abs(app.p1.y - app.p0.y)};
                    drawThickRect(app.ren, r, app.brush, false);
                } break;
                case Tool::Circle: {
                    int dx = app.p1.x - app.p0.x, dy = app.p1.y - app.p0.y;
                    int radius = (int)std::round(std::hypot(dx, dy));
                    if (app.brush <= 2) drawCircle(app.ren, app.p0.x, app.p0.y, radius, false);
                    else for (int i = 0; i < app.brush; ++i) drawCircle(app.ren, app.p0.x, app.p0.y, radius + i/2, false);
                } break;
                default: break;
            }
        }

        // Simple HUD
        SDL_Rect hud{0,0, app.W, 28};
        SDL_SetRenderDrawColor(app.ren, 30,30,30,220);
        SDL_RenderFillRect(app.ren, &hud);
        // current color box
        Color cur = (app.tool == Tool::Eraser) ? Color{255,255,255,255} : PALETTE[app.colorIdx];
        SDL_SetRenderDrawColor(app.ren, cur.r, cur.g, cur.b, 255);
        SDL_Rect swatch{8,6,16,16};
        SDL_RenderFillRect(app.ren, &swatch);
        // outline
        SDL_SetRenderDrawColor(app.ren, 200,200,200,255);
        SDL_RenderDrawRect(app.ren, &swatch);

        SDL_RenderPresent(app.ren);
        SDL_Delay(10);
    }

    SDL_DestroyTexture(app.canvas);
    SDL_DestroyRenderer(app.ren);
    SDL_DestroyWindow(app.window);
    SDL_Quit();
    return 0;
}
