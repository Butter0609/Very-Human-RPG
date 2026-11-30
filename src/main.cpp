#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <random>
#include <string>
#include <vector>
#include "cardClass.hpp"
#include "animations.hpp"
#include "battle.hpp"

namespace {
enum class MenuMode { None, Inventory, Pause };

struct MenuButton {
    SDL_FRect bounds;
    const char* label;
};

struct Room {
    SDL_Texture* texture;
    SDL_FRect bounds;
    float scale;
    float width;
    float height;
    std::vector<SDL_FRect> obstacles;
    std::vector<Uint8> collisionMask;
    std::vector<Uint8> playerOnlyCollisionMask;
    std::vector<Uint8> carOnlyCollisionMask;
};

SDL_Texture* createRoomTexture(SDL_Renderer* renderer, SDL_Surface* atlas,
                               const SDL_Rect& sourceRect) {
    SDL_Surface* roomSurface = SDL_CreateSurface(sourceRect.w, sourceRect.h,
                                                  SDL_PIXELFORMAT_RGBA32);
    if (!roomSurface || !SDL_BlitSurface(atlas, &sourceRect, roomSurface, nullptr)) {
        std::cerr << "Couldn't crop room from indoor map: " << SDL_GetError() << '\n';
        SDL_DestroySurface(roomSurface);
        return nullptr;
    }

    if (!SDL_LockSurface(roomSurface)) {
        std::cerr << "Couldn't lock room surface: " << SDL_GetError() << '\n';
        SDL_DestroySurface(roomSurface);
        return nullptr;
    }
    for (int y = 0; y < roomSurface->h; ++y) {
        auto* pixel = static_cast<Uint8*>(roomSurface->pixels) + y * roomSurface->pitch;
        for (int x = 0; x < roomSurface->w; ++x, pixel += 4) {
            const bool checkerBackground =
                (pixel[0] == 255 && pixel[1] == 196 && pixel[2] == 222) ||
                (pixel[0] == 142 && pixel[1] == 255 && pixel[2] == 146);
            const bool atlasPadding = pixel[0] == 0 && pixel[1] == 0 && pixel[2] == 0;
            if (checkerBackground || atlasPadding) {
                pixel[3] = 0;
            }
        }
    }
    SDL_UnlockSurface(roomSurface);

    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, roomSurface);
    SDL_DestroySurface(roomSurface);
    if (!texture) {
        std::cerr << "Couldn't create room texture: " << SDL_GetError() << '\n';
        return nullptr;
    }
    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
    return texture;
}

SDL_Texture* createMapTexture(SDL_Renderer* renderer, SDL_Surface* atlas,
                              const SDL_Rect& sourceRect) {
    SDL_Surface* mapSurface = SDL_CreateSurface(sourceRect.w, sourceRect.h,
                                                 SDL_PIXELFORMAT_RGBA32);
    if (!mapSurface || !SDL_BlitSurface(atlas, &sourceRect, mapSurface, nullptr)) {
        std::cerr << "Couldn't crop outdoor map: " << SDL_GetError() << '\n';
        SDL_DestroySurface(mapSurface);
        return nullptr;
    }

    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, mapSurface);
    SDL_DestroySurface(mapSurface);
    if (!texture) {
        std::cerr << "Couldn't create outdoor map texture: " << SDL_GetError() << '\n';
        return nullptr;
    }
    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
    return texture;
}

std::vector<Uint8> createReferenceCollisionMask(SDL_Surface* reference,
                                                SDL_Surface* map,
                                                const SDL_Rect& sourceRect,
                                                bool preserveUnderpass = false) {
    if (!reference || !map) {
        return {};
    }
    SDL_Surface* maskSurface = SDL_CreateSurface(sourceRect.w, sourceRect.h,
                                                  SDL_PIXELFORMAT_RGBA32);
    SDL_Surface* mapSurface = SDL_CreateSurface(sourceRect.w, sourceRect.h,
                                                 SDL_PIXELFORMAT_RGBA32);
    if (!maskSurface || !mapSurface ||
        !SDL_BlitSurface(reference, &sourceRect, maskSurface, nullptr) ||
        !SDL_BlitSurface(map, &sourceRect, mapSurface, nullptr)) {
        std::cerr << "Couldn't crop housing collision reference: " << SDL_GetError() << '\n';
        SDL_DestroySurface(maskSurface);
        SDL_DestroySurface(mapSurface);
        return {};
    }

    std::vector<Uint8> mask(static_cast<size_t>(sourceRect.w) * sourceRect.h);
    if (!SDL_LockSurface(maskSurface)) {
        std::cerr << "Couldn't lock housing collision reference: " << SDL_GetError() << '\n';
        SDL_DestroySurface(maskSurface);
        SDL_DestroySurface(mapSurface);
        return {};
    }
    if (!SDL_LockSurface(mapSurface)) {
        std::cerr << "Couldn't lock housing map: " << SDL_GetError() << '\n';
        SDL_UnlockSurface(maskSurface);
        SDL_DestroySurface(maskSurface);
        SDL_DestroySurface(mapSurface);
        return {};
    }
    for (int y = 0; y < sourceRect.h; ++y) {
        const auto* pixel = static_cast<const Uint8*>(maskSurface->pixels) +
                            y * maskSurface->pitch;
        const auto* mapPixel = static_cast<const Uint8*>(mapSurface->pixels) +
                               y * mapSurface->pitch;
        for (int x = 0; x < sourceRect.w; ++x, pixel += 4, mapPixel += 4) {
            const bool blackReferenceStroke =
                pixel[0] == 0 && pixel[1] == 0 && pixel[2] == 0;
            const bool blackInOriginalMap =
                mapPixel[0] == 0 && mapPixel[1] == 0 && mapPixel[2] == 0;
            const bool underpassOpening = preserveUnderpass && x >= 140 && x < 550 &&
                                          y >= 585 && y < 622;
            mask[static_cast<size_t>(y) * sourceRect.w + x] =
                blackReferenceStroke && !blackInOriginalMap && !underpassOpening;
        }
    }
    SDL_UnlockSurface(maskSurface);
    SDL_UnlockSurface(mapSurface);
    SDL_DestroySurface(maskSurface);
    SDL_DestroySurface(mapSurface);
    return mask;
}

std::vector<Uint8> createColorLayerMask(SDL_Surface* atlas, const SDL_Rect& sourceRect,
                                       Uint8 red, Uint8 green, Uint8 blue) {
    SDL_Surface* layerSurface = SDL_CreateSurface(sourceRect.w, sourceRect.h,
                                                   SDL_PIXELFORMAT_RGBA32);
    if (!layerSurface || !SDL_BlitSurface(atlas, &sourceRect, layerSurface, nullptr)) {
        std::cerr << "Couldn't crop colored map layer: " << SDL_GetError() << '\n';
        SDL_DestroySurface(layerSurface);
        return {};
    }

    std::vector<Uint8> mask(static_cast<size_t>(sourceRect.w) * sourceRect.h);
    if (!SDL_LockSurface(layerSurface)) {
        std::cerr << "Couldn't lock colored map layer: " << SDL_GetError() << '\n';
        SDL_DestroySurface(layerSurface);
        return {};
    }
    for (int y = 0; y < sourceRect.h; ++y) {
        const auto* pixel = static_cast<const Uint8*>(layerSurface->pixels) +
                            y * layerSurface->pitch;
        for (int x = 0; x < sourceRect.w; ++x, pixel += 4) {
            const bool exactColor =
                pixel[0] == red && pixel[1] == green && pixel[2] == blue;
            const bool highlightedGreen = red == 0 && green == 255 && blue == 0 &&
                                          pixel[0] == 128 && pixel[1] == 255 &&
                                          pixel[2] == 128;
            mask[static_cast<size_t>(y) * sourceRect.w + x] =
                exactColor || highlightedGreen;
        }
    }
    SDL_UnlockSurface(layerSurface);
    SDL_DestroySurface(layerSurface);
    return mask;
}

