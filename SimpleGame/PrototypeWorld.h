#pragma once
#include "CityDistricts.h"
#include "PlayerAttack.h"
#include "HitFeedback.h"
#include "PlayerHitReaction.h"
#include "PlayerSleep.h"
#include "CavePopulation.h"
#include "NightCompanion.h"
#include "CaveHudLayout.h"
#include "MonsterAttack.h"
#include "MonsterStats.h"
#include "PrototypeRenderer.h"
#include "CharacterDimensions.h"
#include "PrototypeBuildingLibrary.h"
#include "SceneGraph.h"
#include "NpcSimulation.h"
#include "NpcCollision.h"
#include "NpcSocial.h"
#include "MonitorExport.h"
#include "PlayerInventory.h"
#include "CarryLoad.h"
#include "InventoryUiLayout.h"
#include "PlayerStats.h"
#include "PlayerProgression.h"
#include "SystemMessageLog.h"
#include "CrystalCaveLayout.h"
#include "LabyrinthExpedition.h"
#include "Essence.h"
#include "MonsterJudgment.h"
#include "CitySave.h"
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>
#include <unordered_set>
#include <unordered_map>
#include <string>

// Rafdonia-only architectural blockout. All geometry is generated locally.
class PrototypeWorld
{
public:
    explicit PrototypeWorld(PrototypeRenderer &renderer, std::shared_ptr<MonitorExport> monitor = {},
                            const CitySave::State *checkpoint = nullptr);
    void EnableNightCompanionTests(bool enabled) { m_nightTestMode=enabled; }
    bool ExpeditionFailed() const { return (m_crystalCave || m_cityExecution) && m_cavePlayerHp <= 0; }
    std::optional<CitySave::State> TakeReturnCheckpoint();
    void ReportReturnSave(bool saved);
    void Update(float dt, float horizontal, float vertical, bool fast);
    void Render();
    bool InSceneTransition() const { return m_sceneTransition != SceneTransition::None; }
    void InteractNpc();
    void CloseNpcDialogue();
    void AdjustPlayerSpeed(int direction);
    void StartPlayerAttack(bool shieldAttack = false, bool deliberateFriendlyFire = false);
    void Pointer(int x, int y);
    void PointerOutside();
    void PointerButton(bool down) { m_pointerLeftDown = down; }
    bool InteractTransport();
    bool TransportKey(unsigned char key);
    bool EconomyKey(unsigned char key);
    bool SleepKey(unsigned char key);
    bool EconomyClick(int x, int y);
    bool EconomyScroll(int direction);
    bool InteractExchange();
    void PreviewStatusMessage();
    void DebugRemoveEssence();
    void ToggleDebugInvulnerability();
    // Trusted in-process producers only. The read-only monitor cannot create incidents.
    bool RegisterExpedition(std::uint64_t id, const std::wstring &name, unsigned renown);
    bool ResolveExpedition(std::uint64_t id, WorldHistory::ExpeditionStatus status);
    bool RegisterFaction(std::uint64_t id, const std::wstring &name, int influence);
    bool ChangeFactionInfluence(std::uint64_t id, int influence);
    bool ConfirmPlayerMisdeed(std::uint64_t incident, WorldHistory::Misdeed deed, const std::wstring &victim);

    size_t StaticTriangleCount() const
    {
        return m_faces.size();
    }

    size_t BuildingModelCount() const
    {
        return m_buildingLibrary.CachedModelCount();
    }

    size_t BuildingPlacementCount() const
    {
        return m_buildingInstances.size();
    }

    size_t InteriorPropCount() const;

    size_t NpcCount() const
    {
        return m_npcs.size();
    }

    size_t VisibleNpcCount() const
    {
        return m_visibleNpcs;
    }

    float NpcUpdateMilliseconds() const { return m_npcUpdateMs; }
    size_t NpcPathSearchCount() const { return m_npcPathSearches; }
    size_t NpcDecisionCount() const { return m_npcDecisions; }
    size_t NpcSocialCheckCount() const { return m_npcSocialChecks; }
    size_t NpcCollisionCandidateCount() const { return m_npcCollisionGrid.Candidates(); }

    size_t WaitingNpcCount() const
    {
        size_t count = 0;

        for (const auto &npc : m_npcs)
            if (npc.waiting && m_worldChunks[npc.block].active && ActorActive(npc.actor))
                ++count;
        return count;
    }

    void ObserveNpcChat(bool requestTest);
    bool NpcObservationAvailable() const { return m_districtWorld && !m_crystalCave; }

    void ToggleNpcTime(bool shift);

    void Zoom(int direction);
    void Rotate(int direction);
    void Focus(int view);
    void TogglePitch();
    void FollowPlayer();
    void ResetStudy();
    void SelectStudy(bool layout);
    void SelectMarketStudy();
    void SelectDistrictPlan();
    void SelectLodgingStudy();
    void SelectDistrictWorld(int district = 0);
    bool InteractDistrict();
    bool LabyrinthKey(unsigned char key, bool control = false);
    void NextDistrictFacility();

    SceneGraph &Actors()
    {
        return m_sceneGraph;
    }

    size_t ActorCount() const
    {
        return m_sceneGraph.Order().size();
    }

    void ToggleLayoutRoads();

    void ToggleGrid()
    {
        m_labels = !m_labels;
    }

    void ToggleAtmosphere()
    {
        m_atmosphere = !m_atmosphere;
    }

    void ToggleHud()
    {
        m_showHud = !m_showHud;
    }

private:
    void ResetActors();
    void CaptureActors();
    void SyncActors();
    void SyncPlayerActor();
    bool ActorActive(ActorId id) const;

    SceneGraph m_sceneGraph;
    std::unordered_set<ActorId> m_groupActors;
    ActorId m_actorRoot = 0, m_actorParent = 0, m_currentActor = 0, m_playerActor = 0, m_groundActor = 0;
    ActorId m_playerEquipmentActor = 0;
    bool m_capturingPlayer = false;

    struct ActorScope
    {
        PrototypeWorld &world;
        ActorId previousParent, previousActor, id;
        ActorScope(PrototypeWorld &owner, const char *name, bool group = false, bool onlyIfEmpty = false);
        ~ActorScope();
        ActorScope(const ActorScope &) = delete;
        ActorScope &operator=(const ActorScope &) = delete;
    };

    struct ActorBinding
    {
        ActorId actor = 0;
        std::uint64_t revision = 0;
        ActorTransform authored{};
        bool initialized = false, retired = false;
        std::vector<size_t> faceIndices, obstacleIndices, instanceIndices, fadeIndices, lightIndices, labelIndices;
        std::vector<BuildingFace> faces;
        std::vector<BuildingObstacle> obstacles;
        std::vector<BuildingPlacement> placements;
        std::vector<BuildingVector> lights, labels;
    };

    std::vector<ActorBinding> m_actorBindings;
    std::unordered_map<ActorId, size_t> m_actorBindingIndex;
    size_t m_capturedFaces = 0, m_capturedObstacles = 0, m_capturedInstances = 0, m_capturedFades = 0,
           m_capturedLights = 0, m_capturedLabels = 0;
    ActorVector m_publishedPlayer{};
    float m_publishedFacing = 0;
    bool m_playerPublished = false;
    using V = BuildingVector;
    using Face = BuildingFace;

    struct Landmark
    {
        V position;
        const wchar_t *name;
        ActorId actor = 0;
    };

    void AddLandmark(Landmark landmark);
    using Obstacle = BuildingObstacle;

    struct District
    {
        const wchar_t *name;
        V center;
        std::vector<V> boundary;
        Color ground;
    };

