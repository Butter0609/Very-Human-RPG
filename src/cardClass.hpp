#include <vector>
#include <cmath>
#include <string>
#include <set>
#include <algorithm>
#include <cstdlib> 
#include <ctime>   
using namespace std;

const int MAX_HAND_SIZE = 5;

enum class status{
    NONE,
    POISON,
};

struct card{
    string name{};
    int damage{};
    int plusDef{};
    status effect = status::NONE;
    float atkBuff = 1;

};

struct actor {
    string name{};
    vector<card> hand{};
    int health = 10;
    float atkbuffs = 1;
    int def{};
    status status = status::NONE;
    bool player = false;
    vector<card> pool{};
};

void playerDeath(actor player){

}

void enemyDeath(actor enemy){

}

void playerDrawCards(actor &player, int amount = 1){
    if(player.pool.size() > 0){
        for(int i = 0; i < amount; i++){
            int randNum = rand() % (player.pool.size() - 1);
            player.hand.at(i) = player.pool.at(randNum);
            swap(player.pool.at(randNum),player.pool.at(player.pool.size() - 1));
            if(player.pool.size() != 0) player.pool.pop_back();
            else break;
        }
    }
}

//Card should be entered as user.hand.at('n')
void playCard(actor &user, actor &opponent,card &c){
    opponent.health -= clamp(((int)round(c.damage * user.atkbuffs) - opponent.def),0,100);
    opponent.def -= (int)round(c.damage * user.atkbuffs);
    opponent.status = c.effect;
    user.atkbuffs *= c.atkBuff;
    if (opponent.def < 0) opponent.def = 0;
    user.def += c.plusDef;
    if(user.status == status::POISON){
        user.health--;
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
        swap(c,user.hand.at((MAX_HAND_SIZE - 1)));
        user.hand.pop_back();
        playerDrawCards(user,1);
    }

}

//Non-random attacks aren't implemented. Don't set random to false
void enemyAttack(actor &enemy,actor &player,bool random = true){
    if(random){
        int randNum = rand() % (enemy.hand.size() - 1);
        playCard(enemy,player,enemy.hand.at(randNum));
    }
}

//Enemies have no need for a pool as they don't discard cards after use
actor firstEnemy{"man",{attack,attack,defend,defend},5,1,0,status::NONE,false,{}};


card poison{"poison",0,0,status::POISON};
card attack{"attack",1,0};
card buffAttack{"buff",0,0,status::NONE,1.5};
card defend{"defend",0,2};

int main2() {
    string name = "Man";
    vector<card> pool = {poison,poison,attack,attack,attack,attack,attack,defend,defend,defend, buffAttack};
    vector<card> hand{MAX_HAND_SIZE};
    actor player = {name,hand,10,1,0,status::NONE,true,pool};
    return 0;
}