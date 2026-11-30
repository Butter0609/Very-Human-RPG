#pragma once

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "cardClass.hpp"
//This page is practically completely AI generated

namespace battle_ui {

struct State {
    bool inventoryOpen = false;
    bool started = false;
    bool finished = false;
    bool poolSaved = false;
    bool rewardClaimed = false;
    bool rewardComplete = false;
    bool restartRequested = false;
    int hoveredCard = -1;
    int hoveredReward = -1;
    int enemyMaxHealth = 0;
    std::vector<card> playerPoolBeforeBattle;
    std::vector<card> rewardCards;
    std::string message;
};

inline const SDL_FRect inventoryButton{650.0f, 16.0f, 138.0f, 38.0f};
inline const SDL_FRect endTurnButton{650.0f, 62.0f, 138.0f, 38.0f};
inline const SDL_FRect inventoryPanel{420.0f, 112.0f, 368.0f, 330.0f};

inline SDL_FRect cardBounds(size_t index) {
    return {40.0f + static_cast<float>(index) * 145.0f, 390.0f, 137.0f, 170.0f};
}

inline SDL_FRect rewardCardBounds(size_t index) {
    return {40.0f + static_cast<float>(index) * 145.0f, 220.0f, 137.0f, 180.0f};
}

inline const SDL_FRect continueButton{330.0f, 455.0f, 140.0f, 42.0f};
inline const SDL_FRect restartButton{330.0f, 455.0f, 140.0f, 42.0f};

inline const char* statusName(status currentStatus) {
    switch (currentStatus) {
        case status::POISON: return "Poison";
        case status::REGENERATION: return "Regeneration";
        case status::CLEAR: return "Clear";
        case status::NONE: return "None";
    }
    return "Unknown";
}

inline bool contains(const SDL_FRect& rect, float x, float y) {
    return x >= rect.x && x <= rect.x + rect.w &&
           y >= rect.y && y <= rect.y + rect.h;
}

inline void drawPanel(SDL_Renderer* renderer, const SDL_FRect& bounds,
                      Uint8 red, Uint8 green, Uint8 blue) {
    SDL_SetRenderDrawColor(renderer, red, green, blue, 255);
    SDL_RenderFillRect(renderer, &bounds);
    SDL_SetRenderDrawColor(renderer, 145, 192, 183, 255);
    SDL_RenderRect(renderer, &bounds);
}

inline void drawHealthBar(SDL_Renderer* renderer, float x, float y, float width,
                          int health, int maximum) {
    const SDL_FRect background{x, y, width, 12.0f};
    SDL_SetRenderDrawColor(renderer, 64, 48, 54, 255);
    SDL_RenderFillRect(renderer, &background);

    const float ratio = maximum > 0
                            ? std::clamp(static_cast<float>(health) / maximum, 0.0f, 1.0f)
                            : 0.0f;
    const SDL_FRect fill{x, y, width * ratio, 12.0f};
    SDL_SetRenderDrawColor(renderer, 190, 75, 75, 255);
    SDL_RenderFillRect(renderer, &fill);
}

inline void start(actor& player, const actor& enemy, State& state) {
    if (state.started) return;

    state.playerPoolBeforeBattle = player.pool;
    state.poolSaved = true;
    player.player = true;
    state.enemyMaxHealth = std::max(enemy.health, 1);
    const bool uninitializedHand =
        player.hand.empty() ||
        std::all_of(player.hand.begin(), player.hand.end(),
                    [](const card& heldCard){ return heldCard.name.empty(); });
    if (uninitializedHand) {
        player.hand.clear();
        if (!player.pool.empty()) {
            player.hand.resize(PLAYER_MAX_HAND_SIZE);
            const int drawAmount = static_cast<int>(
                std::min(player.pool.size(),
                         static_cast<size_t>(PLAYER_MAX_HAND_SIZE)));
            playerDrawCards(player, drawAmount);
        }
    } else if (player.hand.size() != PLAYER_MAX_HAND_SIZE) {
        player.hand.resize(PLAYER_MAX_HAND_SIZE);
    }
    state.started = true;
}

inline void finish(actor& player, const actor& enemy, State& state) {
    if (state.finished) return;

    state.finished = true;
    if (state.poolSaved) {
        player.pool = state.playerPoolBeforeBattle;
        state.poolSaved = false;
    }

    state.rewardCards.clear();
    if (player.health <= 0) return;
    if (enemy.hand.empty()) return;

    std::vector<card> availableCards = enemy.hand;
    while (state.rewardCards.size() < 5) {
        if (availableCards.empty()) {
            availableCards = enemy.hand;
        }
        const size_t index = static_cast<size_t>(std::rand()) % availableCards.size();
        state.rewardCards.push_back(availableCards[index]);
        availableCards.erase(availableCards.begin() + index);
    }
}

inline void playCardFromHand(actor& player, actor& enemy, size_t index) {
    if (index >= player.hand.size()) return;

    // playCard refills slot zero and always removes the last slot; restore the
    // original hand minus the selected card, then keep the refill.
    const std::vector<card> handBeforePlay = player.hand;
    const size_t poolSizeBeforePlay = player.pool.size();
    playCard(player, enemy, player.hand[index]);

    const bool drewReplacement = player.pool.size() < poolSizeBeforePlay;
    const card replacement = drewReplacement ? player.hand.front() : card{};
    std::vector<card> nextHand;
    nextHand.reserve(PLAYER_MAX_HAND_SIZE);
    for (size_t handIndex = 0; handIndex < handBeforePlay.size(); ++handIndex) {
        if (handIndex != index) {
            nextHand.push_back(handBeforePlay[handIndex]);
        }
    }
    nextHand.push_back(replacement);
    player.hand.swap(nextHand);
}

inline void draw(SDL_Renderer* renderer, actor& player, const actor& enemy,
                 const std::vector<item>& inventory, State& state) {
    start(player, enemy, state);

    SDL_SetRenderDrawColor(renderer, 25, 30, 45, 255);
    SDL_RenderClear(renderer);

    drawPanel(renderer, {24.0f, 20.0f, 300.0f, 136.0f}, 37, 51, 58);
    SDL_SetRenderDrawColor(renderer, 225, 238, 222, 255);
    SDL_RenderDebugText(renderer, 40.0f, 38.0f, "PLAYER");
    SDL_RenderDebugText(renderer, 40.0f, 60.0f,
                        ("Health: " + std::to_string(player.health) + "/" +
                         std::to_string(PLAYER_MAX_HEALTH)).c_str());
    drawHealthBar(renderer, 40.0f, 84.0f, 260.0f, player.health, PLAYER_MAX_HEALTH);
    SDL_RenderDebugText(renderer, 40.0f, 104.0f,
                        (std::string("Status: ") + statusName(player.state)).c_str());
    SDL_RenderDebugText(renderer, 174.0f, 104.0f,
                        ("Atk buff: " +
                         std::to_string(static_cast<int>(std::round(player.atkbuffs * 100.0f))) +
                         "%").c_str());
    SDL_RenderDebugText(renderer, 40.0f, 122.0f,
                        ("Stamina: " + std::to_string(player.stamina) + "/" +
                         std::to_string(PLAYER_MAX_STAMINA)).c_str());
    SDL_RenderDebugText(renderer, 174.0f, 122.0f,
                        ("Defense: " + std::to_string(player.def)).c_str());

    drawPanel(renderer, {344.0f, 20.0f, 280.0f, 136.0f}, 58, 42, 48);
    SDL_SetRenderDrawColor(renderer, 225, 238, 222, 255);
    SDL_RenderDebugText(renderer, 360.0f, 38.0f, enemy.name.c_str());
    SDL_RenderDebugText(renderer, 360.0f, 60.0f,
                        ("Health: " + std::to_string(enemy.health)).c_str());
    drawHealthBar(renderer, 360.0f, 84.0f, 248.0f, enemy.health,
                  state.enemyMaxHealth);
    SDL_RenderDebugText(renderer, 360.0f, 104.0f,
                        (std::string("Status: ") + statusName(enemy.state)).c_str());
    SDL_RenderDebugText(renderer, 500.0f, 104.0f,
                        ("Atk buff: " +
                         std::to_string(static_cast<int>(std::round(enemy.atkbuffs * 100.0f))) +
                         "%").c_str());
    SDL_RenderDebugText(renderer, 360.0f, 122.0f,
                        ("Defense: " + std::to_string(enemy.def)).c_str());

    drawPanel(renderer, inventoryButton, 48, 72, 82);
    drawPanel(renderer, endTurnButton, 48, 72, 82);
    SDL_SetRenderDrawColor(renderer, 225, 238, 222, 255);
    SDL_RenderDebugText(renderer, 668.0f, 31.0f,
                        state.inventoryOpen ? "Close inventory" : "Inventory");
    SDL_RenderDebugText(renderer, 674.0f, 77.0f, "End turn");

    for (size_t index = 0; index < player.hand.size(); ++index) {
        const card& heldCard = player.hand[index];
        if (heldCard.name.empty()) continue;
        SDL_FRect bounds = cardBounds(index);
        const bool hovered = state.hoveredCard == static_cast<int>(index);
        if (hovered) bounds.y -= 12.0f;
        const bool affordable = player.stamina >= heldCard.cost;
        drawPanel(renderer, bounds, affordable ? 37 : 55, affordable ? 51 : 45, 58);
        if (hovered) {
            SDL_SetRenderDrawColor(renderer, 245, 220, 110, 255);
            SDL_RenderRect(renderer, &bounds);
        }
        SDL_SetRenderDrawColor(renderer, 225, 238, 222, 255);
        SDL_RenderDebugText(renderer, bounds.x + 10.0f, bounds.y + 20.0f,
                            heldCard.name.c_str());
        SDL_RenderDebugText(renderer, bounds.x + 10.0f, bounds.y + 54.0f,
                            ("Damage: " + std::to_string(heldCard.damage)).c_str());
        SDL_RenderDebugText(renderer, bounds.x + 10.0f, bounds.y + 76.0f,
                            ("Defense: " + std::to_string(heldCard.plusDef)).c_str());
        SDL_RenderDebugText(renderer, bounds.x + 10.0f, bounds.y + 98.0f,
                            ("Cost: " + std::to_string(heldCard.cost)).c_str());
        if (heldCard.effect == status::POISON) {
            SDL_RenderDebugText(renderer, bounds.x + 10.0f, bounds.y + 120.0f,
                                "Applies poison");
        }
    }

    if (state.inventoryOpen) {
        drawPanel(renderer, inventoryPanel, 27, 38, 48);
        SDL_SetRenderDrawColor(renderer, 225, 238, 222, 255);
        SDL_RenderDebugText(renderer, 440.0f, 132.0f, "INVENTORY - click an item to use");
        if (inventory.empty()) {
            SDL_RenderDebugText(renderer, 440.0f, 164.0f, "No items.");
        }
        for (size_t index = 0; index < inventory.size() && index < 8; ++index) {
            const float rowY = 160.0f + static_cast<float>(index) * 34.0f;
            SDL_RenderDebugText(renderer, 440.0f, rowY,
                                inventory[index].name.c_str());
            SDL_RenderDebugText(renderer, 440.0f, rowY + 12.0f,
                                inventory[index].description.c_str());
            SDL_RenderDebugText(renderer, 712.0f, rowY, "Use");
        }
    }

    if (state.finished) {
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 210);
        const SDL_FRect shade{0.0f, 0.0f, 800.0f, 600.0f};
        SDL_RenderFillRect(renderer, &shade);
        drawPanel(renderer, {24.0f, 112.0f, 752.0f, 430.0f}, 27, 38, 48);
        SDL_SetRenderDrawColor(renderer, 225, 238, 222, 255);
        if (player.health <= 0) {
            SDL_RenderDebugText(renderer, 350.0f, 200.0f, "GAME OVER");
            SDL_RenderDebugText(renderer, 300.0f, 250.0f,
                                "You ran out of health.");
            drawPanel(renderer, restartButton, 48, 72, 82);
            SDL_RenderDebugText(renderer, 372.0f, 469.0f, "Restart");
            return;
        }

        SDL_RenderDebugText(renderer, 330.0f, 140.0f,
                            "Victory!");
        SDL_RenderDebugText(renderer, 235.0f, 180.0f,
                            state.rewardComplete
                                ? "Reward collected. You may move on."
                                : state.rewardClaimed
                                ? "Card added to your pool. Continue when ready."
                                : "Choose one enemy card to add to your pool");

        for (size_t index = 0; index < state.rewardCards.size(); ++index) {
            const card& reward = state.rewardCards[index];
            SDL_FRect bounds = rewardCardBounds(index);
            const bool hovered = state.hoveredReward == static_cast<int>(index);
            if (hovered) bounds.y -= 12.0f;
            drawPanel(renderer, bounds, 37, 51, 58);
            if (hovered) {
                SDL_SetRenderDrawColor(renderer, 245, 220, 110, 255);
                SDL_RenderRect(renderer, &bounds);
            }
            SDL_SetRenderDrawColor(renderer, 225, 238, 222, 255);
            SDL_RenderDebugText(renderer, bounds.x + 10.0f, bounds.y + 24.0f,
                                reward.name.c_str());
            SDL_RenderDebugText(renderer, bounds.x + 10.0f, bounds.y + 58.0f,
                                ("Damage: " + std::to_string(reward.damage)).c_str());
            SDL_RenderDebugText(renderer, bounds.x + 10.0f, bounds.y + 82.0f,
                                ("Defense: " + std::to_string(reward.plusDef)).c_str());
            SDL_RenderDebugText(renderer, bounds.x + 10.0f, bounds.y + 106.0f,
                                ("Cost: " + std::to_string(reward.cost)).c_str());
        }

        if (state.rewardCards.empty()) {
            SDL_RenderDebugText(renderer, 300.0f, 260.0f, "The enemy dropped no cards.");
            drawPanel(renderer, continueButton, 48, 72, 82);
            SDL_SetRenderDrawColor(renderer, 225, 238, 222, 255);
            SDL_RenderDebugText(renderer, 365.0f, 469.0f, "Continue");
        } else if (state.rewardClaimed) {
            drawPanel(renderer, continueButton, 48, 72, 82);
            SDL_SetRenderDrawColor(renderer, 225, 238, 222, 255);
            SDL_RenderDebugText(renderer, 365.0f, 469.0f, "Continue");
        }
        return;
    }
    if (!state.message.empty()) {
        SDL_SetRenderDrawColor(renderer, 225, 238, 222, 255);
        SDL_RenderDebugText(renderer, 280.0f, 575.0f, state.message.c_str());
    }
}