    // Authored layout coordinates for future chunk generation. Runtime road
    // geometry is controlled by the actor; editing it does not rewrite the plan.
    struct Road
    {
        V a, b;
        float width;
        ActorId actor = 0;
        float surfaceY = .028f;
        Color color = {.43f, .44f, .41f, 1};
        bool visible = true;
    };

    struct FadeBuilding
    {
        size_t begin, end;
        V minimum, maximum;
        float opacity = 1.f, hold = 0.f;
    };

    struct ProjectedFace
    {
        std::array<Point, 3> points;
        std::array<float, 3> depth;
        Color color;
        float sortDepth;
        std::array<Color, 3> litColors;
        bool torchLit;
    };

    // Regular monster magic stones share red regardless of grade; special stones are separate items.
    static constexpr Color MagicStoneColor{.85f, .12f, .10f, 1};
    static std::uint32_t Hash(int value);
    static Color Tint(Color color, float amount);
    void Tri(V a, V b, V c, Color color, bool shade = true);
    void Quad(V a, V b, V c, V d, Color color, bool shade = true);
    void Box(V base, float width, float depth, float height, Color color, float angle = 0);
    void Cylinder(V base, float radius, float height, Color color, int segments = 32, float topRadius = -1);
    void House(V base, float width, float depth, float height, Color roof, float angle, float condition = 1.f);
    void Tower(V base, float width, float height);
    void Tree(V base, float height);
    void Arch(V base, float span, float height, float depth, float angle = 0);
    void Fountain(V base, float radius);
    void BuildCity();
    void BuildScaleStudy();
    void BuildStreetStudy();
    void BuildMarketStudy();
    void BuildMarketBlock();
    void BuildWorkshopBlock();
    void BuildServiceBlock();
    void BuildGuildBlock();
    void BuildExchangeBlock();
    void BuildBranchBlock();
    void BuildStationBlock();
    void BuildLogisticsBlock();
    void BuildTempleBlock();
    void BuildMageTowerBlock();
    void BuildLodgingBlock();
    void GuildBranchSign(V base, float angle = 0);
    bool m_lodgingStudy = false;
    void StationCarriage(V base, bool noble, float angle);
    void StationAttendant(V base, float angle, bool seated = false,
                          RafdoniaModels::LegacyNpc visualOccupation = RafdoniaModels::LegacyNpc::Guard);
    void PaveStudy(float x, float z, float width, float depth, float y, Color color, bool walkable = true);
    void MarketLamp(V base);
    std::vector<V> m_marketLamps;
    std::vector<ActorId> m_lampActors;
    void BuildLayoutStudy();
    void DefineDistrictBoundaries();
    void BuildDistrictPlan();
    void AppendDistrictPlan(int number, const District &district, bool connected);
    void DistrictPlanFocus(int view);
    void DrawDistrictPlanHud();

    struct PlanLot
    {
        const wchar_t *name;
        V center;
        std::array<V, 4> boundary;
        Color color;
        bool anchor, hasBranch;
    };

    std::vector<PlanLot> m_planLots;

    struct DistrictChunk
    {
        int district = CityDistricts::DefaultReturn;
        size_t lot = 0, faceBegin = 0, faceEnd = 0;
        size_t obstacleBegin = 0, obstacleEnd = 0, instanceBegin = 0, instanceEnd = 0;
        size_t fadeBegin = 0, fadeEnd = 0;
        size_t entryRoadBegin = 0, entryRoadEnd = 0;
        size_t generatedRoadBegin = 0, roadEnd = 0;
        size_t lampBegin = 0, lampEnd = 0, labelBegin = 0, labelEnd = 0;
        size_t bridgeBegin = 0, bridgeEnd = 0;
        V minimum{}, maximum{};
        bool detailed = false, loaded = false, active = false;
        ActorId actor = 0;
    };

    std::vector<DistrictChunk> m_worldChunks;
    std::vector<size_t> m_loadedChunkOrder;
    struct DistrictRuntime
    {
        size_t roadBegin = 0, roadEnd = 0;
        size_t groundFaceBegin = 0, groundFaceEnd = 0;
        V minimum{}, maximum{};
        V portal{}, arrival{}, exchange{};
        ActorId exchanger = 0;
    };
    std::array<DistrictRuntime, CityDistricts::Last> m_cityDistricts{};
    DistrictRuntime &CityDistrict(int id) { return m_cityDistricts[id - CityDistricts::First]; }
    const DistrictRuntime &CityDistrict(int id) const { return m_cityDistricts[id - CityDistricts::First]; }
    void ConnectDistrictRoads();
    void AddCityWall(V start, V end, float height);
    static constexpr float CityWallCellSize = 64.f;
    static constexpr int CityWallCells = static_cast<int>(2 * CityDistricts::WorldRadius / CityWallCellSize) + 3;
    static int CityWallCell(float coordinate);
    std::array<std::vector<size_t>, CityWallCells * CityWallCells> m_cityWallGrid;
    void UpdatePlayerDistrict();
    void ReclaimDistrictChunks();
    bool m_districtWorld = false;
    // Temporary review switch: false restores district-7 startup and normal square resets.
    static constexpr bool TempleReviewStart = false;
    int m_activeDistrict = 5;
    static constexpr float PlazaArrivalDepth = 9.f;
    V m_portalApproach{};
    struct DistrictBridge
    {
        V center;
        float angle, halfWidth, halfDeck, ramp, rise;
    };
    std::vector<DistrictBridge> m_districtBridges;
    void BuildRavigionPlaza();
    bool NearDimensionPortal() const;
    void TravelDistrict(int destination);
    bool m_crystalCave = false;
    using CaveFloor = LabyrinthExpedition::Floor;
    CaveFloor m_caveFloor = CaveFloor::CrystalCave;
    std::array<ActorId,4> m_descentPortalActors{};

    struct CaveChunk
    {
        ActorId actor = 0;
        int x = 0, z = 0;
    };

    std::vector<CaveChunk> m_caveChunks;
    std::unordered_set<uint64_t> m_fieldGeometryCells;
    CrystalCaveLayout m_caveLayout;

    struct CaveMonster
    {
        enum class State
        {
            Alert,
            Roam,
            Stalk,
            Scent,
            Chase,
            Hidden,
            Ambush,
            Return,
            Flee,
            Rally
        };
        ActorId actor = 0;
        CrystalCaveLayout::Spawn spawn{};
        LabyrinthModels::Monster visual = LabyrinthModels::Monster::Count;
        V position{};
        float heading = 0, timer = 0, stride = 0;
        bool active = false, moving = false;
        bool sleepRaider = false;
        std::optional<uint64_t> fieldCell;
        uint32_t summonedBy = 0;
        uint64_t explorerSummoner = 0; // Transient hit source for a hostile explorer's summoned ghoul.
        float summonUntil = 0;
        bool summonPending = false;
        size_t sleepTrap = static_cast<size_t>(-1); // Reusable trap slot for a goblin group leader or sleep raider.
        State state = State::Roam;
        V target{};
        float memory = 0, decision = 0, routeTimer = 0;
        float awareness = 0;
        int allies = 1, explorers = 0;
        std::vector<CrystalCaveLayout::Point> route;
        size_t waypoint = 0;
        uint64_t scentId = 0;
        CombatStats::Values stats{};
        int hp = 0;
        uint32_t generation = 0;
        double respawnMinute = -1;
        bool lootDropped = false;
        float essencePoison = 0, essenceBleedTick = 0;
        float essenceDisabledUntil = 0, essenceSilencedUntil = 0, essenceTauntedUntil = 0, essenceRevealedUntil = 0;
        bool essenceBreaksOnDamage = false, essenceCasting = false, essenceDecoyTarget = false;
        float nextMonsterAbility = 0;
        float essenceDefenseUntil = 0;
        float corrosionUntil = 0;
        float essenceHiddenUntil = 0;
        float afterimageUntil = 0;
        V afterimage{};
        float essenceLastHit = 0;
        float essenceRecovery = 0;
        int essenceBleedTicks = 0;
        V essenceTrackPosition{};
        float nextEssenceTrack = 0;
        uint64_t lastPlayerAttack = 0; // At most one hit per swing, not per frame.
        uint64_t companionTarget = 0;
        float companionSense = 0;
        int attackPhase = 0; // 0 idle, 1 windup, 2 recovery
        float attackTime = 0;
        float hitTime = 0;
        float nextPhysicalStagger = 0;
        V hitDirection{}; // Visual recoil and collision-checked knockback, away from the player.
        float hitStopTime = 0, feedbackDt = 0, knockbackTime = 0;
        bool knockbackThisFrame = false;
        float knockbackScale = 1.f;
        size_t deathDustSlot = 0;
        uint64_t deathDustToken = 0;

