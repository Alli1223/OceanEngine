#pragma once

#include "engine/fishing/FishType.hpp"
#include "engine/fishing/Tackle.hpp"
#include "engine/foraging/FindType.hpp"

#include <cstdint>

// Builders referenced by PropCatalog.cpp. Trees take a level of detail:
// 0 = close up, 1 = middle distance, 2 = far away (a few dozen triangles).
namespace ocean {

struct WagonType;

enum class PropKind : uint16_t;
enum class ShipStyle : uint8_t; // engine/boats/BoatType.hpp
class MeshBuilder;

// Vegetation.cpp
void meshPalm(MeshBuilder&, int lod, int variant);
void meshJungleTree(MeshBuilder&, int lod, int variant);
void meshMangrove(MeshBuilder&, int lod);
void meshBanana(MeshBuilder&, int lod);
void meshBamboo(MeshBuilder&, int lod);
void meshOak(MeshBuilder&, int lod, int variant);
void meshBirch(MeshBuilder&, int lod);
void meshMaple(MeshBuilder&, int lod);
void meshCherryTree(MeshBuilder&, int lod);
void meshPine(MeshBuilder&, int lod);
void meshSpruce(MeshBuilder&, int lod, int variant);
void meshDeadTree(MeshBuilder&, int lod);
void meshBush(MeshBuilder&, int lod, int variant);
void meshFlowerBush(MeshBuilder&, int lod);
void meshHeather(MeshBuilder&);
void meshFern(MeshBuilder&);
void meshGrass(MeshBuilder&, bool flowers);
void meshTallGrass(MeshBuilder&);
void meshReeds(MeshBuilder&);
void meshAgave(MeshBuilder&);
void meshMushrooms(MeshBuilder&);
void meshKelp(MeshBuilder&);
void meshSeagrass(MeshBuilder&);
void meshCoral(MeshBuilder&, int variant, int lod = 0);
void meshRock(MeshBuilder&, int variant);
void meshLog(MeshBuilder&);
void meshStump(MeshBuilder&);
void meshDriftwood(MeshBuilder&);

// FarIslands.cpp
void meshCraterSmoke(MeshBuilder&);
void meshSteam(MeshBuilder&);
void meshBasalt(MeshBuilder&);
void meshLavaBomb(MeshBuilder&);
void meshHotSpring(MeshBuilder&);
void meshIceFloe(MeshBuilder&);
void meshSnowman(MeshBuilder&);
void meshPenguin(MeshBuilder&);
void meshSeal(MeshBuilder&);
void meshStoneLantern(MeshBuilder&);
void meshTorii(MeshBuilder&);
void meshPagoda(MeshBuilder&);
void meshKoiPond(MeshBuilder&);
void meshKoi(MeshBuilder&);
// Japan.cpp
void meshWeepingCherry(MeshBuilder&, int lod); // Vegetation.cpp, and the next four
void meshRedMaple(MeshBuilder&, int lod);
void meshCedar(MeshBuilder&, int lod);
void meshTallBamboo(MeshBuilder&, int lod);
void meshHydrangea(MeshBuilder&, int lod);
void meshLanternLine(MeshBuilder&);
void meshBambooPole(MeshBuilder&);
void meshWoodenStall(MeshBuilder&, int variant);
void meshRoofedWell(MeshBuilder&);
void meshZenGarden(MeshBuilder&);
void meshArchedBridge(MeshBuilder&);
void meshPaddy(MeshBuilder&, int variant, int lod); // RicePaddy.hpp
void meshPaddyWater(MeshBuilder&);
void meshScarecrow(MeshBuilder&);
void meshCrane(MeshBuilder&);
void meshObsidianCrate(MeshBuilder&);
void meshPepperCrate(MeshBuilder&);
void meshFurBale(MeshBuilder&);
void meshIceBlock(MeshBuilder&);
void meshTeaChest(MeshBuilder&);
void meshSilkRolls(MeshBuilder&);

// Buildings.cpp
void meshLantern(MeshBuilder&);
void meshTorch(MeshBuilder&);
void meshCampfire(MeshBuilder&);
void meshWell(MeshBuilder&);
void meshBarrels(MeshBuilder&);
void meshFence(MeshBuilder&);
void meshFishRack(MeshBuilder&);
void meshTent(MeshBuilder&);
void meshDock(MeshBuilder&);
void meshPierDeck(MeshBuilder&);
void meshPierGate(MeshBuilder&);
void meshHarbourCrane(MeshBuilder&);
// Harbour.cpp
void meshQuayWall(MeshBuilder&);
void meshQuayStairs(MeshBuilder&);
void meshQuayCrane(MeshBuilder&);
void meshCargoStack(MeshBuilder&);
void meshNetRack(MeshBuilder&);
void meshAnchorPile(MeshBuilder&);
void meshHarbourBeacon(MeshBuilder&);
void meshPierLadder(MeshBuilder&);
void meshPierSteps(MeshBuilder&);
// SeaCreatures.cpp
void meshHumpback(MeshBuilder&);
void meshOrca(MeshBuilder&);
void meshManta(MeshBuilder&);
// Sunken.cpp
void meshWreck(MeshBuilder&);
void meshSeaCave(MeshBuilder&);
void meshDivingHelmet(MeshBuilder&);
void meshBollard(MeshBuilder&);
void meshCleat(MeshBuilder&);
void meshGangplank(MeshBuilder&);
void meshRope(MeshBuilder&);
void meshRopeLoop(MeshBuilder&);
void meshRowboat(MeshBuilder&);
void meshSailboat(MeshBuilder&);
void meshLighthouse(MeshBuilder&);
void meshStandingStone(MeshBuilder&);
void meshStatue(MeshBuilder&);

// Houses.cpp (HouseType.hpp)
void meshHouse(MeshBuilder&, PropKind outside, int lod); // lod 1 is shut and lit: from there nobody sees the inside; lod 2 casts the shadows
void meshHouseInside(MeshBuilder&, PropKind inside);

// Town.cpp
void meshFestoonPole(MeshBuilder&);
void meshStringLights(MeshBuilder&);
void meshBuntingLine(MeshBuilder&);
void meshMarketStall(MeshBuilder&, int variant);
void meshTownBench(MeshBuilder&);
void meshFlowerBed(MeshBuilder&);
void meshVegetables(MeshBuilder&);
void meshSignPost(MeshBuilder&);
void meshPavingStones(MeshBuilder&);
void meshLaundry(MeshBuilder&);
void meshWoodPile(MeshBuilder&);
void meshCart(MeshBuilder&);
void meshSmoke(MeshBuilder&);

// Boats.cpp (the bow points along local +Z)
void meshSloopHull(MeshBuilder&);
void meshShipWheel(MeshBuilder&, int style = 0); // by LookPart::Wheel
void meshBoatLantern(MeshBuilder&);
void meshRudder(MeshBuilder&);
void meshYard(MeshBuilder&);
void meshSail(MeshBuilder&);
void meshCapstan(MeshBuilder&);
void meshAnchor(MeshBuilder&);
void meshAnchorCable(MeshBuilder&);
void meshShipFlag(MeshBuilder&);

// Rowboat.cpp
void meshRowboatHull(MeshBuilder&);
void meshOar(MeshBuilder&);
void meshDavit(MeshBuilder&); // GreatBritain.cpp

// GreatBritain.cpp
void meshGreatBritainHull(MeshBuilder&);
void meshGreatBritainInterior(MeshBuilder&);
void meshGreatBritainRudder(MeshBuilder&);
void meshGreatBritainSail(MeshBuilder&, bool course);
void meshSquareSail(MeshBuilder&, bool course, glm::vec3 cloth); // of any colour, 7 m wide
void meshGreatBritainBoom(MeshBuilder&);
void meshGreatBritainFurled(MeshBuilder&);
void meshGreatBritainSpanker(MeshBuilder&);

// RoyalClipper.cpp
void meshRoyalClipperHull(MeshBuilder&);
void meshRoyalClipperInterior(MeshBuilder&);
void meshRoyalClipperRudder(MeshBuilder&);
void meshRoyalClipperSail(MeshBuilder&, bool course);
// Galleon.cpp
void meshGalleonHull(MeshBuilder&, ShipStyle, bool armed = false);
void meshGalleonInterior(MeshBuilder&, ShipStyle);
void meshGalleonSail(MeshBuilder&, ShipStyle, bool course, bool armed = false);

// Guns.cpp: a gun points to +Z; its barrel turns about the origin, its carriage stands on y = 0 below that
void meshGunCarriage(MeshBuilder&);
void meshGunBarrel(MeshBuilder&);
void meshRoundShot(MeshBuilder&);
void meshGunSmoke(MeshBuilder&, int lod); // one puff, 1 m across
void meshGunFlash(MeshBuilder&); // 1 m long
void meshSpark(MeshBuilder&);
void meshSplinter(MeshBuilder&);
// Weapons.cpp: the origin is in the hand that holds it. Blades go up and cut to +Z; firearms, arrows and bows point to +Z
void meshCutlass(MeshBuilder&);
void meshRapier(MeshBuilder&);
void meshGreatsword(MeshBuilder&);
void meshPistol(MeshBuilder&);
void meshMusket(MeshBuilder&);
void meshBlunderbuss(MeshBuilder&);
void meshBow(MeshBuilder&, bool tall);
void meshBowString(MeshBuilder&); // 1 m along +Z
void meshArrow(MeshBuilder&);     // its point at the origin
void meshMusketBall(MeshBuilder&);
void meshShotTrail(MeshBuilder&); // 1 m, back from the origin
void meshWeaponStall(MeshBuilder&);
void meshArcheryTarget(MeshBuilder&);
void meshTrainingDummy(MeshBuilder&);

// Barge.cpp
void meshBargeHull(MeshBuilder&);
void meshBargeInterior(MeshBuilder&);
void meshBargeRudder(MeshBuilder&);
void meshBargeBoom(MeshBuilder&);
void meshBargeFurled(MeshBuilder&);
void meshBargeSail(MeshBuilder&);
void meshBargePennant(MeshBuilder&);

// Junk.cpp
void meshJunkHull(MeshBuilder&);
void meshJunkInterior(MeshBuilder&);
void meshJunkRudder(MeshBuilder&);
void meshJunkBoom(MeshBuilder&);
void meshJunkFurled(MeshBuilder&);
void meshJunkSail(MeshBuilder&);
void meshJunkPennant(MeshBuilder&);

// Navigation.cpp
void meshBinnacle(MeshBuilder&);
void meshBelfry(MeshBuilder&);
void meshShipBell(MeshBuilder&);
void meshBrace(MeshBuilder&);
void meshCompassCard(MeshBuilder&);
void meshCoursePointer(MeshBuilder&);
void meshChartPiece(MeshBuilder&, PropKind kind);
void meshSpyglass(MeshBuilder&);

// Tools.cpp: what villagers have in their hands
void meshBroom(MeshBuilder&);
void meshWateringCan(MeshBuilder&);
void meshFishingRod(MeshBuilder&);
void meshFishingLine(MeshBuilder&);
void meshRod(MeshBuilder&, RodKind);
void meshBobber(MeshBuilder&, BobberKind);
void meshFishKind(MeshBuilder&, FishKind, Doneness);
void meshBasket(MeshBuilder&);
void meshMug(MeshBuilder&);
void meshHandLantern(MeshBuilder&);
void meshCandleLantern(MeshBuilder&); // Lanterns.cpp
void meshPaperLantern(MeshBuilder&);
void meshBullseyeLantern(MeshBuilder&);
void meshGlowJar(MeshBuilder&);
void meshStormLantern(MeshBuilder&);
void meshBlanket(MeshBuilder&);
void meshApple(MeshBuilder&);
void meshOpenBook(MeshBuilder&);

// Items.cpp
void meshPiece(MeshBuilder& b, size_t piece, ShipStyle style); // kPieces: furniture on its own
void meshChest(MeshBuilder&, int tier);
void meshBottle(MeshBuilder&);
void meshFind(MeshBuilder&, FindKind); // Finds.cpp
void meshBeehive(MeshBuilder&);
void meshBee(MeshBuilder&);
void meshGlint(MeshBuilder&);
void meshRockPool(MeshBuilder&, size_t size, int lod);
void meshPoolWater(MeshBuilder&, size_t size);
void meshBugNet(MeshBuilder&);
void meshCreature(MeshBuilder&, FindKind kind);
void meshShovel(MeshBuilder&);
// Goods.cpp
void meshNoticeBoard(MeshBuilder&);
void meshCrewBoard(MeshBuilder&);
void meshManifestBoard(MeshBuilder&);
void meshConcertinaEnd(MeshBuilder&);
void meshConcertinaFold(MeshBuilder&);
// Homestead.cpp
void meshStockyard(MeshBuilder&);
void meshStockBoard(MeshBuilder&);
void meshTimberBundle(MeshBuilder&);
void meshStoneBlocks(MeshBuilder&);
void meshIronChest(MeshBuilder&);
void meshAxe(MeshBuilder&);
void meshPickaxe(MeshBuilder&);
void meshChip(MeshBuilder&);
void meshSaplingBed(MeshBuilder&);
void meshWagon(MeshBuilder&, const WagonType&);
void meshWagonWheel(MeshBuilder&, const WagonType&);
void meshField(MeshBuilder&);
void meshFieldWet(MeshBuilder&);
void meshSprout(MeshBuilder&);
void meshCrop(MeshBuilder&, int crop, bool ripe); // index into crops()
void meshRainBarrel(MeshBuilder&);
void meshCarrotCrate(MeshBuilder&);
void meshCabbageCrate(MeshBuilder&);
void meshWheatSheaf(MeshBuilder&);
void meshSunflowerPail(MeshBuilder&);
void meshTomatoCrate(MeshBuilder&);
void meshPumpkinCrate(MeshBuilder&);
void meshFlourSack(MeshBuilder&);
void meshBreadBasket(MeshBuilder&);
void meshPieTray(MeshBuilder&);
void meshStewPot(MeshBuilder&, bool fiery);
void meshHoneyCakes(MeshBuilder&);
void meshPlankStack(MeshBuilder&);
void meshToolCrate(MeshBuilder&);
void meshClothesCrate(MeshBuilder&);
void meshSawBench(MeshBuilder&);
void meshJobBoard(MeshBuilder&);
void meshSteppingStones(MeshBuilder&), meshFlagstones(MeshBuilder&, bool turn), meshGravel(MeshBuilder&, bool full, bool turn), meshPlankTrail(MeshBuilder&), meshBoardwalk(MeshBuilder&, bool turn); // Paths.cpp
void meshQuayBlock(MeshBuilder&, bool stone, int part); // the same: 0 its top, 1 what stands below that in deep water, 2 steps
void meshGreatLight(MeshBuilder&, int step), meshCathedral(MeshBuilder&, int step), meshSlipway(MeshBuilder&); // GreatWorks.cpp
void meshRumKeg(MeshBuilder&);
void meshFruitCrate(MeshBuilder&);
void meshSpiceBox(MeshBuilder&);
void meshWoolBale(MeshBuilder&);
void meshCheeseBox(MeshBuilder&);
void meshHoneyCrate(MeshBuilder&);
void meshFishBarrel(MeshBuilder&);
void meshSailcloth(MeshBuilder&);
void meshMailSack(MeshBuilder&);
void meshHenCrate(MeshBuilder&);
void meshGlassCrate(MeshBuilder&);
void meshWeddingCake(MeshBuilder&);
void meshStrongbox(MeshBuilder&);
// Damage.cpp
void meshLeakHole(MeshBuilder&);
void meshLeakPatch(MeshBuilder&);
void meshWaterDrop(MeshBuilder&);
void meshBilgeWater(MeshBuilder&);
void meshBilgePump(MeshBuilder&);
void meshPumpHandle(MeshBuilder&);
void meshBucket(MeshBuilder&, bool full);
void meshHammer(MeshBuilder&);
void meshMapScroll(MeshBuilder&);
void meshDugHole(MeshBuilder&);

// Animals.cpp (all face local +Z)
void meshSeagull(MeshBuilder&);
void meshParrot(MeshBuilder&);
void meshSongbird(MeshBuilder&);
void meshButterfly(MeshBuilder&);
void meshFish(MeshBuilder&);
void meshTurtle(MeshBuilder&);
void meshDolphin(MeshBuilder&);
void meshCrab(MeshBuilder&);
void meshDeer(MeshBuilder&);
void meshRabbit(MeshBuilder&);
void meshSheep(MeshBuilder&);
void meshFirefly(MeshBuilder&);
void meshHen(MeshBuilder&);

// Livestock.cpp: of one's own island. Heads are apart, for they graze: their neck begins at 0
void meshGoat(MeshBuilder&);
void meshGoatHead(MeshBuilder&);
void meshCow(MeshBuilder&);
void meshCowHead(MeshBuilder&);
void meshOwnSheep(MeshBuilder&, bool woolly);
void meshOwnSheepHead(MeshBuilder&);
void meshEgg(MeshBuilder&);
void meshHenRun(MeshBuilder&);
void meshPaddock(MeshBuilder&);
void meshEggBasket(MeshBuilder&);
void meshMilkChurn(MeshBuilder&);
void meshPancakes(MeshBuilder&);
void meshOmelette(MeshBuilder&);
void meshHeart(MeshBuilder&);
void meshHayHeap(MeshBuilder&);
// Music (Instruments.cpp)
void meshConcertina(MeshBuilder&), meshFiddle(MeshBuilder&), meshFiddleBow(MeshBuilder&), meshTinWhistle(MeshBuilder&), meshHandDrum(MeshBuilder&), meshDrumstick(MeshBuilder&), meshBandstand(MeshBuilder&);
// Pets.cpp. which: of petTypes(); pose: standing, sitting, lying, and the tail by itself
void meshPet(MeshBuilder&, int which, int pose);

} // namespace ocean
