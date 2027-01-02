#include "engine/crew/Crew.hpp"

#include "engine/items/Lookout.hpp"

#include <algorithm>
#include <initializer_list>

// What the hired hands say, each in their own way. Where a character has nothing of their own to
// say about something, they say what anybody would.
namespace ocean {

namespace {

using Lines = std::vector<const char*>;
using T = CrewTopic;

Lines anybody(T topic, uint8_t about) {
    switch (topic) {
    case T::Hired: return {"Reporting for duty!"};
    case T::Task:
        switch (static_cast<CrewTask>(about)) {
        case CrewTask::Navigate: return {"Aye, I'll take the helm."};
        case CrewTask::Sails: return {"Aye, to the ropes!"};
        case CrewTask::Galley: return {"Aye. Fish it is."};
        case CrewTask::Lookout: return {"Aye, up I go."};
        case CrewTask::Carpenter: return {"Aye, hammer and nails."};
        case CrewTask::Gunner: return {"Aye, to the guns!"};
        case CrewTask::Shore: return {"Aye, I'm coming with you."};
        case CrewTask::Mate: return {"Aye, leave the cargo to me."};
        default: return {"Time off? Thank you, captain!"};
        }
    case T::Idle: return {"Fair wind today."};
    case T::Hungry: return {"Is there anything to eat?"};
    case T::Meal: return {"That was good."};
    case T::NoFood: return {"There's no food left, captain."};
    case T::Storm: return {"Hold on to something!"};
    case T::Sight:
        switch (static_cast<SightKind>(about)) {
        case SightKind::Land: return {"Land ho!"};
        case SightKind::Ship: return {"Sail ho!"};
        case SightKind::Storm: return {"Storm ahead!"};
        case SightKind::Fog: return {"Fog bank ahead!"};
        case SightKind::Whales: return {"Whales! There she blows!"};
        case SightKind::Wreck: return {"There's a wreck down there!"};
        default: return {"Look, over there!"};
        }
    case T::Mischief:
        switch (static_cast<Mischief>(about)) {
        case Mischief::Nap: return {"Zzz..."};
        case Mischief::Bell: return {"Ding ding! Ha ha!"};
        case Mischief::Raid: return {"Nobody will miss one fish..."};
        default: return {"Sea monster! Sea monster! ...Only joking."};
        }
    case T::Scolded: return {"Sorry, captain."};
    case T::PlankPlea: return {"The plank? You can't be serious!"};
    case T::LastWords: return {"Goodbye, cruel ship!"};
    case T::NoMark: return {"Where to, captain? Put a mark on the chart."};
    case T::SettingOff: return {"Off we go!"};
    case T::Arrived: return {"Here we are, captain."};
    case T::HelmTaken: return {"She's all yours, captain."};
    case T::Caught: return {"Got one!"};
    case T::FoodReady: return {"Food's ready!"};
    case T::Greeting: return {"Captain."};
    case T::Shocked: return {"I'll be good, I promise!"};
    case T::Learned: return {"I'm getting the hang of this!", "Did you see that? Better every day!"};
    case T::Chat: return {"And then the crab winked at me!", "Do you know the one about the parrot?", "What will you do with your gold?"};
    case T::Quarrel: return {"That was my spoon!", "You always do that!", "Say that again!"};
    case T::Leak: return {"She's leaking! All hands!", "Water! There's water coming in!"};
    case T::Tired: return {"I can't keep my eyes open. Good night, captain.", "*yawn* I'm off to bed.", "Not another step. I need some sleep."};
    case T::Starving: return {"No food, no work. I'll be in my bunk.", "I'm too hungry to lift a finger, captain.", "Call me when there's something to eat."};
    case T::Docked: return {"Made fast, captain. Mind the gap.", "Alongside and all lines fast!", "Here's your pier, captain."};
    case T::Sails:
        if (about == 0) return {"Aye, all sails in!", "Furling everything, captain!"};
        if (about >= kSailSteps) return {"Aye, all the canvas she's got!", "Full sail it is, captain!"};
        if (about == 1) return {"Aye, just a scrap of sail."};
        return {about == 2 ? "Half sail, aye!" : "Aye, nearly all of it, captain."};
    case T::NoWay: return {"There's no way through to that mark for us, captain."};
    case T::PierTooSmall: return {"That pier is too small for a ship like her. We'll anchor here, captain."};
    case T::HarbourFull: return {"There's no free berth for us. We'll anchor off the harbour."};
    case T::Dinner: return {"Dinner's ready! Everybody to the table!", "Come and get it!", "Dinner time!"};
    case T::Plate: return {"Kept me a plate? You're a treasure.", "Dinner at the wheel. My favourite."};
    case T::Mended: return {"Tight as a drum again."};
    case T::Fire: return {"FIRE!"};
    case T::Ashore: return {"Solid ground!"};
    case T::Heave: return {"Heave ho!"};
    case T::Song: return {"~ Haul away, you rolling waves ~", "~ And we'll all be home by morning ~", "~ Oh, the wind she blows and away we go ~", "~ One more knot, my hearties, one more! ~"};
    case T::Wish:
        switch (static_cast<CrewWish::Kind>(about)) {
        case CrewWish::Kind::Islands: return {"There's a kind of island I'd love to see. It's on the board."};
        case CrewWish::Kind::Village: return {"My family lives not far from here, captain...", "I'd love to see my sister's village again."};
        case CrewWish::Kind::Whales: return {"I've never seen a whale. Not one!"};
        default: return {"Just once I'd like to dig up a treasure."};
        }
    case T::WishDone: return {"You remembered! Thank you, captain! This is for you."};
    case T::Praised: return {"Thank you, captain!"};
    case T::Unpaid: return {"When do we see our share of the gold?", "Heavy, that chest of yours, captain. Ours is light."};
    case T::Paid: return {"Gold! Long live the captain!"};
    case T::Mutiny: return {"Enough! We're taking the ship!", "Pay us, or treat us better!", "Not until you've heard us out!"};
    case T::Peace: return {"All right. She's yours again, captain."};
    case T::Sorry: return {"Captain! I'm sorry! Take me back?", "I've learned my lesson, honest!"};
    case T::Angry: return {"You! You threw me in the sea!", "I'll come back. But it'll cost you."};
    case T::Count: break;
    }
    return {"..."};
}

Lines sunny(T topic, uint8_t about) {
    switch (topic) {
    case T::Hired: return {"Oh, she's lovely! Where do I hang my hat?", "Best day of my life. Again!"};
    case T::Task: return static_cast<CrewTask>(about) == CrewTask::Relax ? Lines{"A break? You're too kind!"} : Lines{"With pleasure!", "Ooh, my favourite!"};
    case T::Idle: return {"Tra la la, the sea is blue...", "Isn't that a beautiful cloud?", "I like it here. I like you all!", "Smell that air!"};
    case T::Hungry: return {"My tummy is singing too!"};
    case T::Meal: return {"Delicious! My compliments to the cook!"};
    case T::NoFood: return {"No fish left. Never mind, tomorrow there'll be two!"};
    case T::Storm: return {"What a splendid storm! Hold on!"};
    case T::Scolded: return {"You're right, captain, I'm sorry!"};
    case T::PlankPlea: return {"Me? Well... it is a nice day for a swim."};
    case T::LastWords: return {"No hard feelings! Wheee!"};
    case T::SettingOff: return {"Off we go! I love this part!"};
    case T::Arrived: return {"Here we are! And what a pretty place!"};
    case T::FoodReady: return {"Dinner! Made with love!"};
    case T::Greeting: return {"Good day, captain! Isn't it just?"};
    case T::Chat: return {"You have such nice boots!", "Tell me about your mother. Is she well?", "Let's be friends forever!"};
    case T::Song: return {"~ Tra la la, the dolphins dance ~", "~ Blue above and blue below ~"};
    case T::Praised: return {"Oh, captain! You'll make me cry!"};
    case T::Sorry: return {"Yoo-hoo! I made a sandcastle! May I come home?"};
    default: return anybody(topic, about);
    }
}

Lines grump(T topic, uint8_t about) {
    switch (topic) {
    case T::Hired: return {"Hmph. I've seen better ships.", "Is it always this damp?"};
    case T::Task: return static_cast<CrewTask>(about) == CrewTask::Relax ? Lines{"Finally. My back is killing me."} : Lines{"Oh, wonderful. Me again.", "Fine. Somebody has to do it properly."};
    case T::Idle: return {"Gulls. I hate gulls.", "It's going to rain.", "Who coiled this rope? Disgraceful.", "In my day decks were clean."};
    case T::Hungry: return {"Starving. Not that anybody asks."};
    case T::Meal: return {"Too salty. ...Is there more?"};
    case T::NoFood: return {"No food. Of course there's no food."};
    case T::Storm: return {"Told you it would rain."};
    case T::Sight: return about == static_cast<uint8_t>(SightKind::Land) ? Lines{"Land. Don't all cheer at once."} : anybody(topic, about);
    case T::Scolded: return {"Yes, yes. I heard you the first time."};
    case T::PlankPlea: return {"After everything I've done for this tub!"};
    case T::LastWords: return {"The water's better company anyway!"};
    case T::NoMark: return {"I can't steer to nowhere. Mark the chart."};
    case T::SettingOff: return {"Going. Against my better judgement."};
    case T::Arrived: return {"We're here. You're welcome."};
    case T::HelmTaken: return {"Mind the rocks. I won't say it twice."};
    case T::Caught: return {"Hah. Even the fish look miserable."};
    case T::FoodReady: return {"It's hot. Eat it or don't."};
    case T::Greeting: return {"What is it now?"};
    case T::Chat: return {"You're less annoying than most.", "They don't make barrels like they used to."};
    case T::Quarrel: return {"Must you sparkle like that?", "I've seen barnacles work harder.", "Hmph. HMPH."};
    case T::Song: return {"~ Hum. Hmm. Hum. ~"};
    case T::Praised: return {"Hmph. ...Thank you."};
    case T::Unpaid: return {"Working for nothing. Again."};
    case T::Paid: return {"About time."};
    case T::Angry: return {"Sand in my boots, crabs in my hat. YOUR doing."};
    case T::Learned: return {"I was already the best. Now I'm better."};
    default: return anybody(topic, about);
    }
}

Lines dreamer(T topic, uint8_t about) {
    switch (topic) {
    case T::Hired: return {"I dreamt of this ship... or one like it.", "Do the stars look different from here?"};
    case T::Task: return static_cast<CrewTask>(about) == CrewTask::Relax ? Lines{"Then I'll go and look at the water..."} : Lines{"Hm? Oh. Yes. Of course.", "...sorry, what was the first part?"};
    case T::Idle: return {"That cloud is a rabbit. And that one a teapot.", "Where do waves go when they're done?", "If I were a fish, I'd be a slow one.", "The horizon never gets any closer..."};
    case T::Hungry: return {"Did I eat today? I don't think I did."};
    case T::Meal: return {"It tasted of summer."};
    case T::Storm: return {"The sky is so angry. I wonder why."};
    case T::Sight:
        switch (static_cast<SightKind>(about)) {
        case SightKind::Land: return {"An island! Like a sleeping giant..."};
        case SightKind::Whales: return {"Whales! Oh, they're singing!"};
        default: return anybody(topic, about);
        }
    case T::Mischief: return static_cast<Mischief>(about) == Mischief::Nap ? Lines{"...flying... I'm flying... zzz..."} : anybody(topic, about);
    case T::Scolded: return {"Oh! I was somewhere else entirely."};
    case T::PlankPlea: return {"Is this... still the dream?"};
    case T::LastWords: return {"The sea looks so soft from up here..."};
    case T::NoMark: return {"We could go anywhere... where shall we go?"};
    case T::SettingOff: return {"Over the edge of the world!"};
    case T::Arrived: return {"We've arrived. Unless we're still leaving."};
    case T::HelmTaken: return {"Oh, good. I'd stopped looking."};
    case T::Greeting: return {"Captain, have you ever really looked at foam?"};
    case T::Chat: return {"Do fish know that they're wet?", "I named every star last night. That one's Gerald."};
    case T::Song: return {"~ Moon on the water, sail in the sky ~"};
    case T::Praised: return {"That was a lovely thing to say. Or did I dream it?"};
    case T::Sorry: return {"The sea carried me here. It was quite gentle about it."};
    default: return anybody(topic, about);
    }
}

Lines rascal(T topic, uint8_t about) {
    switch (topic) {
    case T::Hired: return {"Nice ship! Which bit of it is loose?", "You won't regret it. Probably!"};
    case T::Task: return static_cast<CrewTask>(about) == CrewTask::Relax ? Lines{"Free? Heh heh heh."} : Lines{"Race you there!", "On it! What's the worst that could happen?"};
    case T::Idle: return {"What happens if I pull this?", "Bet you I can spit further than you.", "I wasn't doing anything!", "Is that bell very loud?"};
    case T::Hungry: return {"Share your lunch, or else!"};
    case T::Meal: return {"I had two. Don't tell!"};
    case T::Storm: return {"Wahey! Faster!"};
    case T::Mischief:
        switch (static_cast<Mischief>(about)) {
        case Mischief::Nap: return {"I'm guarding this bunk. Zzz."};
        case Mischief::Bell: return {"DING DING DING! Everybody up! Hee hee!"};
        case Mischief::Raid: return {"Finders keepers!"};
        default: return {"KRAKEN! Behind you! ...Ha! Your face!"};
        }
    case T::Scolded: return {"Worth it!", "All right, all right. For now."};
    case T::PlankPlea: return {"Ha ha, good one. ...Captain? Captain?"};
    case T::LastWords: return {"Cannonball!"};
    case T::Arrived: return {"First! I was here first!"};
    case T::HelmTaken: return {"Aw. I was just going to do a loop."};
    case T::Caught: return {"Gotcha, slippery!"};
    case T::Greeting: return {"It wasn't me! What wasn't?"};
    case T::Shocked: return {"Gulp. Maybe I'll sit still for a bit."};
    case T::Chat: return {"Dare you to lick the anchor!", "I hid something in the captain's hat. Shh!"};
    case T::Quarrel: return {"Nyah nyah nyah!", "Can't catch me!", "It was only a small spider!"};
    case T::Song: return {"~ The captain's hat fell in the soup ~"};
    case T::Fire: return {"KABOOM! Again! Again!"};
    case T::Praised: return {"Really? Me? What do you want?"};
    case T::Angry: return {"I've told every crab on this beach about you!"};
    default: return anybody(topic, about);
    }
}

Lines oldSalt(T topic, uint8_t about) {
    switch (topic) {
    case T::Hired: return {"Aye, she's got good bones, this one.", "Forty years at sea, and I've sunk only twice."};
    case T::Task: return static_cast<CrewTask>(about) == CrewTask::Navigate ? Lines{"Leave her to me. I could do it asleep, and have."} : Lines{"Aye aye. Did it before you were born."};
    case T::Idle: return {"That reminds me of the winter of the two krakens...", "Red sky at night. You know the rest.", "My knee says the wind will turn.", "I had a parrot once. Better talker than most."};
    case T::Hungry: return {"A sailor marches on his stomach. Or swims."};
    case T::Meal: return {"Not bad. Needs more tar."};
    case T::NoFood: return {"We ate the boots once. Good boots."};
    case T::Storm: return {"Call this a storm? A baby's sneeze!"};
    case T::Sight: return about == static_cast<uint8_t>(SightKind::Land) ? Lines{"Land ho! Smelled it an hour ago."} : anybody(topic, about);
    case T::Scolded: return {"Aye, fair's fair, captain."};
    case T::PlankPlea: return {"I've walked longer planks than this one."};
    case T::LastWords: return {"The old sea and I know each other."};
    case T::NoMark: return {"A ship without a mark is a log, captain. Give me a mark."};
    case T::SettingOff: return {"Hold fast. We've the tide with us."};
    case T::Arrived: return {"There. Right on the nose."};
    case T::HelmTaken: return {"She pulls a little to port, captain."};
    case T::Greeting: return {"Did I ever tell you of the winter of the two krakens?"};
    case T::Chat: return {"In the winter of the two krakens, now...", "That scar? A swordfish. We're friends now."};
    case T::Quarrel: return {"In my day we had respect!", "I've scraped better than you off a hull!"};
    case T::Song: return {"~ Forty years on the rolling main ~", "~ Way, hey, and up she rises ~"};
    case T::Leak: return {"She's making water. To the pump, and no panic!"};
    case T::Praised: return {"From a captain like you that means something."};
    default: return anybody(topic, about);
    }
}

Lines timid(T topic, uint8_t about) {
    switch (topic) {
    case T::Hired: return {"H-hello. Is it... is it very deep here?", "Are there enough lifeboats? Just asking."};
    case T::Task:
        switch (static_cast<CrewTask>(about)) {
        case CrewTask::Lookout: return {"Up... there? All the way up there?"};
        case CrewTask::Relax: return {"I'll be in my bunk. Under the blanket."};
        default: return {"I'll be very careful.", "Y-yes, captain. At once!"};
        }
    case T::Idle: return {"What was that noise?", "Something brushed the hull. I'm sure of it.", "I counted the ropes again. All there.", "It's a bit... wet, the sea."};
    case T::Hungry: return {"Sorry to bother you, but... is there supper?"};
    case T::Meal: return {"That was lovely. No bones. I checked."};
    case T::Storm: return {"We're all going to drown!", "Eeek! Thunder!"};
    case T::Sight: return about == static_cast<uint8_t>(SightKind::Whales) ? Lines{"Something ENORMOUS! Over there!"} : anybody(topic, about);
    case T::Mischief: return static_cast<Mischief>(about) == Mischief::Alarm ? Lines{"A ghost ship! No... no, it's a gull."} : anybody(topic, about);
    case T::Scolded: return {"Please don't be cross!"};
    case T::PlankPlea: return {"But I can't... I mean, it's so high!"};
    case T::LastWords: return {"Tell my mother I wore my scarf!"};
    case T::NoMark: return {"We could just stay here. Here is nice. Or is there a mark?"};
    case T::Arrived: return {"We made it. We actually made it!"};
    case T::HelmTaken: return {"Oh, thank goodness."};
    case T::Greeting: return {"Oh! You startled me."};
    case T::Shocked: return {"I haven't done anything! I never do anything!"};
    case T::Chat: return {"You're nice. You never shout.", "I knitted you a sock. Only one so far."};
    case T::Quarrel: return {"P-please stop that!", "That spider was NOT small!"};
    case T::Song: return {"~ hush now, little wave ~"};
    case T::Leak: return {"We're sinking! We're sinking! I knew it!"};
    case T::Fire: return {"F-fire! Sorry!"};
    case T::Praised: return {"M-me? Oh! Oh my!"};
    case T::Mutiny: return {"I'm s-sorry, captain. The others said I had to."};
    default: return anybody(topic, about);
    }
}

Lines glutton(T topic, uint8_t about) {
    switch (topic) {
    case T::Hired: return {"Where's the galley? Never mind, I can smell it.", "I brought my own spoon."};
    case T::Task: return static_cast<CrewTask>(about) == CrewTask::Galley ? Lines{"The galley! At last, a captain who understands me!"} : Lines{"Aye. After a snack?", "All right. But not on an empty stomach."};
    case T::Idle: return {"Do you smell butter?", "I'm not greedy, I'm well provisioned.", "Seagull... I wonder with lemon...", "Is it second breakfast yet?"};
    case T::Hungry: return {"I'm wasting away here! Look at me!"};
    case T::Meal: return {"Mmmh! And now the main course?"};
    case T::NoFood: return {"The chest is EMPTY! This is an emergency!"};
    case T::Mischief: return static_cast<Mischief>(about) == Mischief::Raid ? Lines{"Just making sure it hasn't gone off. Munch."} : anybody(topic, about);
    case T::Scolded: return {"But it was calling my name!"};
    case T::PlankPlea: return {"On an empty stomach? Monster!"};
    case T::LastWords: return {"Save me a plate!"};
    case T::Arrived: return {"We're here! Do they have an inn?"};
    case T::Caught: return {"Come to the pan, my beauty!"};
    case T::FoodReady: return {"Crisp outside, tender inside. Dinner!"};
    case T::Greeting: return {"Captain! Have you eaten?"};
    case T::Chat: return {"Have you tried it with a little dill?", "I dreamt of a pie as big as the ship."};
    case T::Quarrel: return {"You looked at my plate!", "Too proud to share a biscuit!"};
    case T::Song: return {"~ Butter the biscuits, pour the tea ~"};
    case T::Praised: return {"Words are nice. Is there cake as well?"};
    case T::Unpaid: return {"No gold, no gravy, captain."};
    case T::Sorry: return {"I've eaten nothing but seaweed! Please!"};
    default: return anybody(topic, about);
    }
}

Lines peacock(T topic, uint8_t about) {
    switch (topic) {
    case T::Hired: return {"You may stop looking. I have arrived.", "Yes, it's really me. No autographs."};
    case T::Task: return static_cast<CrewTask>(about) == CrewTask::Relax ? Lines{"Naturally. Beauty needs its rest."} : Lines{"Watch and learn, everybody.", "You've picked the best. Obviously."};
    case T::Idle: return {"I wrestled a shark once. It cried.", "Is my good side to the sun?", "They wrote a song about me. Three verses.", "This hat? A gift from an admiral."};
    case T::Hungry: return {"A talent like mine must be fed."};
    case T::Meal: return {"I have dined with kings. This was... fine."};
    case T::Storm: return {"The wind! My hair!"};
    case T::Sight: return about == static_cast<uint8_t>(SightKind::Land) ? Lines{"I have discovered an island!"} : anybody(topic, about);
    case T::Mischief: return static_cast<Mischief>(about) == Mischief::Nap ? Lines{"Do not disturb. Zzz."} : anybody(topic, about);
    case T::Scolded: return {"Do you know who I am?"};
    case T::PlankPlea: return {"You'll never find another like me!"};
    case T::LastWords: return {"Remember me beautiful!"};
    case T::SettingOff: return {"Behold: sailing, by an artist."};
    case T::Arrived: return {"And... perfect. You may applaud."};
    case T::HelmTaken: return {"Careful, I had her just right."};
    case T::Caught: return {"This big! You all saw it!"};
    case T::Greeting: return {"Ah, captain. You wanted my advice?"};
    case T::Chat: return {"You may touch the sleeve. Gently.", "Did I tell you about the duchess?"};
    case T::Quarrel: return {"Jealousy suits nobody, darling.", "You wouldn't know style if it bit you!"};
    case T::Song: return {"~ And who's the finest? Me, me, me! ~"};
    case T::Learned: return {"Better still? I didn't think it possible!"};
    case T::Praised: return {"I know. But do go on."};
    case T::Angry: return {"My HAIR, captain! Have you any idea?"};
    default: return anybody(topic, about);
    }
}

} // namespace

std::string crewLine(Temper temper, const CrewSaying& saying) {
    static constexpr std::array kAll{sunny, grump, dreamer, rascal, oldSalt, timid, glutton, peacock};
    static_assert(kAll.size() == static_cast<size_t>(Temper::Count));
    const Lines lines = kAll[std::min(static_cast<size_t>(temper), kAll.size() - 1)](saying.topic, saying.about);
    return lines[saying.pick % lines.size()];
}

} // namespace ocean