        MonsterJudgment::State judgment{};
        size_t groupBegin = 0, groupEnd = 0;
        unsigned observedDeaths = 0;
        float nextJudgment = 0, lastJudgment = 0, judgmentInterval = 0;
        float lastDanger = -100, fleeStarted = 0, nextEscape = 0;
        float partyThreatUntil = 0, nextPartySense = 0;
        V arrowEnd{};
        float arrowUntil = 0;
        float retreatReady = 0, rallyUntil = 0;
        float lastAllyDeath = -100;
        float nextGroupSample = 0;
        V dangerPosition{}, retreatOrigin{};
        uint64_t dangerNpc = 0;
        uint64_t judgmentCount = 0;
        bool judgmentDirty = false;

        float nextDirectCheck = 0;
        V directFrom{}, directTo{};
        bool directClear = false;

        float nextVisionRefresh = 0;
        V visionOrigin{};
        std::array<V, 48> visionEdges{};

        float nextAttackRangeRefresh = 0;
        int displayedAttackPhase = -1;
        V attackRangeOrigin{};
        std::array<V, MonsterAttack::RangeSegments + 1> attackRangeEdges{};
    };

    int m_cavePlayerHp = 100;
    bool m_debugInvulnerable = false;
    float m_caveInvulnerability = 0;
    float m_cavePlayerDisabledUntil = 0;
    float m_cavePlayerSilencedUntil = 0;
    bool m_cavePlayerBreakOnDamage = false;
    float m_playerAttackTime = 0;
    PlayerStatus::EquipmentKind m_playerAttackKind = PlayerStatus::EquipmentKind::None;
    float m_playerAttackHitStop = 0;
    bool m_playerAttackHitStopApplied = false; // At most one local pause per swing, even on multiple targets.
    uint64_t m_playerAttackId = 0;
    bool m_playerFriendlyFire = false;
    bool m_playerAttackPathReady = false;
    float m_playerAttackFrom = -1, m_playerAttackTo = -1;
    V m_playerHitDirection{}, m_playerDamagePosition{};
    float m_playerHitTime = 0, m_playerKnockbackTime = 0, m_playerDamageNumberTime = 0;
    int m_playerLastDamage = 0;
    bool m_playerKnockbackThisFrame = false;
    float m_playerKnockbackScale = 1.f, m_shieldResponseTime = 0;
    void ReceiveMonsterAttack(CaveMonster &monster, bool parryable = true, bool inflictsAilments = true);
    void ApplyPlayerAilments(const CaveMonster &monster);
    void UpdatePlayerAilments(float dt);
    struct CaveTrap
    {
        size_t owner;
        V position;
        bool triggered = false;
        std::optional<uint64_t> fieldCell;
        bool spotted = false;
    };
    std::vector<CaveTrap> m_caveTraps;
    std::unordered_map<uint64_t, std::vector<size_t>> m_caveTrapGrid;
    void CreateCaveTraps();
    size_t AddCaveTrap(size_t owner, size_t reuse = static_cast<size_t>(-1));
    size_t RegisterCaveTrap(CaveTrap trap, size_t reuse = static_cast<size_t>(-1));
    void UpdateCaveTraps(V from, V to);
    void BuildCaveTraps();
    float TorchIllumination(float x, float z) const;
    void EquipInventoryItem(bool remove);
    void DrawShieldDefenseRange();
    void DrawShieldHud();
    void StartPlayerHitResponse(const CaveMonster &monster, int damage);
    void UpdatePlayerHitResponse(float dt);
    void ClearPlayerHitResponse();
    void DrawPlayerHitHud();
    void BeginPlayerSleep();
    void WakePlayer(const wchar_t *reason, bool resumeRest = false);
    void UpdateSleepAmbush();
    float m_playerSleepBlend = 0;
    PlayerSleep::Ambush m_sleepAmbush;
    uint32_t m_sleepSpawnSerial = 0;
    ActorTransform m_playerAttackEquipmentTransform{};
    PlayerAttack::Path m_playerAttackPath{};
    PlayerAttack::Path m_playerPreviousAttackPath{};
    PlayerAttack::Path m_playerLocalAttackPath{};
    std::array<float, 4> m_localAttackMovement{};
    PlayerStatus::EquipmentKind m_localAttackKind = PlayerStatus::EquipmentKind::None;
    std::array<PlayerAttack::Vec, PlayerAttack::CloseSteps + 1> m_playerAttackCloseEdges{};
    PlayerAttack::Vec m_playerAttackMinimum{}, m_playerAttackMaximum{};
    void CancelPlayerAttack();
    void BuildPlayerAttackPath();
    bool PlayerAttackTransformCurrent() const;
    void UpdatePlayerAttackSweep(float previousRemaining);
    bool CavePlayerAttackHits(const CaveMonster &monster, V &contact, float bodyRadius = 0, float bodyHeight = 0,
                              bool *outerThird = nullptr) const;
    void DrawPlayerAttackTrail();
    struct CaveHitEffect
    {
        V position{}, direction{};
        float remaining = 0;
        uint32_t seed = 0;
    };
    std::array<CaveHitEffect, HitFeedback::EffectCapacity> m_caveHitEffects{};
    size_t m_caveHitCursor = 0;
    void StartCaveHitFeedback(CaveMonster &monster, V contact, bool playerHit = true);
    void UpdateCaveHitFeedback(float dt);
    void UpdateCaveKnockback(CaveMonster &monster, float dt);
    void ClearCaveHitFeedback();
    void DrawCaveHitEffects();
    struct CaveDeathDust
    {
        V position{}, direction{};
        std::array<V, HitFeedback::DeathDustParticles> origins{};
        float remaining = 0;
        uint32_t seed = 0;
        uint64_t token = 0;
        bool captured = false;
    };
    std::array<CaveDeathDust, HitFeedback::DeathDustCapacity> m_caveDeathDust{};
    size_t m_caveDeathDustCursor = 0;
    uint64_t m_caveDeathDustToken = 0;
    void StartCaveDeathDust(CaveMonster &monster);
    void CaptureCaveDeathDust(const CaveMonster &monster, size_t begin, size_t end);
    void DrawCaveDeathDust();
    struct CaveLoot
    {
        V position{};
        MagicStoneItem item{};
        float delay = 0;
        bool dropped = false, collected = false;
        uint64_t count = 1;
    };

