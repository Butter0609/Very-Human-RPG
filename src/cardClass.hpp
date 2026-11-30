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

const int PLAYER_MAX_HAND_SIZE = 5;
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
};

struct item{
    string name{};
    int healthRestore{};
    int staminaRestore{};
    bool curesStatus{};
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

void battle(actor &player, actor &enemy){
    vector<card> poolCopy = player.pool;
    playerDrawCards(player,PLAYER_MAX_HAND_SIZE);
    int cardPosition{};
    // Replace this with however you what to collect inputs during battles
    while(cardPosition > 0 && cardPosition <= PLAYER_MAX_HAND_SIZE ){
        cin >> cardPosition;
    }
    if(cardPosition){}

}


card poison{"poison",0,0,status::POISON};
card attack{"attack",1,0};
card buffAttack{"buff",0,0,status::NONE,1.5};
card defend{"defend",0,2};
card clear{"purify",0,1,status::CLEAR,1,0};
card regen{"regenerate",0,1,status::REGENERATION};

//Lines 117 - 131 save for line 126 are AI generated
card venomStrike{"venom strike",1,0,status::POISON};
card strongAttack{"strong attack",2,0};
card heavyAttack{"heavy attack",4,0,status::POISON,1,2};
card fortifiedStrike{"fortified strike",3,2};
card empower{"empower",0,0,status::NONE};
card fortify{"fortify",0,5};
card bossBuff{"battle frenzy",0,0,status::NONE,2.5,3};

//Enemies have no need for a pool as they don't discard cards after use
actor firstEnemy{"man",{attack,attack,defend,defend},5,1,0,status::NONE,false,{}};
actor thug{"thug",{strongAttack,strongAttack,defend,defend,venomStrike},8,1,0,status::NONE,false,{}};
actor guard{"guard",{strongAttack,fortify,defend,defend,fortifiedStrike},12,1,2,status::NONE,false,{}};
actor berserker{"berserker",{heavyAttack,heavyAttack,empower,strongAttack,defend},14,1,0,status::NONE,false,{}};
actor poisonMage{"poison mage",{venomStrike,venomStrike,bossBuff,defend,defend},10,1,0,status::NONE,false,{}};
actor finalBoss{"final boss",{heavyAttack,heavyAttack,fortifiedStrike,bossBuff,fortify},20,1,3,status::NONE,false,{}};

int main2() {
    string name = "Man";
    vector<card> pool = {poison,poison,attack,attack,attack,attack,attack,defend,defend,defend, buffAttack};
    vector<card> hand{PLAYER_MAX_HAND_SIZE};
    actor player = {name,hand,PLAYER_MAX_HEALTH,1,0,status::NONE,true,pool};
    return 0;
}