SDL_Texture* createColorOverlayTexture(SDL_Renderer* renderer, SDL_Surface* mapAtlas,
                                       SDL_Surface* layerAtlas,
                                       const SDL_Rect& sourceRect,
                                       Uint8 red, Uint8 green, Uint8 blue) {
    SDL_Surface* overlaySurface = SDL_CreateSurface(sourceRect.w, sourceRect.h,
                                                     SDL_PIXELFORMAT_RGBA32);
    SDL_Surface* layerSurface = SDL_CreateSurface(sourceRect.w, sourceRect.h,
                                                   SDL_PIXELFORMAT_RGBA32);
    if (!overlaySurface || !layerSurface ||
        !SDL_BlitSurface(mapAtlas, &sourceRect, overlaySurface, nullptr) ||
        !SDL_BlitSurface(layerAtlas, &sourceRect, layerSurface, nullptr)) {
        std::cerr << "Couldn't crop outdoor foreground layer: " << SDL_GetError() << '\n';
        SDL_DestroySurface(overlaySurface);
        SDL_DestroySurface(layerSurface);
        return nullptr;
    }

    if (!SDL_LockSurface(overlaySurface)) {
        std::cerr << "Couldn't lock outdoor foreground layer: " << SDL_GetError() << '\n';
        SDL_DestroySurface(overlaySurface);
        SDL_DestroySurface(layerSurface);
        return nullptr;
    }
    if (!SDL_LockSurface(layerSurface)) {
        std::cerr << "Couldn't lock outdoor layer reference: " << SDL_GetError() << '\n';
        SDL_UnlockSurface(overlaySurface);
        SDL_DestroySurface(overlaySurface);
        SDL_DestroySurface(layerSurface);
        return nullptr;
    }
    const size_t pixelCount = static_cast<size_t>(sourceRect.w) * sourceRect.h;
    std::vector<Uint8> redBoundary(pixelCount);
    std::vector<Uint8> exterior(pixelCount);
    for (int y = 0; y < sourceRect.h; ++y) {
        const auto* layerPixel = static_cast<const Uint8*>(layerSurface->pixels) +
                                 y * layerSurface->pitch;
        for (int x = 0; x < sourceRect.w; ++x, layerPixel += 4) {
            const bool exactRed =
                layerPixel[0] == red && layerPixel[1] == green && layerPixel[2] == blue;
            const bool blendedRed = layerPixel[0] >= 128 &&
                                    layerPixel[0] > layerPixel[1] + 50 &&
                                    layerPixel[0] > layerPixel[2] + 50;
            redBoundary[static_cast<size_t>(y) * sourceRect.w + x] =
                exactRed || blendedRed;
        }
    }

    std::vector<size_t> floodStack;
    auto addExteriorPixel = [&](int x, int y) {
        const size_t index = static_cast<size_t>(y) * sourceRect.w + x;
        if (!redBoundary[index] && !exterior[index]) {
            exterior[index] = 1;
            floodStack.push_back(index);
        }
    };
    for (int x = 0; x < sourceRect.w; ++x) {
        addExteriorPixel(x, 0);
        addExteriorPixel(x, sourceRect.h - 1);
    }
    for (int y = 0; y < sourceRect.h; ++y) {
        addExteriorPixel(0, y);
        addExteriorPixel(sourceRect.w - 1, y);
    }
    while (!floodStack.empty()) {
        const size_t index = floodStack.back();
        floodStack.pop_back();
        const int x = static_cast<int>(index % sourceRect.w);
        const int y = static_cast<int>(index / sourceRect.w);
        if (x > 0) addExteriorPixel(x - 1, y);
        if (x + 1 < sourceRect.w) addExteriorPixel(x + 1, y);
        if (y > 0) addExteriorPixel(x, y - 1);
        if (y + 1 < sourceRect.h) addExteriorPixel(x, y + 1);
    }

    for (int y = 0; y < sourceRect.h; ++y) {
        auto* mapPixel = static_cast<Uint8*>(overlaySurface->pixels) +
                         y * overlaySurface->pitch;
        for (int x = 0; x < sourceRect.w; ++x, mapPixel += 4) {
            const size_t index = static_cast<size_t>(y) * sourceRect.w + x;
            const int mapX = sourceRect.x + x;
            const int mapY = sourceRect.y + y;
            const bool insideLowerBridgeForeground =
                mapX >= 258 && mapX < 322 && mapY >= 1102 && mapY < 1150;
            if (!redBoundary[index] && exterior[index] &&
                !insideLowerBridgeForeground) {
                mapPixel[3] = 0;
            }
        }
    }
    SDL_UnlockSurface(layerSurface);
    SDL_UnlockSurface(overlaySurface);

    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, overlaySurface);
    SDL_DestroySurface(overlaySurface);
    SDL_DestroySurface(layerSurface);
    if (!texture) {
        std::cerr << "Couldn't create outdoor foreground texture: " << SDL_GetError() << '\n';
        return nullptr;
    }
    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
    return texture;
}

std::vector<Uint8> createRoomFloorCollisionMask(SDL_Surface* atlas,
                                                const SDL_Rect& sourceRect) {
    SDL_Surface* roomSurface = SDL_CreateSurface(sourceRect.w, sourceRect.h,
                                                  SDL_PIXELFORMAT_RGBA32);
    if (!roomSurface || !SDL_BlitSurface(atlas, &sourceRect, roomSurface, nullptr)) {
        std::cerr << "Couldn't crop DMV room collision data: " << SDL_GetError() << '\n';
        SDL_DestroySurface(roomSurface);
        return {};
    }

    std::vector<Uint8> mask(static_cast<size_t>(sourceRect.w) * sourceRect.h);
    if (!SDL_LockSurface(roomSurface)) {
        std::cerr << "Couldn't lock DMV room collision data: " << SDL_GetError() << '\n';
        SDL_DestroySurface(roomSurface);
        return {};
    }
    for (int y = 0; y < sourceRect.h; ++y) {
        const auto* pixel = static_cast<const Uint8*>(roomSurface->pixels) +
                            y * roomSurface->pitch;
        for (int x = 0; x < sourceRect.w; ++x, pixel += 4) {
            const int mapX = sourceRect.x + x;
            const int mapY = sourceRect.y + y;
            const bool carpetFloor =
                (pixel[0] == 200 && pixel[1] == 128 && pixel[2] == 120) ||
                (pixel[0] == 216 && pixel[1] == 168 && pixel[2] == 160) ||
                (pixel[0] == 184 && pixel[1] == 96 && pixel[2] == 80) ||
                (pixel[0] == 192 && pixel[1] == 88 && pixel[2] == 64);
            const bool entranceMat = mapX >= 648 && mapX < 682 &&
                                     mapY >= 438 && mapY < 462;
            mask[static_cast<size_t>(y) * sourceRect.w + x] =
                !(carpetFloor || entranceMat);
        }
    }
    SDL_UnlockSurface(roomSurface);
    SDL_DestroySurface(roomSurface);
    return mask;
}

std::vector<Uint8> createYellowRoomCollisionMask(SDL_Surface* atlas,
                                                 const SDL_Rect& sourceRect) {
    SDL_Surface* roomSurface = SDL_CreateSurface(sourceRect.w, sourceRect.h,
                                                  SDL_PIXELFORMAT_RGBA32);
    if (!roomSurface || !SDL_BlitSurface(atlas, &sourceRect, roomSurface, nullptr)) {
        std::cerr << "Couldn't crop yellow room collision data: " << SDL_GetError() << '\n';
        SDL_DestroySurface(roomSurface);
        return {};
    }

    std::vector<Uint8> mask(static_cast<size_t>(sourceRect.w) * sourceRect.h);
    if (!SDL_LockSurface(roomSurface)) {
        std::cerr << "Couldn't lock yellow room collision data: " << SDL_GetError() << '\n';
        SDL_DestroySurface(roomSurface);
        return {};
    }
    for (int y = 0; y < sourceRect.h; ++y) {
        const auto* pixel = static_cast<const Uint8*>(roomSurface->pixels) +
                            y * roomSurface->pitch;
        for (int x = 0; x < sourceRect.w; ++x, pixel += 4) {
            const int mapX = sourceRect.x + x;
            const int mapY = sourceRect.y + y;
            const bool tiledFloor =
                (pixel[0] == 216 && pixel[1] == 208 && pixel[2] == 80) ||
                (pixel[0] == 176 && pixel[1] == 176 && pixel[2] == 160) ||
                (pixel[0] == 208 && pixel[1] == 208 && pixel[2] == 176) ||
                (pixel[0] == 240 && pixel[1] == 240 && pixel[2] == 160);
            const bool upperWall = mapY < 65;
            const bool longCounter = mapX >= 320 && mapY >= 95 && mapY < 130;
            const bool tableFootprint = mapX >= 337 && mapX < 372 &&
                                        mapY >= 50 && mapY < 84;
            const bool leftPassage = mapX < 298 && mapY >= 136;
            const bool rightPassage = mapX >= 402 && mapY >= 136;
            const bool walkable = (tiledFloor && !upperWall && !longCounter &&
                                   !tableFootprint) ||
                                  leftPassage || rightPassage;
            mask[static_cast<size_t>(y) * sourceRect.w + x] = !walkable;
        }
    }
    SDL_UnlockSurface(roomSurface);
    SDL_DestroySurface(roomSurface);
    return mask;
}

std::vector<Uint8> createRedWorkroomCollisionMask(SDL_Surface* atlas,
                                                  const SDL_Rect& sourceRect) {
    SDL_Surface* roomSurface = SDL_CreateSurface(sourceRect.w, sourceRect.h,
                                                  SDL_PIXELFORMAT_RGBA32);
    if (!roomSurface || !SDL_BlitSurface(atlas, &sourceRect, roomSurface, nullptr)) {
        std::cerr << "Couldn't crop red workroom collision data: " << SDL_GetError() << '\n';
        SDL_DestroySurface(roomSurface);
        return {};
    }

    std::vector<Uint8> mask(static_cast<size_t>(sourceRect.w) * sourceRect.h);
    if (!SDL_LockSurface(roomSurface)) {
        std::cerr << "Couldn't lock red workroom collision data: " << SDL_GetError() << '\n';
        SDL_DestroySurface(roomSurface);
        return {};
    }
    for (int y = 0; y < sourceRect.h; ++y) {
        const auto* pixel = static_cast<const Uint8*>(roomSurface->pixels) +
                            y * roomSurface->pitch;
        for (int x = 0; x < sourceRect.w; ++x, pixel += 4) {
            const bool carpetFloor =
                (pixel[0] == 200 && pixel[1] == 128 && pixel[2] == 120) ||
                (pixel[0] == 216 && pixel[1] == 168 && pixel[2] == 160) ||
                (pixel[0] == 184 && pixel[1] == 96 && pixel[2] == 80) ||
                (pixel[0] == 192 && pixel[1] == 88 && pixel[2] == 64);
            const bool computerChairRow = (y >= 78 && y < 97) || (y >= 127 && y < 146);
            const bool computerChair = computerChairRow &&
                                       ((x >= 83 && x < 103) ||
                                        (x >= 146 && x < 166) ||
                                        (x >= 210 && x < 230));
            const bool receptionChairs =
                (x >= 14 && x < 31 && y >= 77 && y < 96) ||
                (x >= 32 && x < 65 && y >= 95 && y < 113);
            const bool leftDoorOpening = x >= 18 && x < 40 && y < 39;
            const bool rightDoorOpening = x >= 210 && x < 232 && y < 39;
            const bool walkable = carpetFloor || computerChair || receptionChairs ||
                                  leftDoorOpening || rightDoorOpening;
            mask[static_cast<size_t>(y) * sourceRect.w + x] = !walkable;
        }
    }
    SDL_UnlockSurface(roomSurface);
    SDL_DestroySurface(roomSurface);
    return mask;
}

SDL_FRect toScreenRect(const Room& room, const SDL_FRect& mapRect) {
    return {room.bounds.x + mapRect.x * room.scale,
            room.bounds.y + mapRect.y * room.scale,
            mapRect.w * room.scale, mapRect.h * room.scale};
}