    // Independent bounded ground piles; respawning actors never overwrite old rewards.
    std::vector<CaveLoot> m_caveLoot;
    struct CaveExplorer;
    static constexpr size_t ExplorerStoneCapacity = 128;
    static constexpr float CaveCorpseReach = 2.5f;
    void DropCaveMagicStone(CaveMonster &monster, CaveExplorer *collector = nullptr);
    void FinishCaveMonsterDeath(CaveMonster &monster, bool playerKill, CaveExplorer *collector = nullptr);
    void UpdateCaveRespawns();
    size_t m_caveRespawnCursor = 0;
    uint64_t m_caveRespawnCount = 0;
    struct CaveExplorer
    {
        bool assaultConversation = false, assaultDefender = false;
        enum class Skill { None, IceSpear, BladeStorm, Corrosion, Heal, Purify, Ward, Reinforce, GoblinTrap, Summon };
        struct Gear { PlayerStatus::GearId id; float durability; };
        struct Pack
        {
            std::vector<Gear> gear;
            std::array<unsigned, TownGoods::Catalog.size()> goods{};
            std::vector<MagicStoneItem> magicStones;
            bool Empty() const;
        } pack;
        NpcState profile;
        CombatStats::Values stats{};
        V position{};
        int hp = 0;
        NightCompanion::Relation relation;
        PlayerStamina::State stamina;
        CaveFloor floor = CaveFloor::CrystalCave;
        bool waitingProtected = true, hostile = false, returning = false, raider = false;
        unsigned guildPartySlot = 0;
        V home{}, goal{};
        std::vector<CrystalCaveLayout::Point> route;
        size_t waypoint = 0;
        float routeAfter = 0, sleepBlend = 0, attackTime = 0, hitTime = 0;
        float guardFlash = 0, coverAfter = 0, arrowFlash = 0;
        Skill skill = Skill::None, skillEffect = Skill::None;
        uint64_t skillTarget = 0;
        uint32_t attackSpawn = 0, attackGeneration = 0;
        V skillPoint{};
        float reserves = 100, skillReady = 0, skillEffectTime = 0, wardTime = 0, scoutAfter = 0;
        float reinforceTime = 0;
        struct Summon
        {
            V position{};
            float remaining = 0, strikeAfter = 0, heading = 0;
            int hp = 0;
            uint64_t lastPlayerAttack = 0;
        } summon;
        V essenceTrap{};
        float essenceTrapTime = 0;
        V attackAim{}, arrowEnd{};
        int attackPhase = 0;
        bool attackRanged = false, spiritShot = false;
        size_t attackTarget = static_cast<size_t>(-1);
        size_t preyTarget = static_cast<size_t>(-1);
        uint64_t preyNpc = 0, attackNpc = 0;
        float senseAfter = 0;
        bool followingPlayer = false;
        V lastSeenPlayer{};
        float chaseMemory = 0;
        uint64_t corpseTarget = 0;
        float corpseSearchAfter = 0;
        uint64_t lastPlayerAttack = 0;
        float essencePoison = 0, essenceDisabledUntil = 0;
        bool essenceBreaksOnDamage = false;
        int essenceBleedTicks = 0;
        float essenceBleedTick = 0;
    };
    struct ExplorerCombatStyle
    {
        PlayerStatus::GearId weapon;
        CombatModels::Id mesh;
        MonsterAttack::Profile attack;
        float startRange, holdRange, movement;
    };
    static const ExplorerCombatStyle &ExplorerStyle(NpcCombatRole role);
    bool BeginExplorerSkill(CaveExplorer &npc, size_t monster, uint64_t hostile, V target);
    bool AdvanceExplorerSkill(CaveExplorer &npc, float dt);
    static const wchar_t *ExplorerSkillName(CaveExplorer::Skill skill);
    void UpdateExplorerTalent(CaveExplorer &npc, float dt);
    bool ExplorerShotClear(const CaveExplorer &npc, V target) const;
    void DrawExplorerCombatEffects(const CaveExplorer &npc);
    void BuildExplorerSkillAssets();
    bool BuildCombatProp(CombatModels::Id id, V origin, float yaw, float scale = 1.f, float alpha = 1.f);
    void BuildArrowFlight(CombatModels::Id id, V start, V end, float progress, float scale);
    void ScoutNearbyTraps(const CaveExplorer &npc);
    void DrawCaveGuideHint();
    bool ExplorerAttackTargetValid(const CaveExplorer &npc) const;
    void HitMonsterByExplorer(CaveExplorer &npc, CaveMonster &monster, int damage);
    void HitExplorerSummon(CaveExplorer &npc, int damage);
    bool TryExplorerSummonCover(const CaveMonster &monster, V protectedPosition);
    float m_cavePlayerWard = 0;
    std::vector<CaveExplorer> m_caveExplorers;
    size_t m_visibleCaveExplorers = 0;
    float m_caveExplorerMs = 0;
    unsigned m_caveExplorerPaths = 0;
    void CreateCaveExplorers(const std::vector<NpcState> &profiles, const std::vector<V> &partySpawns);
    static constexpr size_t GuildCompanionLimit = 4;
    static constexpr StoneAmount GuildBondPricePerExplorer = 7500;
    std::vector<NpcState> m_guildPartyCandidates, m_guildPartyMembers;
    size_t m_guildApplicantPage = 0;
    double m_guildBondUntil = -1;
    float m_guildCastGlow = 0;
    bool m_guildPartyDialogue = false;
    bool m_guildRankDialogue = false;
    bool m_guildInvestigationDialogue = false;
    size_t m_guildCase = 0;
    bool GuildInvestigationKey(unsigned char key);
    void ShowGuildCase();
    void UpdateGuildInvestigations();
    int m_explorerRank = 9;
    bool m_reachedSecondFloor = false, m_survivedSecondFloor = false;
    bool GuildPromotionEligible() const;
    void ApplyGuildPromotion();
    bool GuildBondActive() const { return m_guildBondUntil > m_gameMinutes; }
    void OpenGuildParty(const NpcState &clerk);
    bool GuildPartyKey(unsigned char key);
    bool GuildPartyClick(int x, int y);
    void DrawGuildPartyDialogue(float scale, float panelY);
    void DrawGuildPartyHud();
    void UpdateGuildBond(float dt);
    void ClearGuildParty();
    std::vector<V> GuildPartySpawns(V entry) const;
    void UpdateCaveExplorers(float dt);
    void DrawCaveExplorers();
    bool CaveExplorerNearby(V position, float radius) const;
    size_t NearbyCaveCorpse(V position, float reach = CaveCorpseReach, const CaveExplorer *looter = nullptr) const;
    void CollectCaveCorpse(CaveExplorer &corpse);
    bool UpdateRaiderLoot(CaveExplorer &npc, V &target, float dt);
    std::unordered_map<uint64_t,CaveExplorer> m_caveExplorerMemory;
    std::vector<NpcState> m_caveReturnees;
    struct CaveAssault
    {
        uint64_t victim;
        std::vector<uint64_t> eyewitnesses;
        std::vector<uint64_t> accomplices;
    };
    std::vector<CaveAssault> m_caveAssaults;
    void RecordCaveAssault(const CaveExplorer &victim);
    void RecordCaveAssaultAid(CaveExplorer &ally, const CaveExplorer &victim);
    size_t ReportCaveAssaults();
    struct CityGuard { V position{}; float yaw = 0, attack = 0; bool present = false; };
    std::array<CityGuard,3> m_cityGuards{};
    bool m_cityExecution = false;
    void UpdateCityGuards(float dt);
    void BuildCityGuards();
    NightCompanion::Contract m_night;
    struct NightEvent { uint64_t sequence; double minute; uint64_t npc; std::wstring text; };
    std::vector<NightEvent> m_nightEvents;
    uint64_t m_nightSequence = 0;
    V m_nightPlayerBed{}, m_nightNpcBed{};
    bool m_nightThreat = false, m_nightForceSleep = false;
    float m_nightSenseAfter = 0, m_nightPathAfter = 0;
    enum class NightDialogueStep { Choices, ConfirmProposal, ConfirmEnd, Accepted };
    enum class NightLine { Reassurance, Resting, RestOffer, RefusalCooldown, ProposalTerms, Refused, Accepted, ConfirmEnd };
    static const wchar_t *NightSpeech(const NpcState &npc, NightLine line);
    NightDialogueStep m_nightDialogueStep = NightDialogueStep::Choices;
    float m_nightForceUntil = 0;
    bool m_nightTestMode = false;
    CaveExplorer *NightPartner();
    const CaveExplorer *NightPartner() const;
    bool HasCaveGuildParty() const;
    void BeginGuildRest(const CaveExplorer &npc, bool playerFirst);
    CaveExplorer *FindCaveExplorer(uint64_t identity);
    void SaveCaveExplorers(const std::vector<CaveExplorer> &explorers);
    void RestoreCaveCorpses();
    void NightEventLog(const std::wstring &text, uint64_t identity = 0);
    void EndNightContract(const wchar_t *reason, bool friendly = true, bool wakePlayer = true);
    void NightRelation(CaveExplorer &npc, int affection, int trust);
    bool NightDanger();
    bool SleepThreatAt(V position) const;
    float m_caveMovementScale = 1.f;
    float m_companionMoveBudget = 0;
    std::array<V,192> m_caveFollowTrail{};
    size_t m_caveFollowCount = 0;
    V CaveFollowerTarget(float gap, V follower, bool reconnect) const;
    void PrepareNightFrame(float dt, bool input);
    double NightMinutes(float dt) const;
    void AdvanceNightTime(double minutes);
    void UpdateNightCompanion(float dt);
    bool MoveNightActor(V &position, V target, float distance, std::vector<CrystalCaveLayout::Point> &route,
                        size_t &waypoint, float &after, float dt, float stop = .4f, float searchInterval = .5f,
                        bool followMovingTarget = false);
    bool ThinkNightTarget(CaveMonster &monster, float dt, int &routeBudget);
    size_t FindGuildPartyThreat() const;
    void MarkGuildPartyThreat(CaveMonster &monster);
    void SenseGuildPartyThreat(CaveMonster &monster, int &sightBudget);
    bool NightCommand(int command);
    bool NightDialogueKey(unsigned char key);
    bool NightDialogueClick(int x, int y);
    unsigned NightDialogueOptions(const CaveExplorer &npc) const;
    void NightDialogueHelp(const CaveExplorer &npc);
    void DrawNightDialogue(float u, float y);
    void DrawNightHud();
    void BeginNightRest(bool playerFirst, bool agreed = false);
    void StopNightRest(const wchar_t *reason);
    void UpdateNightSleep();
    bool NightSleepKey();
    void HitNightNpc(CaveExplorer &npc, int damage, bool player, const V *attacker = nullptr);
    void HitNightPlayer(CaveExplorer &npc, bool ranged);
    bool TryCaveGuardianCover(const CaveMonster &monster, V protectedPosition, const CaveExplorer *protectedNpc = nullptr);
    bool StepExplorerAroundEnemy(CaveExplorer &npc, V enemy, float distance, bool retreat);
    void UpdateCaveLoot(float dt);
    size_t NearestCaveLoot() const;
    void CollectCaveLoot();
    void BuildCaveLoot();
    void DrawCaveMonsterAttackRanges();
    void UpdateCaveCombat(float dt);
    static MonsterAttack::Profile CaveAttackProfile(const CaveMonster &monster);
    int MitigateCaveMonsterDamage(CaveMonster &monster, int damage, V source, bool melee);
    void DamageCaveMonster(CaveMonster &monster, int damage, V contact);
    void EvaluateCaveJudgment(CaveMonster &monster);
    void ObserveCaveDeath(CaveMonster &observer, size_t victim);
    void NoteCaveHit(CaveMonster &monster, int damage, V danger, uint64_t attacker);
    void StartCaveRetreat(CaveMonster &monster);
    void UpdateCaveRetreat(CaveMonster &monster, int &sightBudget);
    void SelectCaveEscape(CaveMonster &monster, int &routeBudget);
    float m_caveAiTime = 0;

