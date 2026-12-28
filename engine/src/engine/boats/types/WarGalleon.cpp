#include "engine/boats/types/GalleonLayout.hpp"

namespace ocean {

// The galleon, armed: ten guns on her upper decks, under crimson and cream. Her rooms are the same.
BoatType warGalleon() {
    using namespace galleon_layout;
    BoatType b = galleon();
    b.family = b.id = "war-galleon";
    b.name = "War galleon";
    b.about = "Ten cannons on her upper decks, and the same rooms below.";
    b.topSpeed = 9.4f; // the guns weigh something
    b.turnRate = 0.22f;
    b.trade = 0.0f; // no merchant sails her
    b.cargo.clear();
    for (PartSpec& part : b.parts) {
        if (part.mesh == PropKind::GalleonHull) part.mesh = PropKind::WarGalleonHull;
        if (part.mesh == PropKind::GalleonSail) part.mesh = PropKind::WarGalleonSail;
        if (part.mesh == PropKind::GalleonTopsail) part.mesh = PropKind::WarGalleonTopsail;
    }
    for (const float side : {1.0f, -1.0f}) {
        for (const float z : {1.15f, 3.05f, 4.95f}) addCannon(b, kMain, z, side);
        for (const float z : {-6.75f, -8.5f}) addCannon(b, kUpper, z, side);
    }
    return b;
}

} // namespace ocean
