#pragma once

#include "Widgets.hpp"

#include <engine/homestead/Berths.hpp>
#include <engine/render/Camera.hpp>

#include <string>
#include <vector>

namespace game {

// Where ships can lie, drawn on the water while a harbour is being built: the outline of a ship of the size there
// is room for at each place, and how many of which size can be there at the same time.
class DockView {
public:
    // now: as it is; then: as it would be with what is in hand, or without what is to be taken away
    void update(const ocean::Homestead& now, const ocean::Homestead& then, const ocean::Depths& height, const ocean::Depths& after);
    bool stale() { return ++m_age > 6; } // it is a little work
    void marks(Ui& ui, const ocean::FlyCamera& camera) const;
    Rect tally(Ui& ui, glm::vec2 rightTop) const;
    static std::string summary(std::span<const ocean::Moorage> all); // "4 ships: 2 large, 2 medium"

private:
    enum class Change : uint8_t { None, New, Gone };
    struct Mark {
        ocean::Moorage place;
        Change change = Change::None;
    };
    std::vector<Mark> m_marks;
    std::array<int, 3> m_now{}, m_then{};
    int m_age = 99;
};

} // namespace game