    struct CaveScent
    {
        V position{};
        float age = 0;
        uint64_t id = 0;
    };

    std::vector<CaveScent> m_caveScents;
    uint64_t m_caveScentId = 0;
    V m_caveLastPlayer{};
    bool m_caveHasPlayerSample = false;
    float m_caveNoiseRadius = 0;
    void ThinkCaveMonster(CaveMonster &monster, float dt, int &routeBudget, int &sightBudget);
    const wchar_t *CaveMonsterStateName(const CaveMonster &monster) const;
    bool CaveInVision(const CaveMonster &monster, V target, bool playerTarget = false,
                      bool ignoreArcherStealth = false) const;
    void BuildCaveVision();
    bool m_showCaveVision = true;

    std::vector<CaveMonster> m_caveMonsters;
    struct SecondFloorSite
    {
        CrystalCaveLayout::Point anchor{};
        struct Member
        {
            CrystalCaveLayout::Point home;
            uint32_t id = 0, generation = 0;
            int hp = -1;
            double respawnMinute = -1;
        };
        std::vector<Member> members;
    };
    std::unordered_map<uint64_t,SecondFloorSite> m_fieldSites;
    std::unordered_set<uint64_t> m_fieldTriggeredTraps, m_fieldSpottedTraps;
    std::optional<uint64_t> m_fieldPopulationCenter;
    unsigned m_fieldPopulationDay = 0;
    uint32_t m_nextFieldMonsterId = 10000;
    uint32_t m_nextSummonedMonsterId = 0x40000000u;
    void UpdateSecondFloorPopulation();
    static CaveMonster MakeCaveMonster(const CrystalCaveLayout::Spawn &spawn, LabyrinthModels::Monster visual,
                                      bool secondFloor = false);
    struct GroundEssence { V position; Essence::Kind kind; uint64_t id; float expires; };
    struct StoredCaveFloor
    {
        CrystalCaveLayout layout;
        std::vector<CaveMonster> monsters;
        std::vector<CaveExplorer> explorers;
        std::vector<CaveLoot> loot;
        std::vector<GroundEssence> essences;
        std::optional<V> essenceTrap;
        std::vector<CaveTrap> traps;
        std::unordered_map<uint64_t, std::vector<size_t>> trapGrid;
        size_t respawnCursor = 0;
        float aiTime = 0;
    };
    std::optional<StoredCaveFloor> m_inactiveCaveFloor;
    struct EssenceTrack { V position{}; float expires = 0; };
    inline static constexpr char EssenceSlotKeys[] = {'1', '2', '3', '4'};
    inline static constexpr const wchar_t *EssenceSlotLabels[] = {L"1", L"2", L"3", L"Ctrl+4"};
    static_assert(sizeof(EssenceSlotKeys) == PlayerProgression::MaxLevel);
    std::array<const Essence::Definition *, PlayerProgression::MaxLevel> m_absorbedEssences{};
    float m_spentSoul = 0;
    std::vector<GroundEssence> m_groundEssences;
    std::array<EssenceTrack, 128> m_essenceTracks{};
    size_t m_essenceTrackCursor = 0;
    uint64_t m_groundEssenceId = 0, m_inspectedEssence = 0;
    float m_essenceTime = 0, m_camouflageStarted = 0, m_essenceDashRemaining = 0;
    Essence::Kind m_essenceDashKind = Essence::Kind::Count;
    bool m_essenceCamouflaged = false;
    float m_essenceStealthNoticeAt = 0;
    std::optional<V> m_essenceTrap;
    V m_triggeredEssenceTrap{};
    float m_triggeredEssenceTrapUntil = 0;
    V m_essenceDashDirection{};
    enum class EssenceFx { Ring, Slash, Wave, Sand };
    struct EssenceCue
    {
        V position{};
        float start = 0, radius = 0, heading = 0;
        EssenceFx shape = EssenceFx::Ring;
        bool impact = false;
    };
    struct CaveEssenceEffects
    {
        float readyAt = 0;
        float activeUntil = 0, stationarySince = -1, lastHurt = 0, healing = 0, nextScent = 0;
        float straightRun = 0, feedbackUntil = 0;
        V runDirection{}, decoy{};
        std::array<EssenceCue,8> cues{};
        size_t cueCursor = 0;
        bool runCharged = false, braced = false;
        uint32_t comboId = 0, comboGeneration = 0;
        int comboHits = 0;
        bool comboIsNpc = false, scentIsNpc = false;
        uint64_t comboNpc = 0, scentId = 0;
        uint32_t scentGeneration = 0;
        std::array<EssenceTrack, 16> signs{};
        size_t signCount = 0, scentCursor = 0;
        struct Summon
        {
            V position{};
            float nextSense = 0, nextStrike = 0, heading = 0, stride = 0;
            size_t target = static_cast<size_t>(-1);
            uint32_t targetGeneration = 0;
            bool moving = false;
        };
        std::array<Summon, 2> ghouls{};
        float summonExpires = 0;
    };
    std::array<CaveEssenceEffects, static_cast<size_t>(Essence::Kind::Count)> m_caveEssenceEffects{};
    struct CaveBowShot
    {
        V start{}, end{};
        float readyAt = 0, visibleUntil = 0, motionUntil = 0;
    } m_caveBowShot;
    CaveEssenceEffects &EssenceEffects(Essence::Kind kind) { return m_caveEssenceEffects[static_cast<size_t>(kind)]; }
    const CaveEssenceEffects &EssenceEffects(Essence::Kind kind) const { return m_caveEssenceEffects[static_cast<size_t>(kind)]; }
    size_t AbsorbedEssenceCount() const;
    size_t EssenceCapacity() const;
    void ApplyEssenceStats();
    bool HasEssence(Essence::Kind kind) const;
    void ResetCaveEssenceEffects(bool keepCooldown = false);
    void ShowEssenceEffect(Essence::Kind kind, V position, float radius, EssenceFx shape = EssenceFx::Ring, bool impact = false);
    void BuildEssenceCues();
    void BuildEssenceCues(Essence::Kind kind);
    bool UseFieldEssenceSkill(Essence::Kind kind, V forward, std::wstring &result);
    bool CaveCombatSight(V from, V to) const;
    bool ArcherStealthActive() const;
    float EssenceSightScale(bool playerTarget) const;
    bool ArcherHiddenFrom(const CaveMonster &monster) const;
    bool CaveArcherConcealed(const CaveMonster &monster) const;
    void PushCaveSandTarget(V &position, V source, float radius) const;
    void UpdateFieldEssence(float dt);
    void UpdateFieldEssence(Essence::Kind kind, float dt);
    void DrawFieldEssenceHud();
    void BuildFieldEssenceEffects();
    CaveMonster *FindEssenceMonster(V origin, V forward, float range, float cone);
    int EssenceMeleeDamage(int damage, bool outerThird, bool unaware, uint32_t monsterId, uint32_t generation,
                          uint64_t npcId);
    int EssenceIncomingDamage(int damage);
    bool TryEssenceParry(CaveMonster &attacker);
    bool TryEssenceCover(CaveExplorer &target, CaveMonster &attacker);
    bool TryCaveBowShot();
    void PlayCaveBansheeWail();
    bool HitEssenceCharge(V before, V after);
    bool CavePlayerActionBlocked() const;
    void ResolveCaveMonsterAbility(CaveMonster &monster, CaveExplorer *target);
    MonsterAttack::Profile CaveMonsterAbilityProfile(const CaveMonster &monster) const;
    void UpdateCaveMonsterSummons();
    void ApplyFieldEssenceOnHit(CaveMonster &monster);
    void OnEssenceKill();
    void OnCaveMonsterDamaged(CaveMonster &monster);
    void StartCaveMonsterAbility(CaveMonster &monster);
    void DrawEssenceSign(V position, const wchar_t *label, Color color);
    void SetEssence(size_t slot, const Essence::Definition *essence);
    void ResetCaveEssence();
    void DropCaveEssence(const CaveMonster &monster);
    const GroundEssence *NearbyCaveEssence() const;
    void InspectCaveEssence();
    bool CanUseEssence() const;
    bool CanUseEssenceControls() const;
    float CurrentSoul() const;
    void UseEssenceSkill(size_t slot);
    void EndEssenceCamouflage();
    bool EssenceHides(V target) const;
    bool EssenceStealthActive() const;
    float EssencePlayerOpacity() const;
    void AdvanceEssence(float dt);
    void ApplyEssenceOnHit(CaveMonster &monster);
    bool ApplyEssencePoison(CaveMonster &monster);
    bool ApplyEssenceBleed(CaveMonster &monster);
    void AdvanceMonsterEssence(CaveMonster &monster, float dt);
    void UpdateMonsterEssenceTrail(CaveMonster &monster, V before);
    void BuildCaveEssences();
    bool DrawCaveScentSignals();
    void DrawCaveEssenceHud();
    void DrawEssenceSlotHud(const Essence::Definition &essence, size_t slot, float line, float width);
    int m_caveTestRegion = -1;
    void UpdateCaveMonsters(float dt);
    void BuildCaveMonsters();
    void CycleCaveTestRegion();
    bool m_caveMapOpen = false;
    float m_caveMapZoom = 1.f;
    CrystalCaveLayout::Point m_caveMapCenter{};
    bool m_caveMapDirty = true;
    int m_caveMapResolution = 0;