inline bool handleEvent(const SDL_Event& event, actor& player, actor& enemy,
                        std::vector<item>& inventory, State& state) {
    start(player, enemy, state);
    if (event.type == SDL_EVENT_MOUSE_MOTION) {
        state.hoveredCard = -1;
        state.hoveredReward = -1;
        if (state.finished) {
            if (!state.rewardClaimed) {
                for (size_t index = 0; index < state.rewardCards.size(); ++index) {
                    if (contains(rewardCardBounds(index), event.motion.x, event.motion.y)) {
                        state.hoveredReward = static_cast<int>(index);
                        break;
                    }
                }
            }
        } else {
            for (size_t index = 0; index < player.hand.size(); ++index) {
                if (!player.hand[index].name.empty() &&
                    contains(cardBounds(index), event.motion.x, event.motion.y)) {
                    state.hoveredCard = static_cast<int>(index);
                    break;
                }
            }
        }
        return true;
    }

    if (state.finished && player.health <= 0 &&
        event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat &&
        (event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER ||
         event.key.key == SDLK_SPACE)) {
        state.restartRequested = true;
        return true;
    }

    if (event.type != SDL_EVENT_MOUSE_BUTTON_DOWN ||
        event.button.button != SDL_BUTTON_LEFT) {
        return false;
    }

    const float x = event.button.x;
    const float y = event.button.y;
    if (state.finished) {
        if (player.health <= 0) {
            if (contains(restartButton, x, y)) {
                state.restartRequested = true;
                return true;
            }
            return false;
        }

        if (state.rewardComplete) return false;

        if (!state.rewardClaimed) {
            for (size_t index = 0; index < state.rewardCards.size(); ++index) {
                if (!contains(rewardCardBounds(index), x, y)) continue;
                player.pool.push_back(state.rewardCards[index]);
                state.rewardClaimed = true;
                state.message = "Added " + state.rewardCards[index].name +
                                " to your pool";
                return true;
            }
        }
        if ((state.rewardClaimed || state.rewardCards.empty()) &&
            contains(continueButton, x, y)) {
            state.rewardComplete = true;
            return true;
        }
        return false;
    }

    if (contains(inventoryButton, x, y)) {
        state.inventoryOpen = !state.inventoryOpen;
        return true;
    }

    if (state.inventoryOpen && contains(inventoryPanel, x, y)) {
        const int index = y >= 160.0f ? static_cast<int>((y - 160.0f) / 34.0f) : -1;
        if (index >= 0 && index < static_cast<int>(inventory.size()) && index < 8 &&
            x >= 700.0f) {
            item& selectedItem = inventory[static_cast<size_t>(index)];
            bool used = false;
            const int restoredHealth =
                std::min(selectedItem.healthRestore,
                         PLAYER_MAX_HEALTH - player.health);
            const int restoredStamina =
                std::min(selectedItem.staminaRestore,
                         PLAYER_MAX_STAMINA - player.stamina);
            if (restoredHealth > 0) {
                player.health += restoredHealth;
                used = true;
            }
            if (restoredStamina > 0) {
                player.stamina += restoredStamina;
                used = true;
            }
            if (selectedItem.curesStatus && player.state != status::NONE) {
                player.state = status::NONE;
                used = true;
            }
            if (used) {
                state.message = selectedItem.name + " used";
                inventory.erase(inventory.begin() + index);
            } else {
                state.message = "That item has no effect right now";
            }
        }
        return true;
    }

    if (contains(endTurnButton, x, y)) {
        if (!enemy.hand.empty()) {
            const size_t attackIndex = static_cast<size_t>(rand()) % enemy.hand.size();
            const std::string actionName = enemy.hand[attackIndex].name;
            const int healthBeforeAttack = player.health;
            playCard(enemy, player, enemy.hand[attackIndex]);
            const int damageTaken = std::max(0, healthBeforeAttack - player.health);
            state.message = enemy.name + " used " + actionName;
            if (damageTaken > 0) {
                state.message += " and dealt " + std::to_string(damageTaken) + " damage";
            }
        } else {
            state.message = enemy.name + " had no cards to play";
        }
        player.stamina = PLAYER_MAX_STAMINA;
        if (player.health <= 0 || enemy.health <= 0) {
            finish(player, enemy, state);
        }
        return true;
    }

    for (size_t index = 0; index < player.hand.size(); ++index) {
        if (!contains(cardBounds(index), x, y)) continue;
        card& selectedCard = player.hand[index];
        if (selectedCard.name.empty()) continue;
        if (player.stamina < selectedCard.cost) {
            state.message = "Not enough stamina";
            return true;
        }
        player.stamina -= selectedCard.cost;
        playCardFromHand(player, enemy, index);
        if (player.health <= 0 || enemy.health <= 0) {
            finish(player, enemy, state);
        }
        return true;
    }
    return false;
}

} // namespace battle_ui
