#pragma once

#include "engine/physics/Solids.hpp"
#include "engine/world/Furniture.hpp"
#include "engine/world/Props.hpp"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <array>
#include <optional>
#include <string>
#include <vector>

// Data model of a house people can walk into. To add one:
//   1. name two PropKinds, X and XInside, next to each other in Props.hpp and give
//      them their rows in PropCatalog.cpp (houseOutside, houseInside),
//   2. write a function returning a HouseType (see houses/),
//   3. list it in houseTypes() (HouseType.cpp),
//   4. add X to the villages of an island type (islands/).
// Every house built gets its own limewash (wall) and colour of door and shutters
// (shaders/mesh.frag). The walls, roof, furniture, collision, lamps, rooms (what is lit by which lamp,
// and kept dry) and the light falling out of the windows all follow from the data.
namespace ocean {

// House space: y = 0 is the ground, the front faces +Z.
enum class Side : uint8_t { Front, Back, Left, Right }; // +Z, -Z, -X, +X
enum class WallFinish : uint8_t { Planks, Clapboard, Timbered, Stone, Bamboo, Logs, Shakes, Plaster, Paper };
enum class RoofShape : uint8_t { GableX, GableZ, Hip }; // the axis the ridge runs along
enum class RoofCover : uint8_t { Thatch, Shingles, Slate, Tiles, Turf, Kawara };
enum class HouseSign : uint8_t { None, Mug, Bread, Anchor, Fish, Book, Horseshoe, Wheat, Spool, Pole };
enum class HouseUse : uint8_t { Home, Inn, Shop, Bakery, Workshop }; // what people do there (VillageLife.cpp)

struct HouseOpening {
    Side side = Side::Front;
    float at = 0.0f; // along the wall: x at the front and back, z at the sides
    float width = 0.95f, sill = 1.0f, height = 0.95f; // sill above the floor of its storey
    int storey = 0;
    bool door = false;
};

struct HouseStairs { // up to the next storey, along X
    float foot = 0.0f, z = 0.0f; // where the first step starts, centre line
    float direction = -1.0f;     // climbs towards -X or +X
    float width = 1.0f, run = 0.27f;
    int risers = 10;
};

// A wall between two rooms, up to the ceiling or into the roof. Its doorways have a curtain, drawn aside.
struct InnerWall {
    static constexpr float kHalf = 0.05f, kDoor = 0.92f, kHead = 2.04f; // half its thickness; a doorway's width and height
    bool alongX = false; // or along Z
    float at = 0.0f;     // where it stands: the other one of x and z
    float from = 0.0f, to = 0.0f;
    std::vector<float> doorways; // the middle of each, along it
    int storey = 0;
};

struct HouseRoof {
    RoofShape shape = RoofShape::GableX;
    RoofCover cover = RoofCover::Shingles;
    glm::vec3 color{0.30f, 0.17f, 0.09f};
    float rise = 2.2f, overhang = 0.45f;
    float curve = 0.0f; // Kawara: how far the corners turn up...
    bool hipped = false; // ...and whether the gables stand on a hip (irimoya)
};

struct HouseType {
    static constexpr float kWall = 0.16f; // thickness

    std::string id;
    PropKind outside = PropKind::Cottage; // the inside is the kind after it
    HouseUse use = HouseUse::Home;
    glm::vec2 half{3.0f, 2.5f};           // to the outer faces of the walls
    float floor = 0.45f, storey = 2.45f;
    int storeys = 1;
    WallFinish finish = WallFinish::Planks;
    glm::vec3 wall{0.32f, 0.19f, 0.105f}, trim{0.16f, 0.095f, 0.055f}, door{0.10f, 0.17f, 0.17f}, lining{0.44f, 0.27f, 0.155f};
    HousePaint paint = HousePaint::Cottage;
    HouseRoof roof;
    float porch = 0.0f; // depth of a roofed veranda along the front
    bool engawa = false, tatami = false; // the veranda has no railing; mats on the floor
    float skirt = 0.0f;                  // depth of a roof all round between the storeys
    glm::vec3 noren{0.0f};               // colour of the cloth over the door; black = there is none
    bool shutters = false, flowerBoxes = false, ivy = false, bunting = false, awning = false;
    // Ornaments, all of them out of reach
    std::vector<float> dormers; // along the front of a GableX roof
    float balcony = 0.0f, balconyAt = 0.0f; // depth of one in front of the upper storey, and its middle
    float sails = 0.0f;         // length of a windmill's sails
    bool cupola = false, weathervane = false, hoist = false;
    HouseSign sign = HouseSign::None;
    std::vector<HouseOpening> openings;
    std::optional<HouseStairs> stairs; // from every storey to the next, one flight above the other
    std::vector<InnerWall> walls;
    std::vector<Furnishing> furniture;