    struct CaveMapSpan
    {
        int x, z, length;
        int terrain;
    };

    std::vector<CaveMapSpan> m_caveMapSpans;
    std::vector<CrystalCaveLayout::Landmark> m_caveMapLandmarks;
    std::unordered_map<uint64_t,uint64_t> m_secondFloorSurveyTiles;
    std::optional<uint64_t> m_secondFloorSurveyCenter;
    std::array<bool,4> m_secondFloorKnownPortals{};
    void DiscoverSecondFloor();
    bool SecondFloorExplored(float x, float z) const;
    void BuildCaveMap(CrystalCaveLayout::Point center, float meters);
    void DrawCaveMap();
    int m_caveBuiltChunks = 0;
    void ClearCaveGeometry();
    static std::vector<CaveMonster> MakeCaveMonsters(const CrystalCaveLayout &layout);
    int NearbyCavePortal() const;
    void ChangeCaveFloor();
    void UpdateCaveFloorClosure(double previousMinute);
    void EnterCrystalCave();
    void ReturnFromCrystalCave();
    void RestoreReturnCheckpoint(const CitySave::State &checkpoint);
    bool m_returnCheckpointReady = false;
    enum class SceneTransition { None, CaveReturn, CaveFloorChange, Lodging };
    static constexpr float SceneFadeOut = .55f, SceneReveal = .95f, SceneTransitionEnd = 1.8f;
    SceneTransition m_sceneTransition = SceneTransition::None;
    float m_sceneTransitionTime = 0;
    double m_lodgingWakeMinute = 0;
    int m_lodgingPrice = 0;
    void BeginSceneTransition(SceneTransition transition);
    void UpdateSceneTransition(float dt);
    void DrawSceneTransition();
    double m_caveStartedAt = 0., m_caveClosesAt = 0.;
    int m_caveReturnDistrict = CityDistricts::DefaultReturn;
    size_t m_caveStonesCollected = 0;
    size_t m_caveClockSetting = 0;
    bool CaveClockAccelerated() const { return m_crystalCave && m_caveClockSetting != 0; }
    bool PreservePlayerResources() const { return m_debugInvulnerable || CaveClockAccelerated(); }
    void UpdateCaveChunks();
    void BuildCaveChunk(CaveChunk &chunk);
    static const wchar_t *CaveMonsterName(const CaveMonster &monster);
    bool PlaceLabyrinthProp(LabyrinthModels::Prop id, V base, V size, float angle, Color light);
    void DrawLabyrinthSky();
    void CaveFocus(int view);
    void DrawCaveHud();
    bool CaveGround(float x, float z) const;
    void PortalVisual(V position);

