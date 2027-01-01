#pragma once

#include "engine/world/Props.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// What grows in the fields of an island of one's own. A row of the table in Crop.cpp is all a new
// crop takes, with two meshes (world/meshes/Crops.cpp) and something to carry it away in (an
// ItemType). Sowing, watering, saving, drawing and the seed panel follow from the row.
namespace ocean {

struct CropType {
    std::string id;    // saves know it by this
    std::string name;  // "carrots"
    std::string about; // one line
    std::string item;  // what a harvest is packed in, and how many of them
    int yield = 2;
    float seconds = 300.0f; // of growing. Only while the soil is wet
    uint16_t seed = 2;      // gold, for a field
    float again = -1.0f;    // it stays after the harvest, and is this far grown then; < 0 = it is gone
    PropKind grown, ripe;
    int inRow = 6; // plants, in each of the rows

    bool stays() const { return again >= 0.0f; }
};
const std::vector<CropType>& crops();
inline constexpr uint8_t kNoCrop = 0xff;
uint8_t cropIndex(std::string_view id); // kNoCrop if there is none

inline constexpr float kWateringRain = 0.03f; // WeatherAmounts: as soon as one sees it fall, it waters the fields
inline constexpr float kWetSeconds = 480.0f; // until a field that was watered is dry
inline constexpr int kFieldRows = 4;
inline constexpr float kFieldRowApart = 0.70f, kFieldRidge = 0.20f; // metres: between the rows, and how high the soil is heaped

// A field that has been sown, as it was at one moment: how it is now follows from the time alone,
// the same everywhere, so nothing has to be sent while things grow.
struct Plot {
    uint16_t piece = 0; // the field: Built::id
    uint8_t crop = 0;   // index into crops()
    float grown = 0.0f; // seconds of growing behind it...
    float wet = 0.0f;   // ...and of water left...
    double since = 0.0; // ...at this sea time

    const CropType& spec() const { return crops()[crop]; }
    float wetAt(double now) const;   // seconds left
    float grownAt(double now) const; // 0..1
    bool ripeAt(double now) const { return grownAt(now) >= 1.0f; }
    void settle(double now);         // the same, told from now on
};

// The watering can
inline constexpr uint8_t kCanful = 8;          // fields
inline constexpr float kPourSeconds = 0.9f;    // for one of them
inline constexpr float kFillSeconds = 1.0f;
inline constexpr float kSowReach = 14.0f;      // for all the fields around at once
inline constexpr float kCartReach = 25.0f;     // from a hand cart to the fields it is there for

} // namespace ocean