bool overlaps(const SDL_FRect& first, const SDL_FRect& second) {
    return first.x < second.x + second.w && first.x + first.w > second.x &&
           first.y < second.y + second.h && first.y + first.h > second.y;
}

std::vector<MenuButton> getMenuButtons(MenuMode mode) {
    if (mode == MenuMode::Pause) {
        return {{{270.0f, 245.0f, 260.0f, 42.0f}, "Resume"},
                {{270.0f, 299.0f, 260.0f, 42.0f}, "Inventory"},
                {{270.0f, 353.0f, 260.0f, 42.0f}, "Quit"}};
    }
    if (mode == MenuMode::Inventory) {
        return {{{270.0f, 390.0f, 260.0f, 42.0f}, "Close"}};
    }
    return {};
}

bool contains(const SDL_FRect& rect, float x, float y) {
    return x >= rect.x && x <= rect.x + rect.w &&
           y >= rect.y && y <= rect.y + rect.h;
}

void drawButton(SDL_Renderer* renderer, const MenuButton& button, bool selected) {
    SDL_SetRenderDrawColor(renderer, selected ? 72 : 48, selected ? 116 : 62,
                           selected ? 124 : 78, 255);
    SDL_RenderFillRect(renderer, &button.bounds);
    SDL_SetRenderDrawColor(renderer, 180, 218, 210, 255);
    SDL_RenderRect(renderer, &button.bounds);
    SDL_RenderDebugText(renderer, button.bounds.x + 14.0f,
                        button.bounds.y + 16.0f, button.label);
}
}

