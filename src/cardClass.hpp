#pragma once

#include <iostream>
#include <vector>
#include <cmath>
#include <string>
#include <set>
#include <algorithm>
#include <cstdlib> 
#include <ctime>   
using namespace std;

const int PLAYER_MAX_HAND_SIZE = 4;
const int PLAYER_MAX_HEALTH = 10;
const int PLAYER_MAX_STAMINA = 3;

enum class status{
    NONE,
    POISON,
    REGENERATION,
    CLEAR,
};

struct card{
    string name{};
    int damage{};
    int plusDef{};
    status effect = status::NONE;
    float atkBuff = 1;
    int cost = 1;
    string description{};
};

struct item{
    string name{};
    int healthRestore{};
    int staminaRestore{};
    bool curesStatus{};
    string description{};
};

struct actor {
    string name{};
    vector<card> hand{};
    int health = 10;
    float atkbuffs = 1;
    int def{};
    status state = status::NONE;
    bool player = false;
    vector<card> pool{};
    int stamina = PLAYER_MAX_STAMINA;
};

void playerDeath(actor player){

}

void enemyDeath(actor enemy){

}

void playerDrawCards(actor &player, int amount = 1){
    if(player.pool.size() > 0){
        for(int i = 0; i < amount; i++){
            int randNum = rand() % (player.pool.size());
            player.hand.at(i) = player.pool.at(randNum);
            swap(player.pool.at(randNum),player.pool.at(player.pool.size() - 1));
            if(player.pool.size() != 0) player.pool.pop_back();
            else break;
        }
    } else if(player.hand.size() <= 0){
        playerDeath(player);
    }
}

//Card should be entered as user.hand.at('n')
void playCard(actor &user, actor &opponent,card &c){
    opponent.health -= clamp(((int)round(c.damage * user.atkbuffs) - opponent.def),0,100);
    opponent.def -= (int)round(c.damage * user.atkbuffs);
    switch (c.effect) {
        case status::POISON:
            opponent.state = status::POISON;
            break;
        case status::CLEAR:
            user.state = status::NONE;
            break;
        case status::REGENERATION:
            user.state = status::REGENERATION;
            break;
        case status::NONE:
            break;
    }
    user.atkbuffs *= c.atkBuff;
    if (opponent.def < 0) opponent.def = 0;
    user.def += c.plusDef;
    if(user.state == status::POISON){
        user.health--;
    } else if(user.state == status::REGENERATION && user.player){
        if(user.health < PLAYER_MAX_HEALTH){
            user.health++;
        }
    }
    if(user.player && user.health <= 0){
        playerDeath(user);
    } else if(opponent.player && opponent.health <= 0){
        playerDeath(opponent);
    } else if(!user.player && user.health <= 0){
        enemyDeath(user);
    } else if(!opponent.player && opponent.health <= 0){
        enemyDeath(opponent);
    }
    if(user.player){
        swap(c,user.hand.at((PLAYER_MAX_HAND_SIZE - 1)));
        user.hand.pop_back();
        playerDrawCards(user,1);
    }

}

//Non-random attacks aren't implemented. Don't set random to false
void enemyAttack(actor &enemy,actor &player,bool random = true){
    if(random){
        int randNum = rand() % (enemy.hand.size());
        playCard(enemy,player,enemy.hand.at(randNum));
    }
}


card poison{"Toxic Jab",0,0,status::POISON,1,1,"Leaves poison"};
card attack{"Quick Jab",1,0,status::NONE,1,1,"Fast, direct hit"};
card buffAttack{"Pep Talk",0,0,status::NONE,1.5,1,"Hits harder next"};
card defend{"Brace",0,2,status::NONE,1,1,"Block incoming harm"};
card clear{"Clear Head",0,1,status::CLEAR,1,0,"Shake off poison"};
card regen{"Second Wind",0,1,status::REGENERATION,1,1,"Restores health"};

//Lines 117 - 131 save for line 126 are AI generated
card venomStrike{"Venom Strike",1,0,status::POISON,1,1,"Poisons foe"};
card strongAttack{"Heavy Hit",2,0,status::NONE,1,1,"A stronger punch"};
card heavyAttack{"Risky Smash",4,0,status::POISON,1,2,"Big, costly hit"};
card fortifiedStrike{"Counterpunch",3,2,status::NONE,1,1,"Hit and brace"};
card empower{"Gather Strength",0,0,status::NONE,1,1,"Raise attack"};
card fortify{"Iron Guard",0,5,status::NONE,1,1,"Heavy defense"};
card bossBuff{"Battle Frenzy",0,0,status::NONE,2.5,3,"Power surges"};

//Enemies have no need for a pool as they don't discard cards after use
actor firstEnemy{"Discord Mod",{attack,attack,defend,defend},5,1,0,status::NONE,false,{}};
actor thug{"White Girl",{strongAttack,strongAttack,defend,defend,venomStrike},8,1,0,status::NONE,false,{}};
actor guard{"Prius Guy",{strongAttack,fortify,defend,defend,fortifiedStrike},12,1,2,status::NONE,false,{}};
actor berserker{"Kid",{heavyAttack,heavyAttack,empower,strongAttack,defend},14,1,0,status::NONE,false,{}};
actor finalBoss{"Drunk Man",{heavyAttack,heavyAttack,fortifiedStrike,bossBuff,fortify},20,1,3,status::NONE,false,{}};
vector<actor> enemies{firstEnemy,thug,guard,berserker,finalBoss};

int main2() {
    string name = "Man";
    vector<card> pool = {poison,poison,attack,attack,attack,attack,attack,attack,regen,defend,defend,defend,buffAttack,buffAttack,buffAttack,clear,clear};
    vector<card> hand{PLAYER_MAX_HAND_SIZE};
    actor player = {name,hand,PLAYER_MAX_HEALTH,1,0,status::NONE,true,pool};
    return 0;
}