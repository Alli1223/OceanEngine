#pragma once

#include <engine/characters/Appearance.hpp>
#include <engine/combat/Weapons.hpp>
#include <engine/items/Item.hpp>
#include <engine/items/ItemType.hpp>
#include <engine/ui/Ui.hpp>

#include <initializer_list>
#include <span>
#include <string>
#include <string_view>

// How the game's interface looks: weathered boards, brass and old paper. What
// happens when they are clicked is up to ocean::ui::Ui.
namespace game {

using ocean::ui::Canvas;
using ocean::ui::Color;
using ocean::ui::Face;
using ocean::ui::fade;
using ocean::ui::Material;
using ocean::ui::Rect;
using ocean::ui::TextStyle;
using ocean::ui::Ui;

inline constexpr Color kInk{64, 38, 18}, kFaded{118, 82, 46}, kRed{168, 32, 20}, kGilt{150, 84, 8}; // on paper
inline constexpr Color kCream{255, 246, 224}, kSoft{255, 246, 224, 190}, kGold{255, 214, 122};     // on wood, or over the world
inline constexpr Color kPaper{226, 199, 148}, kWood{134, 84, 46}, kDarkWood{84, 51, 29}, kBrass{206, 154, 66}, kIron{30, 18, 10};

// Boards and papers
void nail(Canvas& draw, glm::vec2 at, float radius = 3.5f);
void board(Canvas& draw, const Rect& where, float seed, float glow = 0.0f, float angle = 0.0f, Color wood = kWood); // one plank, nailed on
void sheet(Canvas& draw, const Rect& where, float seed, float rough = 3.0f, float alpha = 1.0f);                     // of paper
void plate(Canvas& draw, const Rect& where, float strength = 1.0f); // something dark to read light letters on
// A wooden frame around a sheet of paper, with a sign on top if there is a title. Returns where to write.
Rect panel(Ui& ui, const Rect& where, std::string_view title, float seed);
void rule(Canvas& draw, float left, float right, float y); // a drawn line between two things
void coin(Canvas& draw, glm::vec2 at, float radius);
void heart(Canvas& draw, glm::vec2 at, float radius, Color color);
void goldTag(Canvas& draw, glm::vec2 rightMiddle, uint32_t gold, float size, Color color = kGold); // with its coin
void toolIcon(Canvas& draw, ocean::Tool tool, glm::vec2 at, float size, float alpha = 1.0f);
void weaponIcon(Canvas& draw, ocean::WeaponHold hold, glm::vec2 at, float size, float alpha = 1.0f);
void gauge(Canvas& draw, glm::vec2 centre, float half, float from, float to, Color color); // filled between two shares, 0..1

Color onScreen(glm::vec4 linear); // a colour of the world, such as paintsOf(), to draw with
void portrait(Canvas& draw, glm::vec2 at, float radius, const ocean::Appearance& look, float mood); // somebody's head in a round frame, in their own colours. Happy or not: 0..1

// Things to press. Names as for Ui::id().
bool boardButton(Ui& ui, std::string_view name, const Rect& where, std::string_view label, float size = 28.0f, bool enabled = true, float angle = 0.0f);
bool smallButton(Ui& ui, std::string_view name, const Rect& where, std::string_view label, bool enabled = true, bool priced = false); // priced: a coin after it
bool crossButton(Ui& ui, std::string_view name, glm::vec2 centre);
void tabs(Ui& ui, std::string_view name, const Rect& where, std::span<const char* const> labels, size_t& chosen);
bool slider(Ui& ui, std::string_view name, const Rect& where, float& value, float lo, float hi, bool* held = nullptr);
bool tick(Ui& ui, std::string_view name, const Rect& row, std::string_view label, bool& on);
struct Typed {
    bool active = false, submitted = false;
};
Typed textField(Ui& ui, std::string_view name, const Rect& where, std::string& text, size_t room, std::string_view hint);

// Above a list: what to look for in it, and a cross to forget that again. Cuts its place from the top of r.
void searchField(Ui& ui, std::string_view name, Rect& r, std::string& text, std::string_view hint = "Search");
// Does all of that occur somewhere in these? Whatever the case, in any order; nothing to look for is everywhere.
bool matches(std::string_view search, std::initializer_list<std::string_view> in);

// A list that can be longer than its place. While it lives, what is drawn moves with it.
class Scrolled {
public:
    Scrolled(Ui& ui, std::string_view name, const Rect& where, float contentHeight);
    ~Scrolled() { m_ui.endScroll(); }
    Scrolled(const Scrolled&) = delete;
    Scrolled& operator=(const Scrolled&) = delete;
    Rect rows; // to be cut from the top

private:
    Ui& m_ui;
};

// A row in such a list: two lines of writing, and room for a button on the right. True if the mouse is on it.
bool listRow(Ui& ui, const Rect& list, const Rect& row, const std::string& title, const std::string& more, float indent = 10.0f, float room = 130.0f);
Rect rowButton(const Rect& row);

// Keys and what they do: "F  pick it up     Click  throw it". Two spaces between a key
// and its action, three or more between one and the next. The keys are drawn as keys.
struct PromptLook {
    float size = 20.0f;
    Color color = kCream;
    float align = 0.5f;
    bool backed = true; // with a dark plate behind it
};
void prompt(Ui& ui, glm::vec2 at, std::string_view text, const PromptLook& look = {});

std::string capital(std::string words);   // "asleep" -> "Asleep"
std::string uncapital(std::string words); // "Short bow" -> "short bow", inside a sentence
std::string itemTitle(const ocean::ItemType& type); // "a deep sofa" -> "Deep sofa"

} // namespace game
