# Very-Human-RPG
Owen Kolbert: Character and card code
Benjamin Rutledge: Sprites and Image rendering
Ethan Molina: Text, Colors, extra credit

Game Criteria:
1. Player can move around on a world map and go through certain doors to enter buildings
2. There are 5 combat encounters in the game that use a card system similar to Slay the Spire. The game ends with a quiz that the player must pass to win.
3. Colors are in the game, but our game has a sprite and pixel based display, so colors aren't done with the colors library
4. The combat is decently complex and requires thought to win each battle. The game also offers non combative puzzles such as a written test and drivers test.
5. There is over 40 lines of dialogue between the intro and the dialogue between the player and NPCs

Extra Credit: 
1. Our code implements colors but is not using colors library
2. https://www.youtube.com/watch?v=aprh2icEDjE
3. The player has an inventory that can be interacted with to restore health or stamina. The items get removed after use.


Computer Science Basics:
1. Vectors are used to store groups of cards in both the pool of possible cards and the decks for the player and enemies. "cardClass.hpp"
2. Algebra is used to calculate how damage should be done when the target has defence that negates some damage. "cardClass.hpp"
3. The sprites are outputted to the screen and the player uses inputs to move the character "main.cpp"
4. Branches are used to check if the player is playing the card or an enemy is. "cardClass.hpp"
5. Loops are used to initially add cards from the pool and move them into the player's deck. "cardClass.hpp"
6. Functions are used for most repeated actions, like playing cards and drawing cards to the deck. "cardClass.hpp"

Structs are used for both constructing cards and actors (players and enemies). Players and enemies are similar enough that it makes more sense to make them the same struct. "cardClass.hpp"
Cards have a name, integer damage value, integer plus defence value, and a status effect that uses and enum class 'status.' "cardClass.hpp"
Actors have a name, a vector of cards as their hand, integer health that defaults to 10, a float for attack buffs, an integer for defence, a status that uses the same status enum as the cards, and a bool that is true if the actor is the player. "cardClass.hpp"



 