    // --- For writing down a house
    void addDoor(Side side, float at, float width = 1.05f) { openings.push_back({side, at, width, 0.0f, 2.05f, 0, true}); }
    void addWindow(Side side, float at, float width = 0.95f, float sill = 1.0f, float height = 0.95f, int level = 0) { openings.push_back({side, at, width, sill, height, level, false}); }
    void put(Furniture kind, float x, float z, float yaw = 0.0f, int variant = 0, int level = 0);
    void addWall(bool alongX, float at, float from, float to, std::vector<float> doorways = {}, int level = 0) { walls.push_back({alongX, at, from, to, std::move(doorways), level}); }
    // A bedroom at the back and a washroom at the front, side by side with the main room at that end: walls, doorways, lamps and
    // what has to be in them. wide: metres of them inside, 2.1 or more for a Bed, 1.7 for a Bunk.
    void addRooms(Side end, float wide, Furniture bed = Furniture::Bed, int variant = 0);
    // The same above the stairs, which come up at the back on the left: a bedroom to the right of that x, a washroom at the front on the left
    void addRoomsUpstairs(float x, Furniture bed = Furniture::Bed, int variant = 0);
    // With its back to a wall. `along` as for openings.
    void against(Side side, float along, Furniture kind, int variant = 0, int level = 0);

    // --- What follows from it
    PropKind inside() const { return static_cast<PropKind>(static_cast<size_t>(outside) + 1); }
    float level(int s) const { return floor + storey * static_cast<float>(s); } // height of a storey's floor
    float eaves() const { return level(storeys); }
    float footprint() const; // radius of everything that stands on the ground
    glm::vec4 stairwell() const; // hole in the floor above: min x, min z, max x, max z
    const HouseOpening& mainDoor() const;
    float hinge() const; // side of the main door it swings to (-1 or 1): away from the windows. Its lantern hangs on the other.
};

const std::vector<HouseType>& houseTypes();
const HouseType* houseType(PropKind outside); // null if the prop is not a house; also those people have added to (HousePlan.hpp)

// Collision boxes in house space: walls with their doorways open, floors, stairs and furniture.
std::vector<Solid> houseSolids(const HouseType& house);
// Lamps and fires in house space. indoor = 2 for those in a room.
std::vector<PointLight> houseLights(const HouseType& house);
// Mouths of the chimneys and stove pipes.
struct Chimney {
    glm::vec3 top;
    glm::vec2 half; // of the stack
    float from;     // height it starts at
    bool pipe;      // of a stove
};
std::vector<Chimney> houseChimneys(const HouseType& house);
float roofHeight(const HouseType& house, float x, float z); // underside of the roof

// An enclosed space in the world. GPU layout: shaders/include/house.glsl (Room).
inline constexpr size_t kRoomOpenings = 10;
struct HouseRoom {
    glm::vec4 origin;  // of the house; w = radius around it
    glm::vec4 frame;   // cos and sin of its yaw, half size
    glm::vec4 heights; // floor, top of the walls, rise of the roof (0 = flat ceiling), shape of the roof
    glm::vec4 count;   // x = openings, y = nearest it comes to the camera (filled in by the renderer)
    glm::vec4 openings[kRoomOpenings]; // position along the wall, half width + 10 x side, bottom, top
};
static_assert(sizeof(HouseRoom) == 64 + 16 * kRoomOpenings);
std::vector<HouseRoom> houseRooms(const HouseType& house, glm::vec3 position, float yaw);

// Houses (houses/)
HouseType fishermansHut();
HouseType stiltHouse();
HouseType beachBar();
HouseType boatShed();
HouseType cottage();
HouseType schoolhouse();
HouseType museum();
HouseType bakery();
HouseType townHouse();
HouseType tavern();
HouseType generalStore();
HouseType logCabin();
HouseType farmhouse();
HouseType captainsHouse();
HouseType longhouse();
HouseType whitewashedHouse();
HouseType beachHouse();
HouseType tallHut();
HouseType bookshop();
HouseType smithy();
HouseType windmill();
HouseType weaversHouse();
HouseType netLoft();
HouseType warehouse();
HouseType tradingPost();
HouseType basaltHouse();
HouseType teaHouse();
HouseType minka();
HouseType barberShop();
HouseType barberHut();
HouseType harbourOffice();
HouseType landOffice(); // on an island of one's own (homestead/)
HouseType settlersCabin(); // these two are nearly empty: whoever builds them furnishes them
HouseType settlersHouse();
// Offices.cpp: the same building, larger or in another style
HouseType stoneOffice();
HouseType whiteOffice();
HouseType paperOffice();
HouseType timberLodge();
HouseType stoneHall();
HouseType whiteVilla();
HouseType tiledHouse();
HouseType greatLodge();
HouseType stoneManor();
HouseType grandVilla();
HouseType tiledHall();
// JapaneseHouses.cpp
HouseType paperHouse();
HouseType machiya();
HouseType ryokan();
HouseType silkHouse();
HouseType scrollShop();
HouseType merchantHouse();
HouseType hairHouse();

} // namespace ocean