    struct DistrictCore
    {
        V origin{}, offset{}, half{}, review{};
        std::array<V, 2> exits{};
        float exitWidth = 12;
        bool hasBranch = false, exitsAlongZ = false;
    };

    bool DistrictCoreLayout(size_t index, DistrictCore &core, bool cameraFacing = false) const;
    static float DistrictLayoutAngle(const std::array<V, 4> &boundary);
    void OrientDistrictFrontages(size_t instanceBegin, size_t labelBegin, float blockAngle);
    void VisitDistrictCore(size_t lot);
    float DistrictCoreScale(size_t index, const DistrictCore &core) const;
    void BuildDistrictLandmark(size_t lot);
    size_t m_reviewCore = 0;
    void LoadDistrictChunk(size_t index);
    void FillDistrictChunk(size_t index);
    void DressDistrictChunk(size_t index);
    void FillInteriorProps(size_t index);

    void BuildBlockNpcs(size_t index);
    void UpdateNpcs(float dt);
    std::vector<NpcCollisionBody> NpcBodies(bool includePlayer) const;
    bool NpcPlayerClear(V from, V to, float radius, float height) const;
    bool NpcStreetClear(const NpcState &npc, ActorVector from, ActorVector to, bool allowEscape = false) const;
    bool NpcBlockSegmentClear(size_t block, ActorVector from, ActorVector to,
                              float margin, float height, bool allowEscape = false) const;
    void DrawNpcs();
    void DrawNpcHud();

    bool CanTalkTo(const NpcState &npc) const;
    bool ClearInteractionPath(V target) const;
    void UpdateNpcInteraction();
    void DrawInteractionHud();
    ActorId m_nearbyNpc = 0, m_dialogueNpc = 0;
    int m_dialoguePage = 0;
    std::wstring m_dialogueRole, m_dialogueText;
    enum class TownService { None, Shop, Repair, Lodging, Meals, EssenceRemoval };
    TownService m_townService = TownService::None;
    ShopKind m_serviceShop = ShopKind::None;
    int m_serviceSelection = -1;
    int m_servicePage = 0;
    std::uint64_t m_serviceInstance = 0;
    bool m_serviceSelling = false;
    float m_townMealTime = 0;
    std::wstring m_serviceResult;
    bool TownServiceAvailable() const;
    void ConfirmTownService();
    void DrawTownService();
    void UseInventoryGood(TownGoods::Id id);
    struct UiItem
    {
        TownGoods::Id good = TownGoods::Id::Count;
        PlayerStatus::GearId gear = PlayerStatus::GearId::Count;
        std::uint64_t instance = 0;
        int stoneGrade = 0;
    };
    std::vector<UiItem> TownServiceOffers() const;
    std::vector<UiItem> InventoryItems() const;
    void SelectServiceItem(int index);
    void ChangeServicePage(int direction);
    int m_inventoryPage = 0;
    std::uint64_t m_selectedEquipment = 0;
    float m_playerSpeedMultiplier = 1.f;

    struct TransportStop
    {
        size_t lot = 0;
        ActorId actor = 0;
        V center{}, boarding{};
    };

    using TransportStops = std::array<TransportStop, 5>;
    std::array<TransportStops, CityDistricts::Last> m_cityTransportStops{};
    TransportStops &DistrictStops() { return m_cityTransportStops[m_activeDistrict - CityDistricts::First]; }
    const TransportStops &DistrictStops() const { return m_cityTransportStops[m_activeDistrict - CityDistricts::First]; }
    int m_transportMenu = -1, m_transportDestination = -1;
    int m_districtCarriagePage = -1;
    std::wstring m_transportMessage;

    void BuildTransportStop(size_t index);
    bool TransportReserved(V point, float radius) const;
    int NearbyTransport() const;
    void UpdateTransport();
    void TravelToStop(int destination);
    void DrawTransportHud();

    PlayerInventory m_inventory;
    PlayerStatus::Stats m_playerStats;
    unsigned m_playerExperience = 0;
    std::array<bool, static_cast<size_t>(Essence::Kind::Count)> m_firstMonsterKills{};
    void GainPlayerExperience(unsigned amount, const std::wstring &reason);
    void ApplyPlayerLevelStats();
    ExchangePolicy m_exchangePolicy;
    SystemMessageLog m_systemMessages;
    bool m_inventoryOpen = false, m_exchangeOpen = false;
    int m_exchangeGrade = 0;
    int m_statusGroup = -1, m_statusScroll = 0;
    ActorId m_exchangeActor = 0;
    V m_exchangeApproach{};
    std::wstring m_exchangeResult;

    bool NearExchange() const;
    void UpdateEconomy(float dt);
    void ConfirmExchange();
    void DrawEconomyHud();
    void DrawInventoryStatus();
    void DrawInventoryTooltip();
    void DrawInventoryItem(const InventoryUi::Layout &layout, InventoryUi::Rect cell, const UiItem &item,
                           bool stock = false);
    void DrawItemTooltip(const UiItem &item, const std::wstring &action);
    const wchar_t *InventoryItemImage(const UiItem &item, bool stock = false) const;
    void DrawUiTooltip(const std::vector<std::wstring> &lines, const wchar_t *icon = nullptr);
    void DrawStaminaTooltip();
    static InventoryUi::Rect InfoStaminaBar() { return {374, 215, 234, 16}; }
    struct UiStatusIcon { const wchar_t *path; std::wstring label; std::vector<std::wstring> description; };
    static constexpr float InfoStatusX = 374, InfoStatusY = 253, InfoStatusSize = 32;
    static constexpr float HudStatusX = 36, HudStatusY = CaveHud::StatusY, HudStatusSize = 36;
    static InventoryUi::Rect UiStatusBounds(float x, float y, float size, size_t index);
    std::vector<UiStatusIcon> UiStatusIcons() const;
    void DrawUiStatusIcons(float x, float y, float size);
    bool DrawUiStatusTooltip(float x, float y, float size);
    void SelectStatusGroup(int group);
    void DrawSystemMessages();

    struct NpcBlock
    {
        std::vector<NpcNavNode> graph;
        std::vector<size_t> streets;
        std::vector<NpcVisitPoint> visits;
        std::vector<Road> roads;
        std::vector<V> boundary;
        std::vector<NpcWalkArea> paving;
        size_t serviceExpected = 0, servicePlaced = 0, connectedAreas = 0;
    };