int main() {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        cerr << "SDL_Init failed: " << SDL_GetError() << '\n';
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow("My Game", 800, 600, SDL_WINDOW_RESIZABLE);

    if (!window) {
        cerr << "Could not create window: " << SDL_GetError() << '\n';
        SDL_Quit();
        return 1;
    }

    SDL_Renderer* renderer = SDL_CreateRenderer(window, nullptr);

    if (!renderer) {
        cerr << "Could not create renderer: " << SDL_GetError() << '\n';
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    if (!SDL_SetRenderLogicalPresentation(renderer, 800, 600,
                                         SDL_LOGICAL_PRESENTATION_LETTERBOX)) {
        cerr << "Could not set logical render size: " << SDL_GetError() << '\n';
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    const char* basePath = SDL_GetBasePath();
    if (!basePath) {
        cerr << "Couldn't locate executable: " << SDL_GetError() << '\n';
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    const string spritePath = string(basePath) + "assets/playerSprite.bmp";

    SDL_Surface* surface = SDL_LoadBMP(spritePath.c_str());
    if (!surface) {
        cerr << "Couldn't load BMP: " << SDL_GetError() << '\n';
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    SDL_Surface* rgbaSurface = SDL_ConvertSurface(surface, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(surface);
    if (!rgbaSurface) {
        cerr << "Couldn't convert sprite transparency: " << SDL_GetError() << '\n';
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    if (!SDL_LockSurface(rgbaSurface)) {
        cerr << "Couldn't lock sprite surface: " << SDL_GetError() << '\n';
        SDL_DestroySurface(rgbaSurface);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    for (int y = 0; y < rgbaSurface->h; ++y) {
        auto* pixel = static_cast<Uint8*>(rgbaSurface->pixels) + y * rgbaSurface->pitch;
        for (int x = 0; x < rgbaSurface->w; ++x, pixel += 4) {
            const bool atlasBackground = pixel[0] == 115 && pixel[1] == 197 && pixel[2] == 165;
            const bool frameSeparator = pixel[0] == 64 && pixel[1] == 64 && pixel[2] == 64;
            if (atlasBackground || frameSeparator) {
                pixel[3] = 0;
            }
        }
    }
    SDL_UnlockSurface(rgbaSurface);

    SDL_Texture* sprite = SDL_CreateTextureFromSurface(renderer, rgbaSurface);
    SDL_DestroySurface(rgbaSurface);

    if (!sprite) {
        cerr << "Couldn't create texture: " << SDL_GetError() << '\n';
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    if (!SDL_SetTextureBlendMode(sprite, SDL_BLENDMODE_BLEND)) {
        cerr << "Couldn't enable sprite transparency: " << SDL_GetError() << '\n';
        SDL_DestroyTexture(sprite);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    if (!SDL_SetTextureScaleMode(sprite, SDL_SCALEMODE_NEAREST)) {
        cerr << "Couldn't set sprite sampling mode: " << SDL_GetError() << '\n';
        SDL_DestroyTexture(sprite);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    const string mapPath = string(basePath) + "assets/indoorMaps1.bmp";
    SDL_Surface* mapAtlas = SDL_LoadBMP(mapPath.c_str());
    if (!mapAtlas) {
        cerr << "Couldn't load indoor maps: " << SDL_GetError() << '\n';
        SDL_DestroyTexture(sprite);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    const SDL_Rect diningRoomCrop = {576, 24, 176, 144};
    const SDL_Rect bedroomCrop = {800, 24, 144, 144};
        const SDL_Rect nextIndoorRoomCrop = {568, 306, 368, 162};
    const SDL_Rect topYellowRoomCrop = {282, 0, 136, 154};
    const SDL_Rect redWorkroomCrop = {636, 153, 280, 147};
    const SDL_Rect outdoorCityCrop = {0, 0, 735, 318};
    SDL_Texture* diningRoomTexture = createRoomTexture(renderer, mapAtlas, diningRoomCrop);
    SDL_Texture* bedroomTexture = createRoomTexture(renderer, mapAtlas, bedroomCrop);
        const string nextIndoorAtlasPath = string(basePath) + "assets/indoorMaps2.bmp";
        SDL_Surface* nextIndoorAtlas = SDL_LoadBMP(nextIndoorAtlasPath.c_str());
        SDL_Texture* nextIndoorRoomTexture = nextIndoorAtlas
                                   ? createRoomTexture(renderer, nextIndoorAtlas,
                                                 nextIndoorRoomCrop)
                                   : nullptr;
        std::vector<Uint8> nextIndoorCollisionMask = nextIndoorAtlas
                                         ? createRoomFloorCollisionMask(
                                             nextIndoorAtlas, nextIndoorRoomCrop)
                                         : std::vector<Uint8>{};
        SDL_Texture* topYellowRoomTexture = nextIndoorAtlas
                                                ? createRoomTexture(renderer, nextIndoorAtlas,
                                                                    topYellowRoomCrop)
                                                : nullptr;
        std::vector<Uint8> topYellowRoomCollisionMask = nextIndoorAtlas
                                                            ? createYellowRoomCollisionMask(
                                                                  nextIndoorAtlas,
                                                                  topYellowRoomCrop)
                                                            : std::vector<Uint8>{};
          SDL_Texture* redWorkroomTexture = nextIndoorAtlas
                                    ? createRoomTexture(renderer, nextIndoorAtlas,
                                                redWorkroomCrop)
                                    : nullptr;
          std::vector<Uint8> redWorkroomCollisionMask = nextIndoorAtlas
                                           ? createRedWorkroomCollisionMask(
                                               nextIndoorAtlas,
                                               redWorkroomCrop)
                                           : std::vector<Uint8>{};
        SDL_DestroySurface(nextIndoorAtlas);
    const string outdoorMapPath = string(basePath) + "assets/outdoorHomeMap.bmp";
    SDL_Surface* outdoorMapAtlas = SDL_LoadBMP(outdoorMapPath.c_str());
    SDL_Texture* outdoorCityTexture = outdoorMapAtlas
                                          ? createMapTexture(renderer, outdoorMapAtlas,
                                                             outdoorCityCrop)
                                          : nullptr;
    const string housingBordersPath = string(basePath) + "assets/Borders1.bmp";
    SDL_Surface* housingBordersAtlas = SDL_LoadBMP(housingBordersPath.c_str());
    std::vector<Uint8> housingCollisionMask = housingBordersAtlas && outdoorMapAtlas
                                      ? createReferenceCollisionMask(
                                                        housingBordersAtlas, outdoorMapAtlas,
                                                        outdoorCityCrop)
                                                  : std::vector<Uint8>{};
    SDL_DestroySurface(housingBordersAtlas);
    SDL_DestroySurface(outdoorMapAtlas);
    const string outsideMapPath = string(basePath) + "assets/outsideMap.bmp";
    const SDL_Rect outsideMapCrop = {0, 0, 648, 1606};
    const SDL_Rect bridgeForegroundCrop = {140, 455, 410, 175};
    SDL_Surface* outsideMapAtlas = SDL_LoadBMP(outsideMapPath.c_str());
    SDL_Texture* outsideMapTexture = outsideMapAtlas
                                         ? createMapTexture(renderer, outsideMapAtlas,
                                                            outsideMapCrop)
                                         : nullptr;
    const string outsideLayersPath = string(basePath) + "assets/layers1.bmp";
    SDL_Surface* outsideLayersAtlas = SDL_LoadBMP(outsideLayersPath.c_str());
    SDL_Texture* outsideForegroundTexture = outsideMapAtlas && outsideLayersAtlas
                                                ? createColorOverlayTexture(
                                                      renderer, outsideMapAtlas,
                                                      outsideLayersAtlas, outsideMapCrop,
                                                      255, 0, 0)
                                                : nullptr;
    std::vector<Uint8> outsidePlayerOnlyCollisionMask = outsideLayersAtlas
                                                            ? createColorLayerMask(
                                                                  outsideLayersAtlas,
                                                                  outsideMapCrop, 0, 255, 0)
                                                            : std::vector<Uint8>{};
    std::vector<Uint8> outsideCarOnlyCollisionMask = outsideLayersAtlas
                                                        ? createColorLayerMask(
                                                              outsideLayersAtlas,
                                                              outsideMapCrop, 0, 0, 255)
                                                        : std::vector<Uint8>{};
    const string outsideBordersPath = string(basePath) + "assets/Borders2.bmp";
    SDL_Surface* outsideBordersAtlas = SDL_LoadBMP(outsideBordersPath.c_str());
    std::vector<Uint8> outsideCollisionMask = outsideBordersAtlas && outsideMapAtlas
                                                  ? createReferenceCollisionMask(
                                                        outsideBordersAtlas, outsideMapAtlas,
                                                        outsideMapCrop, true)
                                                  : std::vector<Uint8>{};
    SDL_DestroySurface(outsideBordersAtlas);
    SDL_DestroySurface(outsideLayersAtlas);
    SDL_DestroySurface(outsideMapAtlas);
    SDL_DestroySurface(mapAtlas);
    if (!diningRoomTexture || !bedroomTexture || !nextIndoorRoomTexture ||
        nextIndoorCollisionMask.empty() || !topYellowRoomTexture ||
        topYellowRoomCollisionMask.empty() || !redWorkroomTexture ||
        redWorkroomCollisionMask.empty() || !outdoorCityTexture ||
        housingCollisionMask.empty() ||
        !outsideMapTexture || !outsideForegroundTexture || outsideCollisionMask.empty() ||
        outsidePlayerOnlyCollisionMask.empty() || outsideCarOnlyCollisionMask.empty()) {
        SDL_DestroyTexture(diningRoomTexture);
        SDL_DestroyTexture(bedroomTexture);
        SDL_DestroyTexture(nextIndoorRoomTexture);
        SDL_DestroyTexture(topYellowRoomTexture);
        SDL_DestroyTexture(redWorkroomTexture);
        SDL_DestroyTexture(outdoorCityTexture);
        SDL_DestroyTexture(outsideMapTexture);
        SDL_DestroyTexture(outsideForegroundTexture);
        SDL_DestroyTexture(sprite);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    SDL_Event event;
    bool running = true;
    constexpr float playerWidth = 52.0f;
    constexpr float playerHeight = 108.0f;
    constexpr float mapScale = 4.0f;
    Room diningRoom{diningRoomTexture,
                    {(800.0f - diningRoomCrop.w * mapScale) / 2.0f, 12.0f,
                     diningRoomCrop.w * mapScale, diningRoomCrop.h * mapScale},
                    mapScale, static_cast<float>(diningRoomCrop.w),
                    static_cast<float>(diningRoomCrop.h),
                    {{98.0f, 96.0f, 27.0f, 28.0f},
                     {80.0f, 96.0f, 15.0f, 17.0f},
                     {80.0f, 113.0f, 15.0f, 17.0f},
                     {129.0f, 96.0f, 15.0f, 17.0f},
                     {129.0f, 113.0f, 15.0f, 17.0f},
                     {97.0f, 66.0f, 16.0f, 20.0f},
                     {113.0f, 67.0f, 29.0f, 16.0f},
                     {0.0f, 42.0f, 28.0f, 4.0f},
                     {52.0f, 42.0f, 124.0f, 4.0f},
                     {28.0f, 32.0f, 4.0f, 13.0f},
                     {48.0f, 32.0f, 4.0f, 13.0f}}};
    Room bedroom{bedroomTexture,
                 {(800.0f - bedroomCrop.w * mapScale) / 2.0f, 12.0f,
                  bedroomCrop.w * mapScale, bedroomCrop.h * mapScale},
                 mapScale, static_cast<float>(bedroomCrop.w),
                 static_cast<float>(bedroomCrop.h),
                 {{108.0f, 78.0f, 18.0f, 32.0f},
                  {63.0f, 28.0f, 18.0f, 27.0f},
                  {83.0f, 39.0f, 12.0f, 16.0f},
                  {112.0f, 26.0f, 31.0f, 30.0f},
                  {0.0f, 42.0f, 12.0f, 4.0f},
                  {36.0f, 42.0f, 108.0f, 4.0f},
                  {12.0f, 32.0f, 4.0f, 13.0f},
                  {32.0f, 32.0f, 4.0f, 13.0f},
                  {130.0f, 48.0f, 14.0f, 15.0f}}};
    Room nextIndoorRoom{nextIndoorRoomTexture,
                        {0.0f, 0.0f, nextIndoorRoomCrop.w * mapScale,
                         nextIndoorRoomCrop.h * mapScale},
                        mapScale, static_cast<float>(nextIndoorRoomCrop.w),
                        static_cast<float>(nextIndoorRoomCrop.h),
                        {}, nextIndoorCollisionMask};
    Room topYellowRoom{topYellowRoomTexture,
                       {0.0f, 0.0f, topYellowRoomCrop.w * mapScale,
                        topYellowRoomCrop.h * mapScale},
                       mapScale, static_cast<float>(topYellowRoomCrop.w),
                       static_cast<float>(topYellowRoomCrop.h),
                       {}, topYellowRoomCollisionMask};
    Room redWorkroom{redWorkroomTexture,
                     {0.0f, 0.0f, redWorkroomCrop.w * mapScale,
                      redWorkroomCrop.h * mapScale},
                     mapScale, static_cast<float>(redWorkroomCrop.w),
                     static_cast<float>(redWorkroomCrop.h),
                     {}, redWorkroomCollisionMask};
    Room outdoorCity{outdoorCityTexture,
                     {0.0f, 0.0f, outdoorCityCrop.w * mapScale,
                      outdoorCityCrop.h * mapScale},
                     mapScale, static_cast<float>(outdoorCityCrop.w),
                     static_cast<float>(outdoorCityCrop.h),
                     {}, housingCollisionMask};
    Room outsideWorld{outsideMapTexture,
                      {0.0f, 0.0f, outsideMapCrop.w * mapScale,
                       outsideMapCrop.h * mapScale},
                      mapScale, static_cast<float>(outsideMapCrop.w),
                      static_cast<float>(outsideMapCrop.h),
                      {}, outsideCollisionMask, outsidePlayerOnlyCollisionMask,
                      outsideCarOnlyCollisionMask};
    struct CitySpawn {
        float centerX;
        float footY;
        float doorLineY;
        float doorHalfWidth;
    };
    const std::array<CitySpawn, 3> citySpawns = {{{584.0f, 96.0f, 78.0f, 8.0f},
                                                  {329.0f, 246.0f, 228.0f, 8.0f},
                                                  {534.0f, 244.0f, 226.0f, 8.0f}}};
    std::random_device randomDevice;
    std::mt19937 randomEngine(randomDevice());
    std::uniform_int_distribution<int> spawnChoice(0,
                                                    static_cast<int>(citySpawns.size()) - 1);
    const CitySpawn citySpawn = citySpawns[spawnChoice(randomEngine)];
    constexpr float topYellowEntranceCenterX = 584.0f;
    constexpr float topYellowExitCenterX = 612.0f;
    constexpr float outdoorWorkroomDoorThresholdY = 278.0f;
    const std::array<float, 2> outdoorWorkroomDoorCentersX = {256.0f, 303.0f};
    const std::array<float, 2> redWorkroomDoorCentersX = {28.0f, 220.0f};
    int outdoorWorkroomDoorIndex = 0;
    constexpr float futureMapDoorThresholdY = 1428.0f;
    constexpr float futureMapDoorHalfWidth = 9.0f;
    const std::array<float, 2> futureMapDoorCentersX = {272.0f, 321.0f};
    float outsideReturnDoorCenterX = futureMapDoorCentersX[0];
    int currentRoom = 1;
    Room* activeRoom = &bedroom;
    float playerX = bedroom.bounds.x + 93.0f * mapScale;
    float playerY = bedroom.bounds.y + 75.0f * mapScale;
    constexpr float walkSpeed = 150.0f;
    constexpr float runSpeed = 270.0f;
    constexpr int frameWidth = 16;
    constexpr int frameHeight = 33;
    constexpr int frameColumnStride = 17;
    constexpr int walkStartX = 2;
    constexpr int runStartX = 56;
    int directionRow = 0;
    int animationFrame = 0;
    Uint64 lastFrameTime = SDL_GetTicks();
    Uint64 previousTime = lastFrameTime;
    MenuMode menuMode = MenuMode::None;
    int selectedButton = 0;
    float mouseX = -1.0f;
    float mouseY = -1.0f;
    std::string interactionMessage;
    Uint64 interactionMessageUntil = 0;
    bool doormatMessageShown = false;
    bool cityExitMessageShown = false;
    bool redWorkroomAwaitingSeat = false;
    bool redWorkroomEventTriggered = false;
    bool doorWalkActive = false;
    bool doorWalkAligning = false;
    bool doorWalkHorizontal = false;
    float doorWalkRemaining = 0.0f;
    int doorTargetRoom = 0;
    float doorWalkTargetX = 0.0f;
    float cameraX = 0.0f;
    float cameraY = 0.0f;
    //286-193 & 299-207 AI
    const std::vector<std::string> prologuePages = {
        "In life, only three things are promised",
        "Birth...",
        "Death...",
        "And the DMV.",
        "Luckly for me, I missed my registration renewal date",
        "I'll need to go to the DMV to get eveything sorted out",
    };
    int prologuePage = 0;
    bool showingPrologue = true;
    int prologueVisibleCharacters = 0;
    constexpr Uint64 prologueCharacterDelay = 35;
    Uint64 nextPrologueCharacterTime = SDL_GetTicks();

    while (running) {
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                running = false;
            } else if (showingPrologue) {
                const bool advancePrologue =
                    event.type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
                    (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat);
                if (advancePrologue) {
                    const std::string& currentPage = prologuePages[prologuePage];
                    if (prologueVisibleCharacters < static_cast<int>(currentPage.size())) {
                        prologueVisibleCharacters = static_cast<int>(currentPage.size());
                    } else if (prologuePage + 1 < static_cast<int>(prologuePages.size())) {
                        ++prologuePage;
                        prologueVisibleCharacters = 0;
                        nextPrologueCharacterTime = SDL_GetTicks();
                    } else {
                        showingPrologue = false;
                    }
                }
            } else if (event.type == SDL_EVENT_MOUSE_MOTION) {
                mouseX = event.motion.x;
                mouseY = event.motion.y;
                const auto buttons = getMenuButtons(menuMode);
                for (int index = 0; index < static_cast<int>(buttons.size()); ++index) {
                    if (contains(buttons[index].bounds, mouseX, mouseY)) {
                        selectedButton = index;
                    }
                }
            } else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                       event.button.button == SDL_BUTTON_LEFT) {
                mouseX = event.button.x;
                mouseY = event.button.y;
                const auto buttons = getMenuButtons(menuMode);
                for (int index = 0; index < static_cast<int>(buttons.size()); ++index) {
                    if (!contains(buttons[index].bounds, mouseX, mouseY)) {
                        continue;
                    }
                    selectedButton = index;
                    if (menuMode == MenuMode::Pause) {
                        if (index == 0) menuMode = MenuMode::None;
                        else if (index == 1) menuMode = MenuMode::Inventory;
                        else running = false;
                    } else if (menuMode == MenuMode::Inventory) {
                        menuMode = MenuMode::None;
                    }
                    selectedButton = 0;
                    break;
                }
            } else if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
                const SDL_Keycode key = event.key.key;
                if (key == SDLK_ESCAPE) {
                    menuMode = menuMode == MenuMode::Pause ? MenuMode::None : MenuMode::Pause;
                    selectedButton = 0;
                } else if (key == SDLK_TAB) {
                    menuMode = menuMode == MenuMode::Inventory ? MenuMode::None : MenuMode::Inventory;
                    selectedButton = 0;
                } else if (key == SDLK_E && menuMode == MenuMode::None) {
                    bool nearFutureMapDoor = false;
                    if (currentRoom == 3) {
                        const float mapCenterX =
                            (playerX + playerWidth * 0.5f - outsideWorld.bounds.x) /
                            outsideWorld.scale;
                        const float mapFootY =
                            (playerY + playerHeight - outsideWorld.bounds.y) /
                            outsideWorld.scale;
                        for (const float doorCenterX : futureMapDoorCentersX) {
                            if (std::abs(mapCenterX - doorCenterX) <= 20.0f &&
                                mapFootY >= futureMapDoorThresholdY - 16.0f &&
                                mapFootY <= futureMapDoorThresholdY + 28.0f) {
                                nearFutureMapDoor = true;
                                break;
                            }
                        }
                    }
                    interactionMessage = nearFutureMapDoor
                                             ? "The DMV entrance is here."
                                             : "Nothing nearby to interact with.";
                    interactionMessageUntil = SDL_GetTicks() + 1800;
                } else if (menuMode != MenuMode::None &&
                           (key == SDLK_DOWN || key == SDLK_S || key == SDLK_UP || key == SDLK_W)) {
                    const auto buttons = getMenuButtons(menuMode);
                    if (!buttons.empty()) {
                        const int delta = (key == SDLK_DOWN || key == SDLK_S) ? 1 : -1;
                        selectedButton = (selectedButton + delta + static_cast<int>(buttons.size())) %
                                         static_cast<int>(buttons.size());
                    }
                } else if (menuMode != MenuMode::None &&
                           (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE)) {
                    if (menuMode == MenuMode::Pause) {
                        if (selectedButton == 0) menuMode = MenuMode::None;
                        else if (selectedButton == 1) menuMode = MenuMode::Inventory;
                        else running = false;
                    } else if (menuMode == MenuMode::Inventory) {
                        menuMode = MenuMode::None;
                    }
                    selectedButton = 0;
                }
            }
        }
//390- 412 AI
        if (showingPrologue) {
            const std::string& currentPage = prologuePages[prologuePage];
            const int pageLength = static_cast<int>(currentPage.size());
            const Uint64 now = SDL_GetTicks();
            while (prologueVisibleCharacters < pageLength &&
                   now >= nextPrologueCharacterTime) {
                ++prologueVisibleCharacters;
                nextPrologueCharacterTime += prologueCharacterDelay;
            }
            const std::string visibleText = currentPage.substr(0, prologueVisibleCharacters);

            SDL_SetRenderDrawColor(renderer, 25, 30, 45, 255);
            SDL_RenderClear(renderer);
            SDL_SetRenderDrawColor(renderer, 225, 238, 222, 255);
            SDL_RenderDebugText(renderer, 64.0f, 280.0f, visibleText.c_str());
            const char* prompt = prologueVisibleCharacters < pageLength
                                     ? "Any button to reveal the rest..."
                                     : "Any button to continue...";
            SDL_RenderDebugText(renderer, 64.0f, 560.0f, prompt);
            SDL_RenderPresent(renderer);
            continue;
        }

        const Uint64 now = SDL_GetTicks();
        const float deltaTime = std::min(static_cast<float>(now - previousTime) / 1000.0f, 0.05f);
        previousTime = now;
        const bool* keys = SDL_GetKeyboardState(nullptr);
        const bool movingEnabled = menuMode == MenuMode::None && !doorWalkActive;
        float moveX = 0.0f;
        float moveY = 0.0f;
        if (movingEnabled) {
            if (keys[SDL_SCANCODE_LEFT] || keys[SDL_SCANCODE_A]) moveX -= 1.0f;
            if (keys[SDL_SCANCODE_RIGHT] || keys[SDL_SCANCODE_D]) moveX += 1.0f;
            if (keys[SDL_SCANCODE_UP] || keys[SDL_SCANCODE_W]) moveY -= 1.0f;
            if (keys[SDL_SCANCODE_DOWN] || keys[SDL_SCANCODE_S]) moveY += 1.0f;
        }
        if (doorWalkActive) {
            const bool walkingDownThroughDoor =
                doorTargetRoom == 2 || (currentRoom == 4 && doorTargetRoom == 3);
            if (doorWalkHorizontal) {
                moveX = 1.0f;
                moveY = 0.0f;
            } else {
                moveY = walkingDownThroughDoor ? 1.0f : -1.0f;
            }
        }
        const bool isMoving = doorWalkActive || moveX != 0.0f || moveY != 0.0f;
        const bool isRunning = isMoving && !doorWalkActive &&
                               (keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT]);
        if (isMoving) {
            if (moveX == 0.0f || moveY == 0.0f) {
                if (std::abs(moveY) >= std::abs(moveX)) {
                    directionRow = moveY < 0.0f ? 3 : 0;
                } else {
                    directionRow = moveX < 0.0f ? 2 : 1;
                }
            }
            const float length = std::sqrt(moveX * moveX + moveY * moveY);
            moveX /= length;
            moveY /= length;
            const float speed = doorWalkActive ? 44.0f : (isRunning ? runSpeed : walkSpeed);
            if (doorWalkActive) {
                if (doorWalkAligning) {
                    const float offsetX = doorWalkTargetX - playerX;
                    const float alignmentStep = 80.0f * deltaTime;
                    if (std::abs(offsetX) <= alignmentStep) {
                        playerX = doorWalkTargetX;
                        doorWalkAligning = false;
                        doorWalkRemaining = 0.75f;
                        directionRow = 3;
                        animationFrame = 0;
                        lastFrameTime = now;
                    } else {
                        playerX += std::copysign(alignmentStep, offsetX);
                        directionRow = offsetX < 0.0f ? 2 : 1;
                    }
                } else {
                    const bool walkingDownThroughDoor =
                        doorTargetRoom == 2 || (currentRoom == 4 && doorTargetRoom == 3);
                    if (doorWalkHorizontal) {
                        directionRow = 1;
                        playerX = std::min(activeRoom->bounds.x + activeRoom->bounds.w - playerWidth,
                                           playerX + speed * deltaTime);
                    } else if (walkingDownThroughDoor) {
                        directionRow = 0;
                        playerY = std::min(activeRoom->bounds.y + activeRoom->bounds.h - playerHeight,
                                           playerY + speed * deltaTime);
                    } else {
                        directionRow = 3;
                        playerY = std::max(activeRoom->bounds.y, playerY - speed * deltaTime);
                    }
                    doorWalkRemaining -= deltaTime;
                    if (doorWalkRemaining <= 0.0f) {
                        const int sourceRoom = currentRoom;
                        currentRoom = doorTargetRoom;
                        activeRoom = currentRoom == 0 ? &diningRoom
                                    : currentRoom == 1 ? &bedroom
                                    : currentRoom == 2 ? &outdoorCity
                                    : currentRoom == 3 ? &outsideWorld
                                    : currentRoom == 4 ? &nextIndoorRoom
                                    : currentRoom == 5 ? &topYellowRoom : &redWorkroom;
                        if (currentRoom == 0) {
                            playerX = activeRoom->bounds.x +
                                      (40.0f - playerWidth / (2.0f * activeRoom->scale)) * activeRoom->scale;
                            playerY = activeRoom->bounds.y + 43.0f * activeRoom->scale;
                        } else if (currentRoom == 1) {
                            playerX = activeRoom->bounds.x +
                                      (24.0f - playerWidth / (2.0f * activeRoom->scale)) * activeRoom->scale;
                            playerY = activeRoom->bounds.y + 51.0f * activeRoom->scale;
                        } else if (currentRoom == 2 && sourceRoom == 0) {
                            playerX = activeRoom->bounds.x +
                                      (citySpawn.centerX - playerWidth /
                                                               (2.0f * activeRoom->scale)) *
                                          activeRoom->scale;
                            playerY = activeRoom->bounds.y +
                                      citySpawn.footY * activeRoom->scale - playerHeight;
                            directionRow = 0;
                            cityExitMessageShown = false;
                            cameraX = std::clamp(playerX + playerWidth * 0.5f - 800.0f / 2.0f,
                                                 0.0f, activeRoom->bounds.w - 800.0f);
                            cameraY = std::clamp(playerY + playerHeight * 0.5f - 600.0f / 2.0f,
                                                 0.0f, activeRoom->bounds.h - 600.0f);
                        } else if (currentRoom == 2 && sourceRoom != 5) {
                            playerX = activeRoom->bounds.x + (280.0f - playerWidth /
                                                                      (2.0f * activeRoom->scale)) *
                                                              activeRoom->scale;
                            playerY = activeRoom->bounds.y + 30.0f * activeRoom->scale - playerHeight;
                            directionRow = 0;
                            cameraX = 0.0f;
                            cameraY = 0.0f;
                        } else if (currentRoom == 3 && sourceRoom == 2) {
                            playerX = activeRoom->bounds.x + (300.0f - playerWidth /
                                                                      (2.0f * activeRoom->scale)) *
                                                              activeRoom->scale;
                            playerY = activeRoom->bounds.y + 1530.0f * activeRoom->scale -
                                      playerHeight;
                            directionRow = 3;
                            cameraX = std::clamp(playerX + playerWidth * 0.5f - 400.0f,
                                                 0.0f, activeRoom->bounds.w - 800.0f);
                            cameraY = std::clamp(playerY + playerHeight * 0.5f - 300.0f,
                                                 0.0f, activeRoom->bounds.h - 600.0f);
                        } else if (currentRoom == 3 && sourceRoom == 6) {
                            const float doorCenterX =
                                outdoorWorkroomDoorCentersX[outdoorWorkroomDoorIndex];
                            playerX = activeRoom->bounds.x +
                                      (doorCenterX - playerWidth /
                                                         (2.0f * activeRoom->scale)) *
                                          activeRoom->scale;
                            playerY = activeRoom->bounds.y +
                                      (outdoorWorkroomDoorThresholdY + 12.0f) *
                                          activeRoom->scale -
                                      playerHeight;
                            directionRow = 3;
                            cameraX = std::clamp(playerX + playerWidth * 0.5f - 400.0f,
                                                 0.0f, activeRoom->bounds.w - 800.0f);
                            cameraY = std::clamp(playerY + playerHeight * 0.5f - 300.0f,
                                                 0.0f, activeRoom->bounds.h - 600.0f);
                        } else if (currentRoom == 3) {
                            playerX = activeRoom->bounds.x +
                                      (outsideReturnDoorCenterX - playerWidth /
                                                                       (2.0f * activeRoom->scale)) *
                                          activeRoom->scale;
                            playerY = activeRoom->bounds.y + 1450.0f * activeRoom->scale -
                                      playerHeight;
                            directionRow = 0;
                            cameraX = std::clamp(playerX + playerWidth * 0.5f - 400.0f,
                                                 0.0f, activeRoom->bounds.w - 800.0f);
                            cameraY = std::clamp(playerY + playerHeight * 0.5f - 300.0f,
                                                 0.0f, activeRoom->bounds.h - 600.0f);
                        } else if (currentRoom == 4) {
                            constexpr float entranceCenterX = 97.0f;
                            constexpr float entranceFootY = 142.0f;
                            playerX = activeRoom->bounds.x +
                                      (entranceCenterX - playerWidth /
                                                             (2.0f * activeRoom->scale)) *
                                          activeRoom->scale;
                            playerY = activeRoom->bounds.y + entranceFootY *
                                                               activeRoom->scale -
                                      playerHeight;
                            directionRow = 3;
                            cameraX = std::clamp(playerX + playerWidth * 0.5f - 400.0f,
                                                 0.0f, activeRoom->bounds.w - 800.0f);
                            cameraY = std::clamp(playerY + playerHeight * 0.5f - 300.0f,
                                                 0.0f, activeRoom->bounds.h - 600.0f);
                        } else if (currentRoom == 6 && sourceRoom == 3) {
                            const float roomDoorCenterX =
                                redWorkroomDoorCentersX[outdoorWorkroomDoorIndex];
                            playerX = activeRoom->bounds.x +
                                      (roomDoorCenterX - playerWidth /
                                                           (2.0f * activeRoom->scale)) *
                                          activeRoom->scale;
                            playerY = activeRoom->bounds.y + 38.0f * activeRoom->scale -
                                      playerHeight;
                            directionRow = 0;
                            redWorkroomAwaitingSeat = true;
                            redWorkroomEventTriggered = false;
                            cameraX = std::clamp(playerX + playerWidth * 0.5f - 400.0f,
                                                 0.0f, activeRoom->bounds.w - 800.0f);
                            cameraY = 0.0f;
                        } else if (currentRoom == 5 && sourceRoom == 2) {
                            constexpr float entranceCenterX = 8.0f;
                            constexpr float entranceFootY = 142.0f;
                            playerX = activeRoom->bounds.x +
                                      (entranceCenterX - playerWidth /
                                                             (2.0f * activeRoom->scale)) *
                                          activeRoom->scale;
                            playerY = activeRoom->bounds.y + entranceFootY *
                                                               activeRoom->scale -
                                      playerHeight;
                            directionRow = 0;
                            cameraX = 0.0f;
                            cameraY = std::clamp(playerY + playerHeight * 0.5f - 300.0f,
                                                 0.0f, activeRoom->bounds.h - 600.0f);
                        } else if (currentRoom == 2 && sourceRoom == 5) {
                            playerX = activeRoom->bounds.x +
                                      (topYellowExitCenterX - playerWidth /
                                                                  (2.0f * activeRoom->scale)) *
                                          activeRoom->scale;
                            playerY = activeRoom->bounds.y + 96.0f * activeRoom->scale -
                                      playerHeight;
                            directionRow = 1;
                            cameraX = std::clamp(playerX + playerWidth * 0.5f - 400.0f,
                                                 0.0f, activeRoom->bounds.w - 800.0f);
                            cameraY = std::clamp(playerY + playerHeight * 0.5f - 300.0f,
                                                 0.0f, activeRoom->bounds.h - 600.0f);
                        } else {
                            constexpr float entranceCenterX = 97.0f;
                            constexpr float entranceFootY = 142.0f;
                            playerX = activeRoom->bounds.x +
                                      (entranceCenterX - playerWidth /
                                                             (2.0f * activeRoom->scale)) *
                                          activeRoom->scale;
                            playerY = activeRoom->bounds.y + entranceFootY *
                                                               activeRoom->scale -
                                      playerHeight;
                            directionRow = 3;
                            cameraX = std::clamp(playerX + playerWidth * 0.5f - 400.0f,
                                                 0.0f, activeRoom->bounds.w - 800.0f);
                            cameraY = std::clamp(playerY + playerHeight * 0.5f - 300.0f,
                                                 0.0f, activeRoom->bounds.h - 600.0f);
                        }
                        if (sourceRoom == 2 && currentRoom == 0) {
                            playerX = activeRoom->bounds.x +
                                      (40.0f - playerWidth /
                                                   (2.0f * activeRoom->scale)) *
                                          activeRoom->scale;
                            playerY = activeRoom->bounds.y +
                                      110.0f * activeRoom->scale - playerHeight;
                            directionRow = 3;
                        }
                        doorWalkActive = false;
                        doorWalkHorizontal = false;
                        doormatMessageShown = false;
                    }
                }
            } else {
            const float minX = activeRoom->bounds.x;
            const float maxX = activeRoom->bounds.x + activeRoom->bounds.w - playerWidth;
            const float minY = activeRoom->bounds.y;
            const float maxY = activeRoom->bounds.y + activeRoom->bounds.h - playerHeight;
            auto collidesAt = [&](float x, float y) {
                const SDL_FRect footBox = {x + playerWidth * 0.2f,
                                           y + playerHeight * 0.78f,
                                           playerWidth * 0.6f, playerHeight * 0.22f};
                if (!activeRoom->collisionMask.empty()) {
                    const float localLeft =
                        (footBox.x - activeRoom->bounds.x) / activeRoom->scale;
                    const float localRight =
                        (footBox.x + footBox.w - activeRoom->bounds.x) / activeRoom->scale;
                    const float localTop =
                        (footBox.y - activeRoom->bounds.y) / activeRoom->scale;
                    const float localBottom =
                        (footBox.y + footBox.h - activeRoom->bounds.y) / activeRoom->scale;
                    const int firstX = std::max(
                        0, static_cast<int>(std::floor(localLeft)));
                    const int lastX = std::min(
                        static_cast<int>(activeRoom->width) - 1,
                        static_cast<int>(std::ceil(localRight)) - 1);
                    const int firstY = std::max(
                        0, static_cast<int>(std::floor(localTop)));
                    const int lastY = std::min(
                        static_cast<int>(activeRoom->height) - 1,
                        static_cast<int>(std::ceil(localBottom)) - 1);
                    for (int mapY = firstY; mapY <= lastY; ++mapY) {
                        for (int mapX = firstX; mapX <= lastX; ++mapX) {
                            const size_t collisionIndex =
                                static_cast<size_t>(mapY) *
                                    static_cast<size_t>(activeRoom->width) +
                                static_cast<size_t>(mapX);
                            const bool sharedCollision =
                                activeRoom->collisionMask[collisionIndex];
                            const bool playerOnlyCollision =
                                currentRoom == 3 &&
                                collisionIndex < activeRoom->playerOnlyCollisionMask.size() &&
                                activeRoom->playerOnlyCollisionMask[collisionIndex];
                            const bool maskedCollision =
                                sharedCollision || playerOnlyCollision;
                            if (!maskedCollision) {
                                continue;
                            }

                            bool atHouseDoor = false;
                            if (currentRoom == 2) {
                                const float pixelCenterX = static_cast<float>(mapX) + 0.5f;
                                const float pixelCenterY = static_cast<float>(mapY) + 0.5f;
                                for (const CitySpawn& houseDoor : citySpawns) {
                                    const bool withinDoorWidth =
                                        std::abs(pixelCenterX - houseDoor.centerX) <=
                                        houseDoor.doorHalfWidth;
                                    const bool withinDoorHeight =
                                        pixelCenterY >= houseDoor.doorLineY - 4.0f &&
                                        pixelCenterY <= houseDoor.footY + 2.0f;
                                    if (withinDoorWidth && withinDoorHeight) {
                                        atHouseDoor = true;
                                        break;
                                    }
                                }
                                const bool atTopYellowRightDoor =
                                    std::abs(pixelCenterX - topYellowExitCenterX) <= 8.0f &&
                                    pixelCenterY >= 74.0f && pixelCenterY <= 99.0f;
                                atHouseDoor = atHouseDoor || atTopYellowRightDoor;
                            }
                            bool atFutureMapDoor = false;
                            if (currentRoom == 3) {
                                const float pixelCenterX = static_cast<float>(mapX) + 0.5f;
                                const float pixelCenterY = static_cast<float>(mapY) + 0.5f;
                                for (const float doorCenterX : outdoorWorkroomDoorCentersX) {
                                    const bool withinDoorWidth =
                                        std::abs(pixelCenterX - doorCenterX) <= 9.0f;
                                    const bool withinDoorWall =
                                        pixelCenterY >= outdoorWorkroomDoorThresholdY - 18.0f &&
                                        pixelCenterY <= outdoorWorkroomDoorThresholdY + 5.0f;
                                    if (withinDoorWidth && withinDoorWall) {
                                        atFutureMapDoor = true;
                                        break;
                                    }
                                }
                                for (const float doorCenterX : futureMapDoorCentersX) {
                                    const bool withinDoorWidth =
                                        std::abs(pixelCenterX - doorCenterX) <=
                                        futureMapDoorHalfWidth;
                                    const bool withinDoorWall =
                                        pixelCenterY >= futureMapDoorThresholdY - 2.0f &&
                                        pixelCenterY <= futureMapDoorThresholdY + 5.0f;
                                    if (withinDoorWidth && withinDoorWall) {
                                        atFutureMapDoor = true;
                                        break;
                                    }
                                }
                            }
                            if (!atHouseDoor && !atFutureMapDoor) {
                                return true;
                            }
                        }
                    }
                }
                for (const SDL_FRect& obstacle : activeRoom->obstacles) {
                    if (overlaps(footBox, toScreenRect(*activeRoom, obstacle))) {
                        return true;
                    }
                }
                return false;
            };
            const float previousPlayerX = playerX;
            const float previousPlayerY = playerY;
            const float nextX = std::clamp(playerX + moveX * speed * deltaTime, minX, maxX);
            if (!collidesAt(nextX, playerY)) {
                playerX = nextX;
            }
            const float nextY = std::clamp(playerY + moveY * speed * deltaTime, minY, maxY);
            if (!collidesAt(playerX, nextY)) {
                playerY = nextY;
            }

            const float playerCenterX = playerX + playerWidth * 0.5f;
            const float playerFootY = playerY + playerHeight;
            const float localCenterX = (playerCenterX - activeRoom->bounds.x) / activeRoom->scale;
            const float localFootY = (playerFootY - activeRoom->bounds.y) / activeRoom->scale;
            if (currentRoom == 1 && moveY < 0.0f && localCenterX >= 17.0f &&
                localCenterX <= 31.0f && localFootY <= 50.0f) {
                doorWalkActive = true;
                doorTargetRoom = 0;
                doorWalkRemaining = 0.75f;
                doorWalkTargetX = activeRoom->bounds.x +
                                  (24.0f - playerWidth / (2.0f * activeRoom->scale)) *
                                      activeRoom->scale;
                doorWalkAligning = true;
            } else if (currentRoom == 0 && moveY < 0.0f && localCenterX >= 33.0f &&
                       localCenterX <= 47.0f && localFootY <= 50.0f) {
                doorWalkActive = true;
                doorTargetRoom = 1;
                doorWalkRemaining = 0.75f;
                doorWalkTargetX = activeRoom->bounds.x +
                                  (40.0f - playerWidth / (2.0f * activeRoom->scale)) *
                                      activeRoom->scale;
                doorWalkAligning = true;
            }

            const float updatedLocalX = (playerX + playerWidth * 0.5f - activeRoom->bounds.x) /
                                        activeRoom->scale;
            const float updatedLocalY = (playerY + playerHeight - activeRoom->bounds.y) /
                                        activeRoom->scale;
            const bool onUnconnectedMat = currentRoom == 0 && updatedLocalX >= 16.0f &&
                                          updatedLocalX <= 48.0f && updatedLocalY >= 139.0f;
            if (onUnconnectedMat && !doormatMessageShown) {
                doorWalkActive = true;
                doorWalkAligning = false;
                doorTargetRoom = 2;
                doorWalkRemaining = 0.3f;
                doormatMessageShown = true;
            } else if (!onUnconnectedMat) {
                doormatMessageShown = false;
            }

            if (currentRoom == 2) {
                const float cityCenterX =
                    (playerX + playerWidth * 0.5f - activeRoom->bounds.x) / activeRoom->scale;
                const float cityFootY =
                    (playerY + playerHeight - activeRoom->bounds.y) / activeRoom->scale;
                const float previousCityFootY =
                    (previousPlayerY + playerHeight - activeRoom->bounds.y) /
                    activeRoom->scale;
                const bool crossedTopYellowEntrance =
                    moveY < 0.0f &&
                    std::abs(cityCenterX - topYellowEntranceCenterX) <= 8.0f &&
                    previousCityFootY > 78.0f && cityFootY <= 78.0f;
                if (crossedTopYellowEntrance) {
                    doorWalkActive = true;
                    doorWalkAligning = false;
                    doorWalkHorizontal = false;
                    doorTargetRoom = 5;
                    doorWalkRemaining = 0.35f;
                } else if (moveY < 0.0f &&
                    std::abs(cityCenterX - citySpawn.centerX) <= citySpawn.doorHalfWidth &&
                    previousCityFootY > citySpawn.doorLineY &&
                    cityFootY <= citySpawn.doorLineY) {
                    doorWalkActive = true;
                    doorWalkAligning = false;
                    doorTargetRoom = 0;
                    doorWalkRemaining = 0.35f;
                }
                const bool atNorthPath = playerY <= activeRoom->bounds.y &&
                                         cityCenterX >= 256.0f && cityCenterX <= 304.0f;
                const bool atWestPath = playerX <= activeRoom->bounds.x &&
                                        cityFootY >= 116.0f && cityFootY <= 152.0f;
                const bool atEastPath =
                    playerX >= activeRoom->bounds.x + activeRoom->bounds.w - playerWidth &&
                    cityFootY >= 116.0f && cityFootY <= 152.0f;
                const bool atSouthPath =
                    playerY >= activeRoom->bounds.y + activeRoom->bounds.h - playerHeight &&
                    cityCenterX >= 256.0f && cityCenterX <= 304.0f;
                if ((atNorthPath || atWestPath || atEastPath || atSouthPath) &&
                    !cityExitMessageShown) {
                    interactionMessage = atNorthPath
                                             ? "The northern route leads to the next area."
                                             : "This is not the way to the DMV.";
                    interactionMessageUntil = now + 2500;
                    cityExitMessageShown = true;
                } else if (!atNorthPath && !atWestPath && !atEastPath && !atSouthPath) {
                    cityExitMessageShown = false;
                }
                if (atNorthPath && moveY < 0.0f) {
                    doorWalkActive = true;
                    doorWalkAligning = false;
                    doorTargetRoom = 3;
                    doorWalkRemaining = 0.35f;
                }
            } else if (currentRoom == 3) {
                const float worldCenterX =
                    (playerX + playerWidth * 0.5f - activeRoom->bounds.x) /
                    activeRoom->scale;
                const float worldFootY =
                    (playerY + playerHeight - activeRoom->bounds.y) / activeRoom->scale;
                const float previousWorldFootY =
                    (previousPlayerY + playerHeight - activeRoom->bounds.y) /
                    activeRoom->scale;
                bool crossedFutureMapDoor = false;
                if (moveY < 0.0f && previousWorldFootY > futureMapDoorThresholdY &&
                    worldFootY <= futureMapDoorThresholdY) {
                    for (const float doorCenterX : futureMapDoorCentersX) {
                        if (std::abs(worldCenterX - doorCenterX) <= futureMapDoorHalfWidth) {
                            crossedFutureMapDoor = true;
                            break;
                        }
                    }
                }
                bool crossedWorkroomDoor = false;
                if (moveY < 0.0f && previousWorldFootY > outdoorWorkroomDoorThresholdY &&
                    worldFootY <= outdoorWorkroomDoorThresholdY) {
                    for (int doorIndex = 0;
                         doorIndex < static_cast<int>(outdoorWorkroomDoorCentersX.size());
                         ++doorIndex) {
                        if (std::abs(worldCenterX -
                                     outdoorWorkroomDoorCentersX[doorIndex]) <= 10.0f) {
                            outdoorWorkroomDoorIndex = doorIndex;
                            crossedWorkroomDoor = true;
                            break;
                        }
                    }
                }
                if (crossedWorkroomDoor) {
                    doorWalkActive = true;
                    doorWalkAligning = false;
                    doorWalkHorizontal = false;
                    doorTargetRoom = 6;
                    doorWalkRemaining = 0.35f;
                } else if (crossedFutureMapDoor) {
                    outsideReturnDoorCenterX =
                        std::abs(worldCenterX - futureMapDoorCentersX[0]) <=
                                std::abs(worldCenterX - futureMapDoorCentersX[1])
                            ? futureMapDoorCentersX[0]
                            : futureMapDoorCentersX[1];
                    doorWalkActive = true;
                    doorWalkAligning = false;
                    doorTargetRoom = 4;
                    doorWalkRemaining = 0.35f;
                }
                const bool atSouthTrailExit =
                    playerY >= activeRoom->bounds.y + activeRoom->bounds.h - playerHeight &&
                    worldCenterX >= 260.0f && worldCenterX <= 340.0f;
                if (atSouthTrailExit && moveY > 0.0f) {
                    doorWalkActive = true;
                    doorWalkAligning = false;
                    doorTargetRoom = 2;
                    doorWalkRemaining = 0.35f;
                }
            } else if (currentRoom == 4) {
                const float roomCenterX =
                    (playerX + playerWidth * 0.5f - activeRoom->bounds.x) /
                    activeRoom->scale;
                const float roomFootY =
                    (playerY + playerHeight - activeRoom->bounds.y) / activeRoom->scale;
                const float previousRoomFootY =
                    (previousPlayerY + playerHeight - activeRoom->bounds.y) /
                    activeRoom->scale;
                const bool crossedEntranceMat =
                    moveY > 0.0f && previousRoomFootY < 142.0f && roomFootY >= 142.0f &&
                    roomCenterX >= 80.0f && roomCenterX <= 114.0f;
                if (crossedEntranceMat) {
                    doorWalkActive = true;
                    doorWalkAligning = false;
                    doorWalkHorizontal = false;
                    doorTargetRoom = 3;
                    doorWalkRemaining = 0.35f;
                }
            } else if (currentRoom == 5) {
                const float roomCenterX =
                    (playerX + playerWidth * 0.5f - activeRoom->bounds.x) /
                    activeRoom->scale;
                const float previousRoomCenterX =
                    (previousPlayerX + playerWidth * 0.5f - activeRoom->bounds.x) /
                    activeRoom->scale;
                const float roomFootY =
                    (playerY + playerHeight - activeRoom->bounds.y) / activeRoom->scale;
                if (moveX > 0.0f && previousRoomCenterX < 128.0f &&
                    roomCenterX >= 128.0f && roomFootY >= 136.0f) {
                    doorWalkActive = true;
                    doorWalkAligning = false;
                    doorWalkHorizontal = true;
                    doorTargetRoom = 2;
                    doorWalkRemaining = 0.35f;
                }
            } else if (currentRoom == 6) {
                const float roomCenterX =
                    (playerX + playerWidth * 0.5f - activeRoom->bounds.x) /
                    activeRoom->scale;
                const float roomFootY =
                    (playerY + playerHeight - activeRoom->bounds.y) / activeRoom->scale;
                const float previousRoomFootY =
                    (previousPlayerY + playerHeight - activeRoom->bounds.y) /
                    activeRoom->scale;
                const std::array<float, 3> workroomSeatCentersX = {93.0f, 156.0f, 220.0f};
                const std::array<float, 2> workroomSeatCentersY = {87.0f, 136.0f};
                if (redWorkroomAwaitingSeat) {
                    for (const float seatCenterY : workroomSeatCentersY) {
                        for (const float seatCenterX : workroomSeatCentersX) {
                            if (std::abs(roomCenterX - seatCenterX) <= 6.0f &&
                                std::abs(roomFootY - seatCenterY) <= 5.0f) {
                                redWorkroomAwaitingSeat = false;
                                redWorkroomEventTriggered = true;
                                break;
                            }
                        }
                        if (redWorkroomEventTriggered) break;
                    }
                }
                if (moveY < 0.0f && previousRoomFootY > 35.0f && roomFootY <= 35.0f) {
                    for (int doorIndex = 0;
                         doorIndex < static_cast<int>(redWorkroomDoorCentersX.size());
                         ++doorIndex) {
                        if (std::abs(roomCenterX - redWorkroomDoorCentersX[doorIndex]) <= 10.0f) {
                            outdoorWorkroomDoorIndex = doorIndex;
                            doorWalkActive = true;
                            doorWalkAligning = false;
                            doorWalkHorizontal = false;
                            doorTargetRoom = 3;
                            doorWalkRemaining = 0.35f;
                            redWorkroomAwaitingSeat = false;
                            break;
                        }
                    }
                }
            }
            }
            const Uint64 frameDuration = doorWalkActive && !doorWalkAligning
                                             ? 250
                                             : (isRunning ? 90 : 150);
            if (now - lastFrameTime >= frameDuration) {
                animationFrame = (animationFrame + 1) % 3;
                lastFrameTime = now;
            }
        } else {
            animationFrame = 0;
            lastFrameTime = now;
        }

        if (currentRoom == 2 || currentRoom == 3 || currentRoom == 4 ||
            currentRoom == 5 || currentRoom == 6) {
            constexpr float leftThreshold = 800.0f / 3.0f;
            constexpr float rightThreshold = 800.0f * 2.0f / 3.0f;
            constexpr float topThreshold = 600.0f / 3.0f;
            constexpr float bottomThreshold = 600.0f * 2.0f / 3.0f;
            const float maxCameraX = std::max(0.0f, activeRoom->bounds.w - 800.0f);
            const float maxCameraY = std::max(0.0f, activeRoom->bounds.h - 600.0f);
            const float screenPlayerX = playerX + playerWidth * 0.5f - cameraX;
            const float screenPlayerY = playerY + playerHeight * 0.5f - cameraY;
            if (screenPlayerX < leftThreshold) {
                cameraX = std::clamp(playerX + playerWidth * 0.5f - leftThreshold, 0.0f,
                                     maxCameraX);
            } else if (screenPlayerX > rightThreshold) {
                cameraX = std::clamp(playerX + playerWidth * 0.5f - rightThreshold, 0.0f,
                                     maxCameraX);
            }
            if (screenPlayerY < topThreshold) {
                cameraY = std::clamp(playerY + playerHeight * 0.5f - topThreshold, 0.0f,
                                     maxCameraY);
            } else if (screenPlayerY > bottomThreshold) {
                cameraY = std::clamp(playerY + playerHeight * 0.5f - bottomThreshold, 0.0f,
                                     maxCameraY);
            }
        } else {
            cameraX = 0.0f;
            cameraY = 0.0f;
        }

        SDL_SetRenderDrawColor(renderer, 25, 30, 45, 255);
        SDL_RenderClear(renderer);
        SDL_FRect mapDestination = activeRoom->bounds;
        mapDestination.x -= cameraX;
        mapDestination.y -= cameraY;
        SDL_RenderTexture(renderer, activeRoom->texture, nullptr, &mapDestination);
        const int animationStartX = isRunning ? runStartX : walkStartX;
        const SDL_FRect sourceRect = {
            static_cast<float>(animationStartX + animationFrame * frameColumnStride),
            static_cast<float>(89 + directionRow * frameHeight),
            static_cast<float>(frameWidth), static_cast<float>(frameHeight)
        };
        const SDL_FRect playerRect = {playerX - cameraX, playerY - cameraY,
                          playerWidth, playerHeight};
        SDL_RenderTexture(renderer, sprite, &sourceRect, &playerRect);
        if (currentRoom == 3) {
            const SDL_FRect foregroundDestination = {
                outsideWorld.bounds.x - cameraX, outsideWorld.bounds.y - cameraY,
                outsideWorld.bounds.w, outsideWorld.bounds.h};
            SDL_RenderTexture(renderer, outsideForegroundTexture, nullptr,
                              &foregroundDestination);
        }
        if (currentRoom == 0) {
            const SDL_FRect stairForegroundSource = {28.0f, 0.0f, 24.0f, 29.0f};
            const SDL_FRect stairForegroundDest = toScreenRect(diningRoom, stairForegroundSource);
            SDL_RenderTexture(renderer, diningRoom.texture, &stairForegroundSource,
                              &stairForegroundDest);
        } else if (currentRoom == 1) {
            const SDL_FRect stairForegroundSource = {12.0f, 0.0f, 24.0f, 29.0f};
            const SDL_FRect stairForegroundDest = toScreenRect(bedroom, stairForegroundSource);
            SDL_RenderTexture(renderer, bedroom.texture, &stairForegroundSource,
                              &stairForegroundDest);
        }
        if (currentRoom == 6 &&
            (redWorkroomAwaitingSeat || redWorkroomEventTriggered)) {
            const SDL_FRect eventBanner = {190.0f, 14.0f, 420.0f, 34.0f};
            SDL_SetRenderDrawColor(renderer, 18, 30, 34, 225);
            SDL_RenderFillRect(renderer, &eventBanner);
            SDL_SetRenderDrawColor(renderer, 210, 224, 198, 255);
            SDL_RenderRect(renderer, &eventBanner);
            SDL_SetRenderDrawColor(renderer, 245, 239, 218, 255);
            SDL_RenderDebugText(renderer, 208.0f, 27.0f,
                                redWorkroomEventTriggered
                                    ? "EVENT TRIGGERED!"
                                    : "Take a seat at one of the computers.");
        }

        if (menuMode != MenuMode::None) {
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 170);
            const SDL_FRect shade = {0.0f, 0.0f, 800.0f, 600.0f};
            SDL_RenderFillRect(renderer, &shade);
            SDL_SetRenderDrawColor(renderer, 27, 38, 48, 255);
            const SDL_FRect panel = {240.0f, 170.0f, 320.0f, 300.0f};
            SDL_RenderFillRect(renderer, &panel);
            SDL_SetRenderDrawColor(renderer, 145, 192, 183, 255);
            SDL_RenderRect(renderer, &panel);
            SDL_SetRenderDrawColor(renderer, 225, 238, 222, 255);
            SDL_RenderDebugText(renderer, 270.0f, 198.0f,
                                menuMode == MenuMode::Pause ? "Paused" : "Inventory");
            if (menuMode == MenuMode::Inventory) {
                SDL_RenderDebugText(renderer, 270.0f, 240.0f, "No items yet.");
            }
            const auto buttons = getMenuButtons(menuMode);
            for (int index = 0; index < static_cast<int>(buttons.size()); ++index) {
                drawButton(renderer, buttons[index], index == selectedButton);
            }
        } else {
            if (now < interactionMessageUntil) {
                SDL_SetRenderDrawColor(renderer, 225, 238, 222, 255);
                SDL_RenderDebugText(renderer, 12.0f, 560.0f, interactionMessage.c_str());
            }
        }
        SDL_RenderPresent(renderer);
    }

    SDL_DestroyTexture(diningRoomTexture);
    SDL_DestroyTexture(bedroomTexture);
    SDL_DestroyTexture(nextIndoorRoomTexture);
    SDL_DestroyTexture(topYellowRoomTexture);
    SDL_DestroyTexture(redWorkroomTexture);
    SDL_DestroyTexture(outdoorCityTexture);
    SDL_DestroyTexture(outsideMapTexture);
    SDL_DestroyTexture(outsideForegroundTexture);
    SDL_DestroyTexture(sprite);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
