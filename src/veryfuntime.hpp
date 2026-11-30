#include <iostream>
#include <vector>
#include <string>

struct DialogueLine {
    std::string speaker;
    std::string text;
};

const std::vector<DialogueLine> discordMod = {
        {"Discord Mod", "This place sucks"},
        {"Me", "Tell me about it"},
        {"Discord Mod", "I had to leave my kitten alone in the vc today, a true modern american tragedy"},
        {"Me", "sure man...."},
        {"Discord Mod", "The only way you can cheer me up is by fighting me in a very creative and well thought out deck fight"},
        {"Me", "I genuinley have no clue who you are"},
        {"Discord Mod", "I knew a snot nosed kid like you would get all cocky... ALRIGHT LET'S DO THIS"},
        {"Me", "what"}
};

const std::vector<DialogueLine> drunkInteraction = {
        {"Drunk NPC", "I cant beleive they're making me do this crap again?"},
        {"Me", "Do what?"},
        {"Drunk NPC", "This dumb driving test"},
        {"Drunk NPC", "You crash into a pole at 40 MPH ONCE and all the sudden I can't drive?"},
        {"Me", "Yeah sure man, whatever you say"},
        {"Drunk NPC", "Whats that? You want my spot in line?"},
        {"Me", "I litterally didn't say anything"},
        {"Drunk NPC", "Heh- I knew a kid liek you was up for a challenge"},
        {"Drunk NPC", "Beat me and you can take my spot in line"},
};

const std::vector<DialogueLine> kidInteraction = {
        {"Me", "what are you doing here? arent you supposed to be in school?"},
        {"Kid", "No, my mommy said i could come take my drivers test today"},
        {"Me", "How old are you"},
        {"Kid", "15 and a half"},
        {"Me", "wow i really am a failure"},
        {"Kid", "Wanna play cards with me?"},
        {"Me", "Sure kid"},
};

const std::vector<DialogueLine> brianGriffin = {
        {"Guy that really likes his prius", "hi I drive a prius"},
        {"Me", "I really don't care"},
        {"Guy that really likes his prius", "would you care if I told you it was the same car that Brian Griffin drove in Family Guy?"},
        {"Me", "Alright,  im listening"},
        {"Guy that really likes his prius", "I mean, thats kinda it"},
        {"Me", "oh.... alright"},
        {"Me", "(how the hell did I end up being the awkward one)"},
        {"Me", "I hate you, let's card battle"},
};

const std::vector<DialogueLine> whitegirl = {
        {"StarDough Girl", "Ugh, I'm only here because my stupid dad won't drive me to school in the G Wagon anymore"},
        {"StarDough Girl", "He's forcing me to learn how to drive in a Lexus"},
        {"StarDough Girl", "Can you believe that?"},
        {"Me", "No I really can't"},
        {"StarDough Girl", "I know right"},
        {"StarDough Girl", "Your getting annoying, get lost"},
        {"Me", "ok rude"},
};

const std::vector<DialogueLine> houseDepartureGuidance = {
        {"Me", "You must go up to find the DMV, because that is the way it has always been, and that is the way it will always be."},
};

const std::vector<DialogueLine> testCenterGuidance = {
        {"Me", "Okay, now I have to go up and right to find the path to the Test-taking Center. This is going to be a long walk."},
};

const std::vector<DialogueLine> postPrologueControlsGuidance = {
        {"Me", "Move with WASD or the arrow keys. Hold Shift to sprint, and press E to interact."},
        {"Me", "Press Tab for Inventory or Esc for Pause. Press C, or choose Build Deck, to select up to four battle cards."},
        {"Me", "In battle, arrows select cards, Enter plays, E ends your turn, and I opens items. Menus also support the mouse."},
};

const std::vector<DialogueLine> receptionistQueueGuidance = {
        {"Receptionist", "Please finish with the people in line, then come back and see me."},
};

const std::vector<DialogueLine> receptionistWrittenTestGuidance = {
        {"Receptionist", "Head to the yellow building at the end of the trail to take your written test."},
};

const std::vector<DialogueLine> writtenExamPassedGuidance = {
        {"DMV Examiner", "You passed your written exam! Go outside through the door on the right to take your driving exam."},
};

const std::vector<DialogueLine> drivingInstructorGuidance = {
        {"Driving Instructor", "Drive to the other side of the ramp and park by the red-flower bushes."},
        {"Driving Instructor", "Use WASD or the arrow keys to steer. Hold Shift to sprint, and press E to exit the car."},
};

const std::vector<DialogueLine> drivingExamNotComplete = {
        {"Driving Examiner", "Drive to the bottom of the ramp first, then come back to me for your results."},
};

const std::vector<DialogueLine> drivingExamPassedDialogue = {
        {"Driving Examiner", "Congratulations! You passed your driving exam."},
        {"Driving Examiner", "Here is your driver's license. Drive safely!"},
};

const std::vector<DialogueLine> drivingExamLicenseReminder = {
        {"Driving Examiner", "You're all set. Keep your driver's license with you and drive safely!"},
};