    std::vector<NpcBlock> m_npcBlocks;
    std::vector<NpcState> m_npcs;
    struct CityNpcMemory
    {
        std::array<NpcRumorKnowledge, 4> rumors{};
        double playerNewsAfter = 0;
        unsigned greetings = 0;
    };
    std::unordered_map<std::uint64_t, CityNpcMemory> m_cityNpcMemory;
    void RememberCityNpc(const NpcState &npc);
    NpcNameRegistry m_npcNames; // Keep across ResetActors: identities/names survive district reloads in this run.
    NpcSocialLedger m_npcSocial;
    WorldHistory m_worldHistory; // Run state, deliberately not reset with scene actors.
    std::uint64_t m_newsLastEvent = 0;
    size_t m_newsNpcCursor = 0;
    float m_newsDelay = 0;
    void UpdateWorldNews(float dt);
    struct MonitoredService { NpcState profile; std::wstring job; };
    std::vector<MonitoredService> m_monitoredServices; // Authored drivers/ticket clerks, not added to crowd AI.
    std::shared_ptr<MonitorExport> m_monitorExport;
    double m_monitorClock = 0;
    float m_monitorDelay = 0, m_monitorCostMs = 0;
    std::uint64_t m_monitorSequence = 0, m_monitorEpoch = 0;
    std::string m_monitorSession;
    void ResetMonitor();
    void UpdateMonitor(float dt);
    void RegisterMonitoredServices(size_t block);
    double m_gameMinutes = 6 * 60 + 50;
    static constexpr std::array<int, 6> ClockRates{1, 5, 20, 60, 120, 240};
    size_t m_cityClockSetting = 0;
    bool ClockButtonVisible() const;
    InventoryUi::Rect ClockButtonRect() const;
    bool ClockButtonClick(int x, int y);
    void DrawClockButton();
    InventoryUi::Rect FieldToolsHudRect() const;
    void DrawFieldToolsHud();
    bool m_npcPaused = false;
    size_t m_visibleNpcs = 0;
    NpcCollisionGrid m_npcCollisionGrid;
    size_t m_npcUpdateCursor = 0, m_npcPathSearches = 0, m_npcSocialChecks = 0, m_npcDecisions = 0;
    float m_npcUpdateMs = 0;
    bool m_npcSocialTest = false;
    size_t m_npcChatEvents = 0;
    ActorId m_npcObserved = 0;

    void UpdateDistrictChunks();
    void DistrictWorldFocus(int view);
    void DrawDistrictWorldHud();
    void DistrictLink(V a, V b, float width);
    void RoadStrip(const std::vector<V> &path, float width, float y, Color color, bool visible = true,
                   bool sidewalks = false);
    void RoadJunctions(size_t firstRoad);
    bool m_districtPlan = false, m_planRoads = true;
    void LayoutFocus(int view);
    void DrawLayoutHud();
    void StreetBuilding(V center, int side, int variant, float angle = 0, V stretch = {1, 1, 1},
                        BuildingUse use = BuildingUse::Unassigned);
    void PlaceBuilding(const BuildingPlacement &placement);
    bool DrawRafdoniaBuilding(const BuildingPlacement &placement, float opacity);
    void DrawRafdoniaGeometry(size_t model, const RafdoniaAsset &asset,
                               const BuildingPlacement &placement, float opacity);
    bool PlaceRafdoniaProp(RafdoniaModels::Environment asset, V base, V size, float angle = 0,
                           Color light = {1, 1, 1, 1});
    bool PlaceRemaining(RemainingModels::Asset asset, V origin, V scale = {1, 1, 1}, float angle = 0,
                        Color light = {1, 1, 1, 1}, float wave = 0);
    bool PlaceRemainingInstance(RemainingModels::Asset asset, V origin, V scale = {1, 1, 1}, float angle = 0);
    bool PlaceRemainingBoard(RemainingModels::Asset stand, RemainingModels::Asset face, V origin,
                             V standScale, V faceOffset, V faceScale = {1, 1, 1});
    Color RemainingSurfaceColor(RemainingModels::Asset asset, Color color, int cell);
    void SetBuildingServicePlaza(V center, float width, float depth);
    void FinishBuildingAttachments();
    void AddShopfrontDetails(const BuildingPlacement &placement, unsigned seed);

    PrototypeBuildingLibrary m_buildingLibrary;
    std::vector<BuildingInstance> m_buildingInstances;
    BuildingBlock m_buildingBlock = BuildingBlock::StreetSample;

    void StudyFocus(int view);
    void DrawStudyHud();
    void DrawStudyMeasures();
    bool BuildingOccludesPlayer(const FadeBuilding &building) const;
    void RegisterFadeBuilding(size_t begin);
    void BuildingViewBounds(const FadeBuilding &building, V &minimum, V &maximum) const;
    void UpdateBuildingFade(float dt);

    std::vector<FadeBuilding> m_fadeBuildings;
    std::vector<ProjectedFace> m_transparentFaces;

    static constexpr float OccludedBuildingOpacity = .18f;
    static constexpr float StudyRoadWidth = 12.f;
    static constexpr float StudyPlayerHeight = CharacterDimensions::PlayerHeight;
    static constexpr float MovementSpeedScale = 2.f;
    static constexpr float StudyWalkSpeed = 2.6f * MovementSpeedScale;
    static constexpr float StudyRunSpeed = 5.2f * MovementSpeedScale;
    static constexpr float StudyNpcSpeed = (StudyWalkSpeed + StudyRunSpeed) * .5f;

    bool m_scaleStudy = true;
    bool m_streetStudy = false;
    bool m_marketStudy = false;
    bool m_layoutStudy = false;
    bool m_layoutRoads = false;

    void BuildNoumtree();
    void CityWall(V a, V b, float height);
    void Roadway(V a, V b, float width);
    bool NearRoad(V point, float clearance) const;
    static bool Inside(const std::vector<V> &polygon, float x, float z);
    int DistrictAt(float x, float z) const;
    void Block(V base, float width, float depth, float height, float angle = 0);
    bool Ground(float x, float z, float &height) const;
    bool CanStand(V position) const;
    void MovePlayer(float dx, float dz, bool slide = true);
    void UpdatePlayerAim(bool rebaseAttack = true);
    void BuildPlayer();
    float Scale() const;
    V View(V point) const;
    void RefreshViewBasis();
    float m_yawCos = 1, m_yawSin = 0, m_pitchCos = 1, m_pitchSin = 0;
    Point Project(V point) const;
    void DrawBackdrop(Color zenith, Color horizon);
    void DrawHud();

    PrototypeRenderer &m_renderer;

    std::vector<Face> m_faces;
    std::vector<Landmark> m_landmarks;
    std::vector<Obstacle> m_obstacles;
    std::vector<V> m_boundary;
    std::vector<District> m_districts;
    std::vector<Road> m_roads;

    V m_player = {0, .4f, 240};
    float m_facing = 3.14159265f, m_stride = 0, m_walkZoom = 6.f;
    bool m_observing = false, m_moving = false;
    float m_playerWalkBlend = 0, m_playerRunBlend = 0;
    float m_playerMoveX = 0, m_playerMoveZ = 1, m_playerMoveAngle = 0;
    int m_pointerX = 0, m_pointerY = 0;
    bool m_pointerValid = false;
    bool m_pointerLeftDown = false;

    float m_time = 0, m_zoom = 1, m_yaw = .12f, m_pitch = .65f;
    float m_cameraX = 0, m_cameraZ = 5, m_cameraHeight = 12;

    bool m_labels = false, m_atmosphere = true, m_showHud = true;
    int m_view = 1, m_houses = 0;
};
