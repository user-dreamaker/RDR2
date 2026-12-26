#include "script.h"

#include <algorithm>
#include <cmath>
#include <array>
#include <initializer_list>
#include <vector>
#include <string>

#include <Psapi.h>
#include <xmllite.h>
#include <intrin.h>
#include <winver.h>

#include <fstream>
#include <sstream>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <new>

using namespace std;

static void Satchel_Restore();
static void HudScriptMain();
namespace SaddleStats { static void Load(const string &ini); static void Tick(); static void Shutdown(); }
namespace NoAutosaveAlert { static void Start(HMODULE module); static void Restore(); }
static void Satchel_CancelScan();
static bool Satchel_ReapScan();
static bool SniperHook_Initialize();
static void SniperHook_SetDisguised(bool disguised);
void SniperHook_Shutdown();

void OnlineHorses_Init();
namespace HorseSalePrices { static void Update(bool active); }
namespace MangyBackup { static void Start(HMODULE module); static void Begin(); static void Tick(); static void Restore(); }
static bool StableShopUiActive();

class StableShopFrame
{
	bool checked = false;
	bool active = false;
public:
	bool Active()
	{
		if (!checked)
		{
			active = StableShopUiActive();
			checked = true;
		}
		return active;
	}
};

void OnlineHorses_Tick(StableShopFrame &stable);
namespace Braithwaite
{
	static bool enabled = false;
	static constexpr uint32_t brand = 0x9B9012A0u;
	static unordered_set<uint32_t> shopModels;
	static void Track(Ped horse, uint32_t model, bool active);
	static bool HasBrand(Ped horse);
	static void ApplyBrand(Ped horse);
	static void Reset();
	static void Tick(StableShopFrame &stable);
}
void StoryHorseRename_Tick();
namespace HorseFence
{
	static bool enabled = false;
	static constexpr DWORD clayModel = 0xDBCB9834;
	static int stableIndex = -1;
	static void Configure();
	static bool CanTrade(bool delivering = false);
	static int StockGender(int offer);
	static string RegularPrice(const string &model, int price);
	static Ped StockPed(int offer, DWORD model);
	static void Sold(int offer, Ped ped);
	static void Tick();
	static void Update(bool active);
}
namespace LockdownReturn { static void Begin(); static void Restore(); static bool Tick(Ped ped, bool ready, bool &newStory); }
static void BountyFreeRoam_Tick();
static void NoForcedHolstering_Tick();
static void StableNpcCalm_Tick();
static void BlanketRemover_Tick(StableShopFrame &stable);
namespace RoadEncounters { static void ReleaseEscortBlock(); static void ReleaseRaceBlock(); }
static void RoadEncounters_Tick();
namespace FunctionalBandana { static void Tick(Ped ped); }
static bool IsFaceCovered(Ped ped);
static int SafeWorldGetAllPeds(int *arr, int n);
static bool UnlockAllOutfits();

namespace BlackwaterShops
{
	static void Tick();
	static void Shutdown();
}

namespace StableUnlocker
{
	static int BonusResaleCents(uint32_t item);
	static void Tick();
	static void Shutdown();
}

namespace Gunsmith
{
	static void Tick();
	static void Shutdown();
}
namespace Tailor
{
	static void Tick();
	static void Shutdown();
}

HMODULE g_hModule = nullptr;

extern int g_markerToggle;

void OnKeyboardMessage(DWORD key, WORD repeats, BYTE scanCode, BOOL isExtended, BOOL isWithAlt, BOOL wasDownBefore, BOOL isUpNow);

BOOL APIENTRY DllMain(HMODULE hInstance, DWORD reason, LPVOID lpReserved)
{
	switch (reason)
	{
	case DLL_PROCESS_ATTACH:
		g_hModule = hInstance;
		scriptRegister(hInstance, ScriptMain);
		scriptRegisterAdditionalThread(hInstance, HudScriptMain);
		keyboardHandlerRegister(OnKeyboardMessage);
		NoAutosaveAlert::Start(hInstance);
		MangyBackup::Start(hInstance);
		break;
	case DLL_PROCESS_DETACH:
		if (!lpReserved)
		{
			RoadEncounters::ReleaseEscortBlock();
			RoadEncounters::ReleaseRaceBlock();
			LockdownReturn::Restore();
			MangyBackup::Restore();
			NoAutosaveAlert::Restore();
			Satchel_CancelScan();
			Satchel_ReapScan();
			Satchel_Restore();
			Gunsmith::Shutdown();
			Tailor::Shutdown();
			SaddleStats::Shutdown();
			HorseSalePrices::Update(false);
			HorseFence::Update(false);
			StableUnlocker::Shutdown();
			BlackwaterShops::Shutdown();
		}
		SniperHook_Shutdown();
		scriptUnregister(hInstance);
		keyboardHandlerUnregister(OnKeyboardMessage);
		break;
	}
	return TRUE;
}

int g_menuToggle = 113;
int g_refreshKey = 0;
vector<int> g_menuExitKeys;
int g_selectKey  = 13;
int g_backKey    = 8;
int g_upKey      = 38;
int g_downKey    = 40;
int g_rightKey   = 39;
int g_leftKey    = 37;

int g_altF4 = 1;
int g_fps = 0;
int g_gps = 0;
int g_fog_of_War = 0;
int g_kmh = 0;
int g_clear_All_Bounties_and_Lockdown_Areas = 0;
int g_noForcedHolstering = 0;
int g_autoRename = 0;
int g_blanketRemover = 0;
static bool g_gunsmithUnlocker = false;
static bool g_tailorUnlocker = false;
static bool g_functionalBandana = false;
static bool g_horseMangyBackup = false;
static bool g_stableUnlocker = false;
static bool g_horseRaces = false;
static bool g_escort = false;
static bool g_horseSpawnpoints = false;
static bool g_legendaryAnimals = false;
static bool g_talismansTrinkets = false;
static bool g_pamphlets = false;
static bool g_dreamcatchers = false;
static bool g_cigaretteCards = false;
static bool g_dinosaurBones = false;
static bool g_rockCarvings = false;
static bool g_gangs = false;

int g_perfectHorses = 1;
int g_perfectHorsesHealth = 6;
int g_perfectHorsesStamina = 6;
int g_perfectHorsesSpeed = 7;
int g_perfectHorsesAcceleration = 7;

const int KEYS_SIZE = 255;

struct {
	DWORD time;
	BOOL isUpNow;
	BOOL initialized;
} keyStates[KEYS_SIZE];

const int NOW_PERIOD = 100, MAX_DOWN = 5000;

namespace WorldMarkers { static void ToggleFromKey(); }

void OnKeyboardMessage(DWORD key, WORD repeats, BYTE scanCode, BOOL isExtended, BOOL isWithAlt, BOOL, BOOL isUpNow)
{
	if (key == VK_F4 && isWithAlt && !isUpNow && g_altF4)
	{
		ExitProcess(0);
	}
	if (key < KEYS_SIZE)
	{
		keyStates[key].time = GetTickCount();
		keyStates[key].isUpNow = isUpNow;
		keyStates[key].initialized = TRUE;
	}

	if (isUpNow && key == (g_markerToggle ? DWORD(g_markerToggle) : DWORD(VK_F3)))
		WorldMarkers::ToggleFromKey();
}

bool IsKeyDown(DWORD key);
bool IsKeyJustUp(DWORD key, bool exclusive = true);
void ResetKeyState(DWORD key);

bool IsKeyDown(DWORD key)
{
	if (key >= KEYS_SIZE || !keyStates[key].initialized || keyStates[key].isUpNow)
		return false;

	return (DWORD)(GetTickCount() - keyStates[key].time) < (DWORD)MAX_DOWN;
}

bool IsKeyJustUp(DWORD key, bool exclusive)
{
	bool b = key < KEYS_SIZE && keyStates[key].initialized && keyStates[key].isUpNow &&
		(DWORD)(GetTickCount() - keyStates[key].time) < (DWORD)NOW_PERIOD;
	if (b && exclusive)
		ResetKeyState(key);
	return b;
}

void ResetKeyState(DWORD key)
{
	if (key < KEYS_SIZE)
		memset(&keyStates[key], 0, sizeof(keyStates[0]));
}

enum class ApocalypseLook { Death, Famine, Pestilence, War, Shadowfax, Nightmare };

static constexpr bool IsShireBonus(ApocalypseLook look)
{
	return look == ApocalypseLook::Shadowfax || look == ApocalypseLook::Nightmare;
}

struct CoatSet;
static void LoadApocalypseHorses(const string &iniPath);

static constexpr int kCourageAttribute = 3;
static constexpr int kTargetCourage = 9;

static void UpdateHorseCourage(Ped horse, int &originalBase, bool restore)
{
	if (restore)
	{
		if (originalBase >= 0) ATTRIBUTE::_0x5DA12E025D47D4E5(horse, kCourageAttribute, originalBase);
		return;
	}
	const int courage = (int)ATTRIBUTE::_0xA4C8E23E29040DE0(horse, kCourageAttribute);
	if (courage > 0 && courage != kTargetCourage && (courage < kTargetCourage || originalBase >= 0))
	{
		const int base = (int)ATTRIBUTE::_0x147149F2E909323C(horse, kCourageAttribute);
		if (base > 0 && base <= courage && base + kTargetCourage >= courage)
		{
			if (originalBase < 0) originalBase = base;
			const int adjusted = (std::max)(originalBase, base + kTargetCourage - courage);
			if (adjusted != base) ATTRIBUTE::_0x5DA12E025D47D4E5(horse, kCourageAttribute, adjusted);
		}
	}
}

struct PerfectHorseOriginalStats
{
	Ped horse;
	DWORD model;
	int baseRanks[4];
	int bonusRanks[4];
	int courageBase;
};
static vector<PerfectHorseOriginalStats> g_perfectHorseOriginalStats;

int g_activeStableIndex = -1;

struct HorseEntry
{
	string model;
	int price;
	string displayName;
	string priceDisplay;
	int gender = -1;
	bool braithwaite = false;
	uint32_t fenceBreed = 0;
};

struct StableZone
{
	string name;
	bool isNpcMode;
	DWORD modelHash;
	string secondTitleKey;
	bool requiresVendor = false;
	Ped vendor = 0;
	float x = 0, y = 0, z = 0, range = 1.0f;
	float spawnX = 0, spawnY = 0, spawnZ = 0;
	bool hasSpawnPos = false;
	bool hasZonePos = false;
	vector<HorseEntry> horses;
};

static vector<StableZone> g_stables;

struct TonicEntry
{
	string name;
	DWORD itemHash;
	int price;
	string displayName;
	string priceDisplay;
	bool enabled;
};

static vector<TonicEntry> g_tonics;
static DWORD g_trapNpcHash = 0x23317990;
static int g_activeTonicNpc = -1;
static bool g_tonicsConfigLoaded = false;
struct SpawnEntry
{
	string model;
	float x = 0, y = 0, z = 0, w = 0;
	bool hasHeading = false;
	int gender = -1;
};
static vector<SpawnEntry> g_startSpawns;

struct SpawnedPed
{
	SpawnEntry entry;
	Ped ped;
	float x, y, z;
	bool grounded;
	bool released;
	bool genderApplied;
	int genderDelay;
};
static vector<SpawnedPed> g_spawnedPeds;
struct MarkerEntry
{
	string name;
	float x = 0, y = 0, z = 0;
	int sprite = 0;
	enum class TrophyHint { Item, RandomLoot, BothEarrings, Mail, Landmarks };
	TrophyHint trophyHint = TrophyHint::Item;
	int trophy = -1, racePoint = -1, horse = -1, legend = -1;
	Hash overlay = 0, currentOverlay = 0;
	int earringSite = -1;
	int pamphlet = -1;
	int hideout = -1;
	enum class Find { None, Card, Bone, Carving };
	Find find = Find::None;
	int findIndex = -1;
	bool laramie = false;
	uint32_t dreamcatcherBit = 0;
	vector<Hash> requiredItems;
	bool escort = false;
	bool inspected = false;
	int currentSprite = 0;
	Blip blip = 0;
	Ped target = 0;
	float lastX = 0, lastY = 0, lastZ = 0;
};
static vector<MarkerEntry> g_markers;
static bool g_markersVisible = false;
static bool g_markersReady = false;

static void PositionMarker(Blip blip, float x, float y, float z)
{
	if (g_markersVisible) RADAR::SET_BLIP_COORDS(blip, x, y, z);
	else RADAR::SET_BLIP_COORDS(blip, -9999.0f, -9999.0f, 0.0f);
}

namespace WorldMarkers
{
	static SRWLOCK markerLock = SRWLOCK_INIT;
	static volatile LONG pending = 0;
	static void Reset(bool newSession = false);
	static string Label(const string &key, const string &fallback);
	static int StoryMissionState(int table, int index);
	static void AddMarker(MarkerEntry &m, const string &items);
	static void AddEncounters();
	static void AddTrinkets(const string &path);
	static void AddCollectibles();
	static void AddHorseSpawnpoints();
	static void AddHunts();
	static void Tick();
}
int g_markerToggle = 0;

static bool g_spawnsDone = false;
static Ped g_lastPlayerPed = 0;

static vector<string> g_bankPhrases;
static DWORD  g_bankModelHash = 0;
static constexpr float g_bankRange = 2.5f;

enum BankState { GB_INACTIVE, GB_PROMPT, GB_KEYBOARD, GB_SUCCESS, GB_ROBBERY };
static BankState g_bankState       = GB_INACTIVE;
static DWORD        g_bankStateTick   = 0;
static bool         g_bankF2Held      = false;
static bool         g_pasteWasDownBK     = false;

static vector<string> g_bankPhraseDates;
static const int CASH_CHEAT_AMOUNT = 50000;

static string GetWindowsDate()
{
	SYSTEMTIME st;
	GetLocalTime(&st);
	char buf[16];
	sprintf_s(buf, "%04d-%02d-%02d", st.wYear, st.wMonth, st.wDay);
	return string(buf);
}

static DWORD  g_outfitNpcHash = 0;
static vector<string> g_outfitPhrases;
static constexpr float g_outfitRange = 3.0f;

enum OutfitState { OUTFITS_INACTIVE, OUTFITS_PROMPT, OUTFITS_KEYBOARD, OUTFITS_SUCCESS };
static OutfitState g_outfitState       = OUTFITS_INACTIVE;
static DWORD       g_outfitStateTick   = 0;
static bool        g_outfitF2Held      = false;
static bool        g_pasteWasDownOutfit = false;

static char  g_kbBuffer[128] = {0};
static int   g_kbLen         = 0;
static bool  g_keyWasDown[256] = {};
static DWORD g_kbOpenTick    = 0;
static DWORD g_backspaceDue  = 0;

static void ClearSpawnedPeds()
{
	Ped playerPed = PLAYER::PLAYER_PED_ID();
	Ped mount = ENTITY::DOES_ENTITY_EXIST(playerPed) ? PED::GET_MOUNT(playerPed) : 0;
	for (size_t i = 0; i < g_spawnedPeds.size(); i++)
	{
		Ped p = g_spawnedPeds[i].ped;
		if (p == mount) continue;
		if (ENTITY::DOES_ENTITY_EXIST(p))
		{
			ENTITY::SET_ENTITY_AS_MISSION_ENTITY(p, TRUE, TRUE);
			ENTITY::DELETE_ENTITY(&p);
		}
	}
	g_spawnedPeds.clear();
	if (mount != 0) g_spawnedPeds.push_back({ SpawnEntry(), mount, 0, 0, 0, true, true, true, 0 });
}

static const CoatSet *FindApocalypseHorse(Ped horse, DWORD *resolvedModel = nullptr,
	DWORD *visibleModelOut = nullptr, ApocalypseLook *look = nullptr);
static string TrimText(const char *text);
static string LocalizedBreedName(const string &suffix);
static string LocalizedGenderName(const string &genderKey);
static string LocalizedMenuTitle(const char *labelKey, const char *fallback);

static void RestorePerfectHorseStats(Ped horse)
{
	const int attributes[] = { 0, 1, 5, 6 };
	for (size_t i = 0; i < g_perfectHorseOriginalStats.size(); i++)
	{
		if (g_perfectHorseOriginalStats[i].horse != horse) continue;

		if (ENTITY::DOES_ENTITY_EXIST(horse) &&
			ENTITY::GET_ENTITY_MODEL(horse) == g_perfectHorseOriginalStats[i].model)
		{
			for (int j = 0; j < 4; j++)
			{
				ATTRIBUTE::_0x5DA12E025D47D4E5(horse, attributes[j], g_perfectHorseOriginalStats[i].baseRanks[j]);
				ATTRIBUTE::_0x920F9488BD115EFB(horse, attributes[j], g_perfectHorseOriginalStats[i].bonusRanks[j]);
			}
			UpdateHorseCourage(horse, g_perfectHorseOriginalStats[i].courageBase, true);
		}

		g_perfectHorseOriginalStats.erase(g_perfectHorseOriginalStats.begin() + i);
		return;
	}
}

static bool ApplyPerfectHorseStats(Ped horse)
{
	DWORD model = 0;
	if (g_perfectHorses == 0 || !FindApocalypseHorse(horse, nullptr, &model))
	{
		RestorePerfectHorseStats(horse);
		return false;
	}

	const int attributes[] = { 0, 1, 5, 6 };
	PerfectHorseOriginalStats *saved = nullptr;
	for (size_t i = 0; i < g_perfectHorseOriginalStats.size(); i++)
	{
		if (g_perfectHorseOriginalStats[i].horse == horse)
		{
			if (g_perfectHorseOriginalStats[i].model == model) saved = &g_perfectHorseOriginalStats[i];
			else RestorePerfectHorseStats(horse);
			break;
		}
	}

	const bool hasOriginalStats = saved != nullptr;
	if (!saved)
	{
		PerfectHorseOriginalStats originalStats;
		originalStats.courageBase = -1;
		originalStats.horse = horse;
		originalStats.model = model;
		for (int i = 0; i < 4; i++)
		{
			originalStats.baseRanks[i] = (int)ATTRIBUTE::_0x147149F2E909323C(horse, attributes[i]);
			originalStats.bonusRanks[i] = (int)ATTRIBUTE::_0x0EFA71F4B4330E04(horse, attributes[i]);
		}
		g_perfectHorseOriginalStats.push_back(originalStats);
		saved = &g_perfectHorseOriginalStats.back();
	}

	UpdateHorseCourage(horse, saved->courageBase, false);

	int bonding = (int)ATTRIBUTE::_0xA4C8E23E29040DE0(horse, 7);
	if (bonding < 1) bonding = 1;
	int maxBase = 10 - bonding;
	int health = g_perfectHorsesHealth;
	int stamina = g_perfectHorsesStamina;
	if (health > maxBase) health = maxBase;
	if (stamina > maxBase) stamina = maxBase;

	const int target[] = { health, stamina, g_perfectHorsesSpeed, g_perfectHorsesAcceleration };
	for (int i = 0; i < 4; ++i)
	{
		if (!hasOriginalStats || (int)ATTRIBUTE::_0x147149F2E909323C(horse, attributes[i]) != target[i])
			ATTRIBUTE::_0x5DA12E025D47D4E5(horse, attributes[i], target[i]);
	}

	ATTRIBUTE::_0xF6A7C08DF2E28B28(horse, 5, (float)g_perfectHorsesSpeed, FALSE);
	ATTRIBUTE::_0xF6A7C08DF2E28B28(horse, 6, (float)g_perfectHorsesAcceleration, FALSE);
	return true;
}

static Ped SpawnOneHorse(const SpawnEntry &s, int forceGender = -1)
{
	DWORD model = GAMEPLAY::GET_HASH_KEY(const_cast<char *>(s.model.c_str()));
	if (!STREAMING::IS_MODEL_IN_CDIMAGE(model) || !STREAMING::IS_MODEL_VALID(model))
		return 0;
	STREAMING::REQUEST_MODEL(model, FALSE);
	int tries = 0;
	while (!STREAMING::HAS_MODEL_LOADED(model))
	{
		WAIT(0);
		tries++;
		if (tries > 500) break;
	}
	if (!STREAMING::HAS_MODEL_LOADED(model))
		return 0;

	float heading = s.hasHeading ? s.w : static_cast<float>(rand() % 360);
	Ped horse = PED::CREATE_PED(model, s.x, s.y, s.z, heading, 0, 0, 0, 0);
	if (horse != 0)
	{
		PED::SET_PED_VISIBLE(horse, TRUE);
		PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(horse, TRUE);
		PED::SET_PED_FLEE_ATTRIBUTES(horse, 0, FALSE);
		AUDIO::SET_ANIMAL_MOOD(horse, 0);
		AI::TASK_WANDER_IN_AREA(horse, s.x, s.y, s.z, 3.0f, 0.0f, 0.0f, FALSE);

		int genderToApply = forceGender >= 0 ? forceGender : s.gender;
		if (genderToApply == -2)
		{
			static int g_unknownGenderCounter = 0;
			genderToApply = (g_unknownGenderCounter++ & 1);
		}
		if (genderToApply >= 0)
		{
			invoke<Void>(0x5653AB26C82938CF, horse, 0xA28B, (float)(genderToApply == 1 ? 0.0 : 1.0));
			invoke<Void>(0xCC8CA3E88256E58F, horse, false, true, true, false, false);
		}

		ApplyPerfectHorseStats(horse);
	}
	STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(model);
	return horse;
}

static bool FindModelNearby(DWORD modelHash, float range, const Vector3 &playerCoords, Vector3 &outPos)
{
	if (DLC2::GET_IS_LOADING_SCREEN_ACTIVE()) return false;
	{
		int buf[32 + 1] = {};
		buf[0] = 32;
		Ped playerPed = PLAYER::PLAYER_PED_ID();
		if (playerPed && ENTITY::DOES_ENTITY_EXIST(playerPed))
		{
			int count = PED::GET_PED_NEARBY_PEDS(playerPed, buf, -1, -1);
			for (int i = 0; i < count && i < 32; i++)
			{
				Ped ped = (Ped)buf[i + 1];
				if (ped && ENTITY::DOES_ENTITY_EXIST(ped) && !ENTITY::IS_ENTITY_DEAD(ped))
				{
					bool match = false;
					if (modelHash == 0)
						match = PED::IS_PED_HUMAN(ped);
					else
						match = (ENTITY::GET_ENTITY_MODEL(ped) == modelHash);
					if (match)
					{
						Vector3 pedPos = ENTITY::GET_ENTITY_COORDS(ped, TRUE, TRUE);
						float dx = pedPos.x - playerCoords.x;
						float dy = pedPos.y - playerCoords.y;
						float dz = pedPos.z - playerCoords.z;
						if (dx * dx + dy * dy + dz * dz <= range * range)
						{
							outPos = pedPos;
							return true;
						}
					}
				}
			}
		}
	}
	if (modelHash != 0)
	{
		Entity target = 0;
		if (PLAYER::IS_PLAYER_TARGETTING_ANYTHING(PLAYER::PLAYER_ID())
			&& PLAYER::GET_PLAYER_TARGET_ENTITY(PLAYER::PLAYER_ID(), &target) && target
			&& ENTITY::DOES_ENTITY_EXIST(target)
			&& !ENTITY::IS_ENTITY_DEAD(target)
			&& ENTITY::GET_ENTITY_MODEL(target) == modelHash)
		{
			outPos = ENTITY::GET_ENTITY_COORDS(target, TRUE, TRUE);
			return true;
		}
	}
	return false;
}

static bool IsPlayerNearBank()
{
	if (g_bankModelHash == 0 || g_bankPhrases.empty()) return false;
	Ped playerPed = PLAYER::PLAYER_PED_ID();
	if (!ENTITY::DOES_ENTITY_EXIST(playerPed)) return false;
	Vector3 pos = ENTITY::GET_ENTITY_COORDS(playerPed, TRUE, TRUE);

	Vector3 foundPos;
	if (FindModelNearby(g_bankModelHash, g_bankRange, pos, foundPos))
		return true;

	return false;
}

static bool IsPlayerNearOutfitNpc()
{
	if (g_outfitNpcHash == 0 || g_outfitPhrases.empty()) return false;
	Ped playerPed = PLAYER::PLAYER_PED_ID();
	if (!ENTITY::DOES_ENTITY_EXIST(playerPed)) return false;
	Vector3 pos = ENTITY::GET_ENTITY_COORDS(playerPed, TRUE, TRUE);

	Vector3 foundPos;
	if (FindModelNearby(g_outfitNpcHash, g_outfitRange, pos, foundPos))
		return true;

	return false;
}

static void SaveCheatLog(int phraseIndex, const string &date);
static string GetIniPath();

static int GiveCashToPlayer(int phraseIndex)
{
	Player player = PLAYER::PLAYER_ID();
	if (!PLAYER::IS_PLAYER_PLAYING(player)) return 2;
	if (phraseIndex < 0 || phraseIndex >= (int)g_bankPhraseDates.size()) return 2;

	string today = GetWindowsDate();
	if (today == g_bankPhraseDates[phraseIndex])
		return 1;

	BOOL ok = CASH::PLAYER_ADD_CASH(CASH_CHEAT_AMOUNT, player);
	if (!ok)
		return 2;

	g_bankPhraseDates[phraseIndex] = today;

	SaveCheatLog(phraseIndex, today);

	return 0;
}

static void SaveCheatLog(int phraseIndex, const string &date)
{
	string iniPath = GetIniPath();
	char key[32];
	sprintf_s(key, "500(%d)", phraseIndex + 1);
	WritePrivateProfileStringA("Cheat", key, date.c_str(), iniPath.c_str());
}

static bool StableVendorNearby(Ped vendor, const Vector3 &player, float *distanceSq = nullptr)
{
	if (!vendor || !ENTITY::DOES_ENTITY_EXIST(vendor) || ENTITY::GET_ENTITY_MODEL(vendor) != 0x8649EF17 ||
		ENTITY::IS_ENTITY_DEAD(vendor) || PED::IS_PED_DEAD_OR_DYING(vendor, TRUE) ||
		PED::IS_PED_FATALLY_INJURED(vendor) || !ENTITY::IS_ENTITY_VISIBLE(vendor)) return false;
	const Vector3 p = ENTITY::GET_ENTITY_COORDS(vendor, TRUE, TRUE);
	const float x = p.x - player.x, y = p.y - player.y, z = p.z - player.z;
	const float d = x * x + y * y + z * z;
	if (distanceSq) *distanceSq = d;
	return d <= 6.66f;
}

static int NearestStaffedStable(const Vector3 &player)
{
	int peds[256];
	const int count = SafeWorldGetAllPeds(peds, _countof(peds));
	Ped vendor = 0;
	float best = 0.0f;
	for (int i = 0; i < count && i < int(_countof(peds)); ++i)
	{
		float d = 0.0f;
		if (!StableVendorNearby(peds[i], player, &d) || (vendor && d >= best)) continue;
		vendor = peds[i];
		best = d;
	}
	if (!vendor) return -1;
	const auto p = ENTITY::GET_ENTITY_COORDS(vendor, TRUE, TRUE);
	int shop = -1;
	for (int i = 0; i < int(g_stables.size()); ++i)
	{
		const auto &z = g_stables[i];
		if (!z.requiresVendor) continue;
		const float x = p.x - z.spawnX, y = p.y - z.spawnY, h = p.z - z.spawnZ;
		const float d = x * x + y * y + h * h;
		if (shop >= 0 && d >= best) continue;
		shop = i;
		best = d;
	}
	if (shop < 0 || g_stables[shop].horses.empty()) return -1;
	g_stables[shop].vendor = vendor;
	return shop;
}

static int GetStableAtPlayerPos()
{
	Ped playerPed = PLAYER::PLAYER_PED_ID();
	if (!ENTITY::DOES_ENTITY_EXIST(playerPed))
		return -1;
	Vector3 coords = ENTITY::GET_ENTITY_COORDS(playerPed, TRUE, TRUE);
	if (DLC2::GET_IS_LOADING_SCREEN_ACTIVE()) return -1;
	if (g_activeStableIndex >= 0 && g_activeStableIndex < int(g_stables.size()) && g_stables[g_activeStableIndex].requiresVendor)
		return StableVendorNearby(g_stables[g_activeStableIndex].vendor, coords) ? g_activeStableIndex : -1;
	bool staffed = false;
	for (int i = 0; i < (int)g_stables.size(); i++)
	{
		auto &z = g_stables[i];
		if (i == HorseFence::stableIndex)
		{
			if (!z.horses.empty() && HorseFence::CanTrade()) return i;
			continue;
		}
		if (z.requiresVendor)
		{
			staffed = true;
			continue;
		}
		if (z.isNpcMode)
		{
			if (z.hasZonePos)
			{
				Vector3 zoneCenter;
				zoneCenter.x = z.x;
				zoneCenter.y = z.y;
				zoneCenter.z = z.z;
				Vector3 foundPos;
				if (!FindModelNearby(z.modelHash, z.range, zoneCenter, foundPos))
					continue;
				float dx = coords.x - foundPos.x;
				float dy = coords.y - foundPos.y;
				float dz = coords.z - foundPos.z;
				if (dx*dx + dy*dy + dz*dz > 6.66f)
					continue;
				return i;
			}
			else
			{
				Vector3 foundPos;
				if (FindModelNearby(z.modelHash, z.range, coords, foundPos))
					return i;
			}
		}
		else
		{
			if (coords.x >= z.x - z.range && coords.x <= z.x + z.range
				&& coords.y >= z.y - z.range && coords.y <= z.y + z.range
				&& coords.z >= z.z - z.range && coords.z <= z.z + z.range)
				return i;
		}
	}
	return staffed ? NearestStaffedStable(coords) : -1;
}

static string GetIniPath()
{
	char path[MAX_PATH];
	GetModuleFileNameA(g_hModule, path, MAX_PATH);

	string s(path);
	size_t dot = s.find_last_of('.');
	if (dot != string::npos)
		s = s.substr(0, dot);
	return s + ".ini";
}

static string Trim(const string &s)
{
	if (s.empty()) return s;
	size_t start = s.find_first_not_of(" \t\r\n");
	size_t end = s.find_last_not_of(" \t\r\n");
	if (start == string::npos) return "";
	return s.substr(start, end - start + 1);
}

static bool ParseStableHeader(const string &key, const string &value, StableZone &zone)
{
	const size_t split = key.find('|');
	const string first = Trim(key.substr(0, split));
	const string second = split == string::npos ? string{} : Trim(key.substr(split + 1));
	if (first.empty() || (split != string::npos && (second.empty() || second.find('|') != string::npos))) return false;
	stringstream fields(value);
	string field;
	float coords[3] = {};
	unsigned used = 0;
	while (getline(fields, field, ';'))
	{
		field = Trim(field);
		if (field.size() < 3 || field[1] != ':') return false;
		const int axis = toupper((unsigned char)field[0]) - 'X';
		if (axis < 0 || axis > 2 || (used & (1u << axis))) return false;
		const string number = Trim(field.substr(2));
		char *end = nullptr;
		const float coord = strtof(number.c_str(), &end);
		if (number.empty() || *end || !std::isfinite(coord)) return false;
		coords[axis] = coord;
		used |= 1u << axis;
	}
	if (used != 7) return false;
	zone.name = first;
	zone.secondTitleKey = second;
	zone.requiresVendor = zone.hasSpawnPos = true;
	zone.spawnX = coords[0];
	zone.spawnY = coords[1];
	zone.spawnZ = coords[2];
	return true;
}

static int ParseBlipSprite(const string &text, int fallback = 0)
{
	const string token = Trim(text.substr(0, text.find_first_of("=;#")));
	const bool hex = token.size() >= 2 && token[0] == '0' && (token[1] == 'x' || token[1] == 'X');
	char *end = nullptr;
	const long long value = strtoll(token.c_str(), &end, hex ? 16 : 10);
	if (end == token.c_str() || *end || value < INT32_MIN || value > UINT32_MAX) return fallback;
	return static_cast<int>(static_cast<uint32_t>(value));
}

static void LoadKeysFromIni(const string &iniPath)
{
	char buf[32];

	auto readInt = [&](const char *section, const char *key, int def) -> int
	{
		GetPrivateProfileStringA(section, key, "", buf, sizeof(buf), iniPath.c_str());
		if (strlen(buf) == 0) return def;
		if (buf[0] == '0' && (buf[1] == 'x' || buf[1] == 'X'))
			return strtol(buf, nullptr, 16);
		return atoi(buf);
	};

	g_menuToggle = readInt("Keys", "MenuToggle", 113);
	g_refreshKey = readInt("Keys", "Refresh", 0);
	g_selectKey  = readInt("Keys", "Select", 13);
	g_backKey    = readInt("Keys", "Back", 8);
	g_upKey      = readInt("Keys", "Up", 38);
	g_downKey    = readInt("Keys", "Down", 40);
	g_rightKey   = readInt("Keys", "Right", 39);
	g_leftKey    = readInt("Keys", "Left", 37);

	g_menuExitKeys.clear();
	GetPrivateProfileStringA("Keys", "MenuExit", "", buf, sizeof(buf), iniPath.c_str());
	if (strlen(buf) > 0)
	{
		stringstream ss(buf);
		string token;
		while (getline(ss, token, ','))
		{
			int vk = atoi(Trim(token).c_str());
			if (vk > 0) g_menuExitKeys.push_back(vk);
		}
	}

	g_altF4 = GetPrivateProfileIntA("Config", "Alt+F4", 1, iniPath.c_str());
	g_fps = GetPrivateProfileIntA("Config", "FPS", 0, iniPath.c_str());
	g_gps = GetPrivateProfileIntA("Config", "GPS", 0, iniPath.c_str());
	g_fog_of_War = GetPrivateProfileIntA("Config", "Fog_of_War", 0, iniPath.c_str());
	g_kmh = GetPrivateProfileIntA("Config", "KMH", 0, iniPath.c_str());
	g_clear_All_Bounties_and_Lockdown_Areas = GetPrivateProfileIntA("Config", "Clear_All_Bounties_and_Lockdown_Areas", 0, iniPath.c_str());
	g_noForcedHolstering = GetPrivateProfileIntA("Config", "No_Forced_Holstering", 0, iniPath.c_str());
	g_blanketRemover = GetPrivateProfileIntA("Config", "Blanket_Remover", 0, iniPath.c_str());

	g_autoRename = GetPrivateProfileIntA("Config", "AutoRename", 0, iniPath.c_str());
	LoadApocalypseHorses(iniPath);
}

struct BreedStat { string breed; int v[4]; };
static vector<BreedStat> g_customStats;
static bool g_horseNamesDirty = true;

static void LoadHorseCustomStats(const string &iniPath)
{
	g_customStats.clear();
	g_horseNamesDirty = true;
	static char buf[16384];
	buf[0] = 0;
	DWORD len = GetPrivateProfileSectionA("Horse_Custom_Stats", buf, sizeof(buf), iniPath.c_str());
	for (const char *p = buf; len && *p; p += strlen(p) + 1)
	{
		string line(p);
		size_t eq = line.find('=');
		if (eq == string::npos) continue;
		string key = Trim(line.substr(0, eq));
		if (key.size() <= 6 || _strnicmp(key.c_str(), "BREED_", 6) != 0) continue;

		BreedStat bs;
		bs.breed = key.substr(6);
		for (size_t i = 0; i < bs.breed.size(); i++) bs.breed[i] = (char)toupper((unsigned char)bs.breed[i]);

		string val = Trim(line.substr(eq + 1));
		const char *q = val.c_str();
		int n = 0;
		while (n < 4)
		{
			char *end = nullptr;
			long x = strtol(q, &end, 10);
			if (end == q) break;
			bs.v[n++] = x < 1 ? 1 : (x > 10 ? 10 : (int)x);
			q = end;
			while (*q == ' ' || *q == '\t') q++;
			if (*q != '|') break;
			q++;
		}
		if (n == 4) g_customStats.push_back(bs);
	}
}

static const BreedStat *BestBreedStat(string n, const BreedStat *best)
{
	if (n.compare(0, 10, "A_C_HORSE_") == 0) n = n.substr(10);
	for (size_t i = 0; i < g_customStats.size(); i++)
	{
		const BreedStat &b = g_customStats[i];
		if (n.compare(0, b.breed.size(), b.breed) == 0 && (n.size() == b.breed.size() || n[b.breed.size()] == '_') &&
			(!best || b.breed.size() > best->breed.size())) best = &b;
	}
	return best;
}

static bool CustomStatsFor(const string &modelName, const string &alt, int out[4])
{
	const BreedStat *best = BestBreedStat(modelName, nullptr);
	if (!alt.empty()) best = BestBreedStat(alt, best);
	if (!best) return false;
	for (int k = 0; k < 4; k++) out[k] = best->v[k];
	return true;
}

static uint32_t Joaat(const char *s);

struct SatchelLimits
{
	int64_t value[3] = {};
};

struct SatchelRecord
{
	uintptr_t item = 0;
	uintptr_t fields[3] = {};
	SatchelLimits limits;
};

struct SatchelSetting
{
	string name;
	SatchelLimits limits;
	bool resolved = false;
};

struct SatchelEdit
{
	uint32_t hash;
	SatchelRecord original;
	SatchelLimits applied;
};

static constexpr uintptr_t kSatchelItemId = 0x08;
static constexpr uintptr_t kSatchelItemDescriptionId = 0x70;
static constexpr uintptr_t kSatchelRules = 0x98;
static constexpr uintptr_t kSatchelRuleSize = 0x18;
static constexpr uintptr_t kSatchelRuleValue = 0x08;
static constexpr uintptr_t kSatchelRuleTag = 0x10;
static constexpr size_t kSatchelScanSize = 256 * 1024;
static constexpr size_t kSatchelHashBuckets = 1 << 16;

static std::unordered_map<uint32_t, SatchelSetting> g_satchelSettings;
static SatchelLimits g_satchelGlobalLimits;
static std::unordered_set<uint32_t> g_satchelGlobalResolved;
static vector<SatchelEdit> g_satchelEdits;
static constexpr size_t kSatchelScanLookahead = kSatchelRules - kSatchelItemId + 16;
static constexpr LONG kSatchelQueueSize = 256;

struct SatchelCandidate
{
	uintptr_t item;
	uint32_t hash;
};

struct SatchelScan
{
	HMODULE module = nullptr;
	volatile LONG references = 1;
	volatile LONG cancelled = 0, done = 0;
	volatile LONG head = 0, tail = 0;
	bool global = false;
	bool workerStarted = false;
	vector<SatchelCandidate> cached;
	bool hashBuckets[kSatchelHashBuckets] = {};
	SatchelCandidate queue[kSatchelQueueSize];
	uint64_t buffer[(kSatchelScanSize + kSatchelScanLookahead) / sizeof(uint64_t)];
};

static SatchelScan *g_satchelScan = nullptr;
static vector<SatchelCandidate> g_satchelPendingTrim;
static std::unordered_map<uint32_t, uintptr_t> g_satchelCachedItems;
static size_t g_satchelRemaining = 0;
static bool g_satchelWasPlaying = false;
static bool g_satchelScanRequested = false;
static bool g_satchelRetried = false;
static ULONGLONG g_satchelNextPoll = 0;
static ULONGLONG g_satchelInactiveSince = 0;

static bool Satchel_Read(uintptr_t address, void *buffer, size_t size)
{
	SIZE_T copied = 0;
	return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void *>(address),
		buffer, size, &copied) && copied == size;
}

template<typename T>
static bool Satchel_Read(uintptr_t address, T &value)
{
	return Satchel_Read(address, &value, sizeof(value));
}

static bool Satchel_CheckSchema(uintptr_t image, uintptr_t schema, uint32_t name,
	size_t index, uint32_t member, uint32_t offset, uint32_t type, uint32_t stride = 0)
{
	uint32_t schemaName = 0, memberName = 0, memberOffset = 0, memberStride = 0;
	uint16_t memberType = 0;
	uintptr_t members = 0, offsets = 0, definition = 0;
	const uintptr_t end = image + 0x07397600;
	return Satchel_Read(image + schema, schemaName) && schemaName == name &&
		Satchel_Read(image + schema + 0x18, members) && members >= image && members < end &&
		Satchel_Read(image + schema + 0x20, offsets) && offsets >= image && offsets < end &&
		Satchel_Read(members + index * sizeof(uintptr_t), definition) &&
		definition >= image && definition < end &&
		Satchel_Read(offsets + index * sizeof(uint32_t), memberOffset) && memberOffset == offset &&
		Satchel_Read(definition, memberName) && memberName == member &&
		Satchel_Read(definition + 0x10, memberType) && memberType == type &&
		(!stride || (Satchel_Read(definition + 0x20, memberStride) && memberStride == stride));
}

static bool Satchel_SupportedBuild()
{
	const uintptr_t game = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
	uint32_t timestamp = 0;
	return game && Satchel_Read(game + 0x1A8, timestamp) && timestamp == 0x65EEC92E &&
		Satchel_CheckSchema(game, 0x39D9BE8, 0xEDD9A017, 0, 0xE9806307, kSatchelItemId, 0x070B) &&
		Satchel_CheckSchema(game, 0x39D9BE8, 0xEDD9A017, 11, 0x1B2D32DB, 0x68, 0x000C) &&
		Satchel_CheckSchema(game, 0x39D9A88, 0xFBA959EC, 0, 0xE9806307, 0x08, 0x070B) &&
		Satchel_CheckSchema(game, 0x39D9BE8, 0xEDD9A017, 12, 0xBB4D7354, kSatchelRules, 0x000D, kSatchelRuleSize) &&
		Satchel_CheckSchema(game, 0x39D9AC0, 0x0B32DDE5, 0, 0x9EA8B8F4, kSatchelRuleValue, 0x001F) &&
		Satchel_CheckSchema(game, 0x39D9AC0, 0x0B32DDE5, 1, 0xAC2F285C, kSatchelRuleTag, 0x070B);
}

static uint32_t Satchel_ItemHash(const string &key)
{
	if (key.size() >= 2 && key[0] == '0' && (key[1] == 'x' || key[1] == 'X'))
	{
		if (key.size() != 10 || key.find_first_not_of("0123456789ABCDEFabcdef", 2) != string::npos)
			return 0;
		return static_cast<uint32_t>(strtoul(key.c_str() + 2, nullptr, 16));
	}
	if (key.empty() || key.find_first_not_of(
		"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_") != string::npos)
		return 0;
	return Joaat(key.c_str());
}

static bool Satchel_ParseLimits(const string &text, SatchelLimits &limits)
{
	constexpr int64_t maximum = 99;
	size_t start = 0;
	for (size_t i = 0; i < 3; ++i)
	{
		const size_t end = text.find(',', start);
		if ((i == 2) != (end == string::npos)) return false;
		const string number = Trim(text.substr(start, end == string::npos ? end : end - start));
		if (number.empty() || number.find_first_not_of("0123456789") != string::npos) return false;
		int64_t value = 0;
		for (char digit : number)
		{
			value = 10 * value + digit - '0';
			if (value >= maximum)
			{
				value = maximum;
				break;
			}
		}
		if (!value || (i && value < limits.value[i - 1])) return false;
		limits.value[i] = value;
		if (i != 2) start = end + 1;
	}
	return true;
}

static bool Satchel_HasGlobalLimits()
{
	return g_satchelGlobalLimits.value[0] != 0;
}

static bool Satchel_SameLimits(const SatchelLimits &a, const SatchelLimits &b)
{
	return memcmp(a.value, b.value, sizeof(a.value)) == 0;
}

static void Satchel_LoadConfig(const string &iniPath)
{
	std::unordered_map<uint32_t, SatchelSetting> settings;
	std::unordered_set<uint32_t> seen;
	SatchelLimits globalLimits;
	bool globalSeen = false;
	std::ifstream in(iniPath, std::ios::binary);
	bool active = false;
	bool firstLine = true;
	string line;
	while (std::getline(in, line))
	{
		if (firstLine && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
		firstLine = false;
		const size_t comment = line.find_first_of(";#");
		if (comment != string::npos) line.erase(comment);
		line = Trim(line);
		if (line.empty()) continue;
		if (line[0] == '[')
		{
			active = _stricmp(line.c_str(), "[Satchel]") == 0;
			continue;
		}
		if (!active) continue;

		const size_t separator = line.find('=');
		const string key = Trim(line.substr(0, separator));
		if (_stricmp(key.c_str(), "Carrying_Capacity") == 0)
		{
			SatchelLimits limits;
			if (globalSeen)
				globalLimits = SatchelLimits{};
			else if (separator != string::npos && Satchel_ParseLimits(line.substr(separator + 1), limits))
				globalLimits = limits;
			globalSeen = true;
			continue;
		}
		const uint32_t hash = separator == string::npos ? 0 : Satchel_ItemHash(key);
		if (!hash) continue;
		if (!seen.insert(hash).second)
		{
			settings.erase(hash);
			continue;
		}
		SatchelLimits limits;
		if (!Satchel_ParseLimits(line.substr(separator + 1), limits)) continue;
		settings.emplace(hash, SatchelSetting{key, limits, false});
	}
	if (in.bad()) return;
	if (globalLimits.value[0]) settings.clear();
	bool unchanged = Satchel_SameLimits(globalLimits, g_satchelGlobalLimits) &&
		settings.size() == g_satchelSettings.size();
	if (unchanged)
	{
		for (const auto &entry : settings)
		{
			const auto old = g_satchelSettings.find(entry.first);
			if (old != g_satchelSettings.end() &&
				Satchel_SameLimits(entry.second.limits, old->second.limits)) continue;
			unchanged = false;
			break;
		}
	}
	if (unchanged)
	{
		if (!g_satchelScan && (Satchel_HasGlobalLimits() || !settings.empty()) &&
			g_satchelSettings.size() == g_satchelRemaining && g_satchelGlobalResolved.empty())
		{
			g_satchelRetried = false;
			g_satchelScanRequested = true;
			g_satchelNextPoll = 0;
		}
		return;
	}

	g_satchelRetried = false;
	g_satchelGlobalLimits = globalLimits;
	g_satchelSettings.swap(settings);
	g_satchelScanRequested = true;
	g_satchelNextPoll = 0;
}

static int Satchel_RuleIndex(uint32_t tag)
{
	switch (tag)
	{
	case 0x409F50CB: return 0;
	case 0xBE85CADE: case 0x12D8F0EC: case 0xD5C803CE:
	case 0x0D7CB5AE: case 0x9F4FFF58: case 0xC7FE0AF5: return 1;
	case 0x04718245: return 2;
	default: return -1;
	}
}

static bool Satchel_Decode(uintptr_t item, uint32_t hash, SatchelRecord &record)
{
	struct ArrayHeader { uintptr_t data; uint16_t count, capacity; };
	ArrayHeader array = {};
	uint32_t itemId = 0, descriptionId = 0;
	unsigned char header[kSatchelRules - kSatchelItemId + sizeof(array)];
	if (!Satchel_Read(item + kSatchelItemId, header, sizeof(header))) return false;
	memcpy(&itemId, header, sizeof(itemId));
	memcpy(&descriptionId, header + kSatchelItemDescriptionId - kSatchelItemId, sizeof(descriptionId));
	memcpy(&array, header + kSatchelRules - kSatchelItemId, sizeof(array));
	if (itemId != hash || descriptionId != hash || !array.data || (array.data & 7) ||
		array.count < 3 || array.count > 32 || array.count > array.capacity)
		return false;

	uint64_t entries[32 * (kSatchelRuleSize / sizeof(uint64_t))];
	if (!Satchel_Read(array.data, entries, array.count * kSatchelRuleSize)) return false;
	record = SatchelRecord{};
	record.item = item;
	const auto bytes = reinterpret_cast<const uint8_t *>(entries);
	for (size_t i = 0; i < array.count; ++i)
	{
		const size_t offset = i * kSatchelRuleSize;
		uint32_t tag;
		memcpy(&tag, bytes + offset + kSatchelRuleTag, sizeof(tag));
		const int field = Satchel_RuleIndex(tag);
		if (field < 0) continue;
		if (record.fields[field]) return false;

		int64_t value;
		memcpy(&value, bytes + offset + kSatchelRuleValue, sizeof(value));
		if (value < (field == 0 ? 1 : 0) || value > 2147483647) return false;
		record.fields[field] = array.data + offset + kSatchelRuleValue;
		record.limits.value[field] = value;
	}
	return record.fields[0] && record.fields[1] && record.fields[2] &&
		record.limits.value[0] + record.limits.value[1] + record.limits.value[2] <= 2147483647;
}

static bool Satchel_SwapValue(uintptr_t address, int64_t current, int64_t desired)
{
	if (current == desired) return true;
	MEMORY_BASIC_INFORMATION memory = {};
	if (!VirtualQuery(reinterpret_cast<const void *>(address), &memory, sizeof(memory)) ||
		memory.State != MEM_COMMIT || memory.Protect != PAGE_READWRITE)
		return false;
	__try
	{
		return InterlockedCompareExchange64(reinterpret_cast<volatile LONG64 *>(address),
			desired, current) == current;
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return false;
	}
}

static bool Satchel_Replace(const SatchelRecord &record, const SatchelLimits &next)
{
	for (size_t i = 0; i < 3; ++i)
	{
		if (Satchel_SwapValue(record.fields[i], record.limits.value[i], next.value[i])) continue;
		while (i != 0)
		{
			--i;
			Satchel_SwapValue(record.fields[i], next.value[i], record.limits.value[i]);
		}
		return false;
	}
	return true;
}

static void Satchel_RestoreLastEdit()
{
	const auto &edit = g_satchelEdits.back();
	SatchelRecord live;
	if (Satchel_Decode(edit.original.item, edit.hash, live) &&
		memcmp(live.fields, edit.original.fields, sizeof(live.fields)) == 0 &&
		Satchel_SameLimits(live.limits, edit.applied))
		Satchel_Replace(live, edit.original.limits);
	g_satchelEdits.pop_back();
}

static void Satchel_Restore()
{
	while (!g_satchelEdits.empty()) Satchel_RestoreLastEdit();
}

static int Satchel_ReadCapacity(uint32_t item, uint32_t slot)
{
	return static_cast<int>(ITEMS::_0xE80E50BEE276A54A(item, slot));
}

static unsigned Satchel_MatchingTiers(const SatchelLimits &values, int capacity)
{
	unsigned tiers = 0;
	int64_t total = 0;
	for (size_t tier = 0; tier < 3; ++tier)
	{
		total += values.value[tier];
		if (total == capacity) tiers |= 1u << tier;
	}
	return tiers;
}

static int Satchel_Apply(uint32_t hash, const SatchelRecord &record, const SatchelLimits &limits)
{
	static const uint32_t slot = Joaat("SLOTID_SATCHEL");
	const int before = Satchel_ReadCapacity(hash, slot);
	const unsigned tiers = Satchel_MatchingTiers(record.limits, before);
	if (before < 1 || !tiers) return 0;

	const auto &wanted = limits.value;
	const SatchelLimits next = {{wanted[0], wanted[1] - wanted[0], wanted[2] - wanted[1]}};
	const bool unchanged = Satchel_SameLimits(record.limits, next);
	if (unchanged && !Satchel_HasGlobalLimits()) return before;

	if (tiers & Satchel_MatchingTiers(next, before))
	{
		const int64_t total = record.limits.value[0] + record.limits.value[1] + record.limits.value[2];
		const int delta = total < 2147483647 ? 1 : -1;
		const int64_t probe = record.limits.value[0] + delta;
		if (probe < 1 || !Satchel_SwapValue(record.fields[0], record.limits.value[0], probe)) return 0;
		const int afterProbe = Satchel_ReadCapacity(hash, slot);
		if (!Satchel_SwapValue(record.fields[0], probe, record.limits.value[0]) ||
			afterProbe != static_cast<int64_t>(before) + delta) return 0;
	}

	if (unchanged) return before;
	if (!Satchel_Replace(record, next)) return 0;
	const int after = Satchel_ReadCapacity(hash, slot);
	if (!(tiers & Satchel_MatchingTiers(next, after)))
	{
		SatchelRecord applied = record;
		applied.limits = next;
		Satchel_Replace(applied, record.limits);
		return 0;
	}
	g_satchelEdits.push_back(SatchelEdit{hash, record, next});
	return after;
}

static LONG Satchel_AtomicRead(volatile LONG &value)
{
	return InterlockedCompareExchange(&value, 0, 0);
}

static void Satchel_ReleaseScan(SatchelScan *scan)
{
	if (InterlockedDecrement(&scan->references) == 0) delete scan;
}

static void Satchel_CancelScan()
{
	if (g_satchelScan) InterlockedExchange(&g_satchelScan->cancelled, 1);
}

static bool Satchel_ReapScan()
{
	if (!g_satchelScan) return true;
	if (g_satchelScan->workerStarted && !Satchel_AtomicRead(g_satchelScan->done)) return false;
	Satchel_ReleaseScan(g_satchelScan);
	g_satchelScan = nullptr;
	return true;
}

static bool Satchel_SendCandidate(SatchelScan &scan, SatchelCandidate candidate)
{
	const LONG tail = Satchel_AtomicRead(scan.tail);
	const LONG next = (tail + 1) % kSatchelQueueSize;
	while (next == Satchel_AtomicRead(scan.head))
	{
		if (Satchel_AtomicRead(scan.cancelled)) return false;
		Sleep(1);
	}
	scan.queue[tail] = candidate;
	InterlockedExchange(&scan.tail, next);
	return true;
}

static bool Satchel_TakeCandidate(SatchelScan &scan, SatchelCandidate &candidate)
{
	const LONG head = Satchel_AtomicRead(scan.head);
	if (head == Satchel_AtomicRead(scan.tail)) return false;
	candidate = scan.queue[head];
	InterlockedExchange(&scan.head, (head + 1) % kSatchelQueueSize);
	return true;
}

static bool Satchel_DiscoverChunk(SatchelScan &scan, uintptr_t address, size_t size, size_t available)
{
	const size_t extra = available - size < kSatchelScanLookahead ? available - size : kSatchelScanLookahead;
	const size_t bytes = size + extra;
	if (!Satchel_Read(address, scan.buffer, bytes)) return true;
	const size_t words = size / sizeof(uint64_t);
	const size_t bufferedWords = bytes / sizeof(uint64_t);
	constexpr size_t secondId = (kSatchelItemDescriptionId - kSatchelItemId) / sizeof(uint64_t);
	constexpr size_t arrayPointer = (kSatchelRules - kSatchelItemId) / sizeof(uint64_t);
	for (size_t i = 0; i < words; ++i)
	{
		const uint32_t hash = static_cast<uint32_t>(scan.buffer[i]);
		if (!hash || (!scan.global && !scan.hashBuckets[hash & (kSatchelHashBuckets - 1)]) ||
			(i + secondId < bufferedWords && hash != static_cast<uint32_t>(scan.buffer[i + secondId])))
			continue;
		if (i + arrayPointer + 1 < bufferedWords)
		{
			const uint64_t pointer = scan.buffer[i + arrayPointer];
			const uint64_t header = scan.buffer[i + arrayPointer + 1];
			const uint16_t count = static_cast<uint16_t>(header);
			const uint16_t capacity = static_cast<uint16_t>(header >> 16);
			if (pointer < 0x10000 || (pointer & 7) || count < 3 || count > 32 || count > capacity)
				continue;
		}

		const uintptr_t item = address + i * sizeof(uint64_t) - kSatchelItemId;
		SatchelRecord record;
		if (Satchel_Decode(item, hash, record) && !Satchel_SendCandidate(scan, {item, hash})) return false;
	}
	return true;
}

static void Satchel_Discover(SatchelScan &scan)
{
	SYSTEM_INFO system = {};
	GetSystemInfo(&system);
	uintptr_t address = reinterpret_cast<uintptr_t>(system.lpMinimumApplicationAddress);
	const uintptr_t scratch = reinterpret_cast<uintptr_t>(&scan);
	const uintptr_t scratchEnd = scratch + sizeof(scan);
	size_t bytesSinceYield = 0;
	while (!Satchel_AtomicRead(scan.cancelled))
	{
		MEMORY_BASIC_INFORMATION memory = {};
		if (!VirtualQuery(reinterpret_cast<const void *>(address), &memory, sizeof(memory))) return;
		const uintptr_t end = reinterpret_cast<uintptr_t>(memory.BaseAddress) + memory.RegionSize;
		if (end <= address) return;
		if (memory.State == MEM_COMMIT && (memory.Type == MEM_PRIVATE || memory.Type == MEM_MAPPED) &&
			memory.Protect == PAGE_READWRITE)
		{
			while (address < end && !Satchel_AtomicRead(scan.cancelled))
			{
				if (address >= scratch && address < scratchEnd)
				{
					address = scratchEnd;
					continue;
				}
				const uintptr_t readableEnd = address < scratch && scratch < end ? scratch : end;
				const size_t available = readableEnd - address;
				const size_t size = available < kSatchelScanSize ? available : kSatchelScanSize;
				if (!Satchel_DiscoverChunk(scan, address, size, available)) return;
				address += size;
				bytesSinceYield += size;
				if (bytesSinceYield >= 1024 * 1024)
				{
					Sleep(2);
					bytesSinceYield = 0;
				}
			}
		}
		address = end;
	}
}

static DWORD WINAPI Satchel_DiscoveryWorker(LPVOID context)
{
	auto *scan = static_cast<SatchelScan *>(context);
	const HMODULE module = scan->module;
	SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
	Satchel_Discover(*scan);
	InterlockedExchange(&scan->done, 1);
	Satchel_ReleaseScan(scan);
	FreeLibraryAndExitThread(module, 0);
}

static void Satchel_StartScan()
{
	g_satchelScanRequested = false;
	g_satchelRemaining = 0;
	g_satchelGlobalResolved.clear();
	g_satchelPendingTrim.clear();
	if (!Satchel_HasGlobalLimits() && g_satchelSettings.empty()) return;
	if (!Satchel_SupportedBuild()) return;

	auto *scan = new (std::nothrow) SatchelScan{};
	if (!scan) return;
	scan->global = Satchel_HasGlobalLimits();
	scan->cached.reserve(g_satchelCachedItems.size());
	for (const auto &entry : g_satchelCachedItems)
	{
		if (scan->global || g_satchelSettings.count(entry.first))
			scan->cached.push_back({entry.second, entry.first});
	}
	for (auto &entry : g_satchelSettings)
	{
		entry.second.resolved = false;
		scan->hashBuckets[entry.first & (kSatchelHashBuckets - 1)] = true;
	}
	g_satchelRemaining = g_satchelSettings.size();
	g_satchelScan = scan;
}

static bool Satchel_StartDiscovery(SatchelScan &scan)
{
	if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
		reinterpret_cast<LPCWSTR>(&Satchel_DiscoveryWorker), &scan.module))
		return false;

	scan.workerStarted = true;
	InterlockedExchange(&scan.references, 2);
	const HANDLE worker = CreateThread(nullptr, 0, Satchel_DiscoveryWorker, &scan, 0, nullptr);
	if (!worker)
	{
		scan.workerStarted = false;
		InterlockedExchange(&scan.references, 1);
		FreeLibrary(scan.module);
		return false;
	}
	CloseHandle(worker);
	return true;
}

static bool Satchel_BudgetExpired(LONGLONG deadline)
{
	LARGE_INTEGER now = {};
	return QueryPerformanceCounter(&now) && now.QuadPart >= deadline;
}

struct SatchelTrimInventory
{
	alignas(8) Any characterGuid[8] = {};
	bool checked = false;
	bool ready = false;
};

static constexpr int kSatchelStoryInventory = 1;

static void Satchel_ReadTrimInventory(SatchelTrimInventory &inventory)
{
	if (inventory.checked) return;
	inventory.checked = true;
	if (ITEMS::_0x7C7E4AB748EA3B07()) return;
	static const uint32_t character = Joaat("CHARACTER");
	static const uint32_t rootSlot = Joaat("SLOTID_NONE");
	alignas(8) Any emptyGuid[8] = {};
	inventory.ready = ITEMS::_0x886DFD3E185C8A89(kSatchelStoryInventory, emptyGuid, character,
		rootSlot, inventory.characterGuid) != 0;
}

static void Satchel_TrimExcess(uint32_t item, int capacity, SatchelTrimInventory &inventory)
{
	static const uint32_t slot = Joaat("SLOTID_SATCHEL");
	static const uint32_t reason = Joaat("REMOVE_REASON_DEFAULT");
	alignas(8) Any itemGuid[8] = {};
	if (!ITEMS::_0x886DFD3E185C8A89(kSatchelStoryInventory,
		inventory.characterGuid, item, slot, itemGuid) || !ITEMS::_0xB881CA836CC4B6D4(itemGuid))
		return;

	const int owned = invoke<int>(0xC97E0D2302382211ull, kSatchelStoryInventory, itemGuid, FALSE);
	if (owned > capacity)
		ITEMS::_0x3E4E811480B3AE79(kSatchelStoryInventory, itemGuid, owned - capacity, reason);
}

static void Satchel_TrimDeferred(const SatchelCandidate &candidate, SatchelTrimInventory &inventory)
{
	static const uint32_t slot = Joaat("SLOTID_SATCHEL");
	const uint32_t item = candidate.hash;
	SatchelRecord record;
	if (!Satchel_Decode(candidate.item, item, record)) return;
	const auto setting = g_satchelSettings.find(item);
	if (setting == g_satchelSettings.end() && !Satchel_HasGlobalLimits()) return;
	const auto &limits = setting != g_satchelSettings.end() ? setting->second.limits : g_satchelGlobalLimits;
	const auto &wanted = limits.value;
	const SatchelLimits expected = {{wanted[0], wanted[1] - wanted[0], wanted[2] - wanted[1]}};
	if (!Satchel_SameLimits(record.limits, expected)) return;

	const int capacity = Satchel_ReadCapacity(item, slot);
	if (capacity > 0 && Satchel_MatchingTiers(expected, capacity))
		Satchel_TrimExcess(item, capacity, inventory);
}

static void Satchel_ApplyCandidate(const SatchelCandidate &candidate, SatchelTrimInventory &inventory)
{
	const uint32_t hash = candidate.hash;
	auto setting = g_satchelSettings.find(hash);
	const bool specific = setting != g_satchelSettings.end();
	if (specific ? setting->second.resolved : (!Satchel_HasGlobalLimits() || g_satchelGlobalResolved.count(hash)))
		return;

	SatchelRecord record;
	if (!Satchel_Decode(candidate.item, hash, record)) return;
	const auto &limits = specific ? setting->second.limits : g_satchelGlobalLimits;
	const int capacity = Satchel_Apply(hash, record, limits);
	if (!capacity) return;
	g_satchelCachedItems[hash] = candidate.item;
	Satchel_ReadTrimInventory(inventory);
	if (inventory.ready)
		Satchel_TrimExcess(hash, capacity, inventory);
	else
		g_satchelPendingTrim.push_back(candidate);
	if (specific)
	{
		setting->second.resolved = true;
		--g_satchelRemaining;
	}
	else
		g_satchelGlobalResolved.insert(hash);
}

static void Satchel_Tick(StableShopFrame &stable)
{
	const bool configured = Satchel_HasGlobalLimits() || !g_satchelSettings.empty();
	if (!configured && !g_satchelScan && g_satchelEdits.empty() && !g_satchelScanRequested) return;

	const ULONGLONG now = GetTickCount64();
	if (now < g_satchelNextPoll) return;
	if (NETWORK::NETWORK_IS_SESSION_ACTIVE() || NETWORK::NETWORK_IS_GAME_IN_PROGRESS())
	{
		Satchel_CancelScan();
		Satchel_ReapScan();
		Satchel_Restore();
		g_satchelPendingTrim.clear();
		g_satchelCachedItems.clear();
		g_satchelWasPlaying = false;
		g_satchelInactiveSince = 0;
		g_satchelNextPoll = now + 250;
		return;
	}
	if (DLC2::GET_IS_LOADING_SCREEN_ACTIVE())
	{
		Satchel_CancelScan();
		Satchel_ReapScan();
		g_satchelWasPlaying = false;
		g_satchelInactiveSince = 0;
		g_satchelNextPoll = now + 100;
		return;
	}
	if (!PLAYER::IS_PLAYER_PLAYING(PLAYER::PLAYER_ID()) && !stable.Active())
	{
		g_satchelNextPoll = now + 250;
		if (!g_satchelWasPlaying || UI::IS_PAUSE_MENU_ACTIVE())
			g_satchelInactiveSince = 0;
		else if (!g_satchelInactiveSince)
			g_satchelInactiveSince = now;
		else if (now - g_satchelInactiveSince >= 2000)
		{
			Satchel_CancelScan();
			Satchel_ReapScan();
			g_satchelWasPlaying = false;
		}
		return;
	}
	g_satchelInactiveSince = 0;

	if (g_satchelWasPlaying && !g_satchelScanRequested && !g_satchelScan && g_satchelPendingTrim.empty())
	{
		g_satchelNextPoll = now + 250;
		return;
	}
	static const LONGLONG budget = []() -> LONGLONG
	{
		LARGE_INTEGER frequency = {};
		return QueryPerformanceFrequency(&frequency) ? frequency.QuadPart / 3000 : 0;
	}();
	LARGE_INTEGER start = {};
	QueryPerformanceCounter(&start);
	const LONGLONG deadline = start.QuadPart + budget;

	if (!g_satchelWasPlaying || g_satchelScanRequested)
	{
		Satchel_CancelScan();
		if (!Satchel_ReapScan()) return;
		unsigned restored = 0;
		while (!g_satchelEdits.empty())
		{
			Satchel_RestoreLastEdit();
			if (++restored == 16 || Satchel_BudgetExpired(deadline)) return;
		}
		g_satchelWasPlaying = true;
		Satchel_StartScan();
	}
	SatchelTrimInventory inventory;
	if (!g_satchelPendingTrim.empty()) Satchel_ReadTrimInventory(inventory);
	if (!g_satchelPendingTrim.empty() && inventory.ready)
	{
		for (unsigned i = 0; i < 4 && !g_satchelPendingTrim.empty(); ++i)
		{
			Satchel_TrimDeferred(g_satchelPendingTrim.back(), inventory);
			g_satchelPendingTrim.pop_back();
			if (Satchel_BudgetExpired(deadline)) return;
		}
	}
	if (!g_satchelScan)
	{
		if (g_satchelPendingTrim.empty() || !inventory.ready)
			g_satchelNextPoll = now + 250;
		return;
	}

	auto &scan = *g_satchelScan;
	SatchelCandidate candidate;
	unsigned processed = 0;
	while (!scan.cached.empty() && (scan.global || g_satchelRemaining))
	{
		candidate = scan.cached.back();
		scan.cached.pop_back();
		Satchel_ApplyCandidate(candidate, inventory);
		if (++processed == 8 || Satchel_BudgetExpired(deadline)) return;
	}

	if (!scan.workerStarted)
	{
		if (!scan.global && !g_satchelRemaining)
			InterlockedExchange(&scan.done, 1);
		else if (!Satchel_StartDiscovery(scan))
			InterlockedExchange(&scan.done, 1);
	}

	while ((scan.global || g_satchelRemaining) && processed < 8 && Satchel_TakeCandidate(scan, candidate))
	{
		Satchel_ApplyCandidate(candidate, inventory);
		++processed;
		if (Satchel_BudgetExpired(deadline)) break;
	}

	if (!scan.global && !g_satchelRemaining) Satchel_CancelScan();
	const bool done = Satchel_AtomicRead(scan.done) != 0;
	const bool queueEmpty = Satchel_AtomicRead(scan.head) == Satchel_AtomicRead(scan.tail);
	if (!done)
	{
		if (queueEmpty && g_satchelPendingTrim.empty()) g_satchelNextPoll = now + 16;
		return;
	}
	if ((scan.global || g_satchelRemaining) && !queueEmpty) return;

	Satchel_ReapScan();
	g_satchelNextPoll = now + 250;
	const size_t verified = g_satchelSettings.size() - g_satchelRemaining + g_satchelGlobalResolved.size();
	if (!verified && !g_satchelRetried)
	{
		g_satchelRetried = true;
		g_satchelScanRequested = true;
		g_satchelNextPoll = now + 2000;
	}
}

namespace NoAutosaveAlert
{
	static constexpr BYTE expected[] = {
		0x44, 0x38, 0x25, 0xDB, 0x4B, 0xE5, 0x02, 0x74, 0x34, 0x44, 0x38, 0x25, 0x9E,
		0x3B, 0xDF, 0x03, 0x74, 0x2B, 0x33, 0xD2, 0x4C, 0x8D, 0x45, 0x68, 0x8D, 0x4A,
		0x2E, 0xE8, 0x2A, 0x24, 0x00, 0x00, 0x84, 0xC0, 0x0F, 0x84, 0xD4, 0x03, 0x00,
		0x00, 0x44, 0x38, 0x65, 0x68, 0x75, 0x0F, 0xC7, 0x05, 0x8E, 0x27, 0xDF, 0x03,
		0x0D, 0x00, 0x00, 0x00, 0xE9, 0xBF, 0x03, 0x00, 0x00, 0xC7, 0x05, 0x7F, 0x27,
		0xDF, 0x03, 0x06, 0x00, 0x00, 0x00, 0x44, 0x88, 0x25, 0x94, 0x4B, 0xE5, 0x02,
	};
	static constexpr size_t branch = 7;
	static constexpr BYTE skip = 0xEB;
	static_assert(sizeof(expected) == 78 && expected[branch] == 0x74, "Autosave check");

	static SRWLOCK startupLock = SRWLOCK_INIT;
	static bool scriptStarted = false;
	static BYTE *owned = nullptr;
	static BYTE *requested = nullptr;
	static ULONGLONG nextCheck = 0;
	static unsigned attempts = 0;

	static bool Supported(HMODULE image)
	{
		struct VersionInfo
		{
			WORD length, valueLength, type;
			WCHAR key[16];
			WORD padding;
			VS_FIXEDFILEINFO file;
		};
		static_assert(offsetof(VersionInfo, file) == 40, "Version resource");
		const auto resource = FindResourceW(image, MAKEINTRESOURCEW(1), MAKEINTRESOURCEW(16));
		if (!resource || SizeofResource(image, resource) < sizeof(VersionInfo)) return false;
		const auto loaded = LoadResource(image, resource);
		const auto info = loaded ? static_cast<const VersionInfo *>(LockResource(loaded)) : nullptr;
		return info && info->length >= sizeof(VersionInfo) && info->valueLength == sizeof(VS_FIXEDFILEINFO) &&
			!memcmp(info->key, L"VS_VERSION_INFO", sizeof(info->key)) &&
			info->file.dwSignature == VS_FFI_SIGNATURE && info->file.dwFileVersionMS == MAKELONG(0, 1) &&
			info->file.dwFileVersionLS == MAKELONG(50, 1491);
	}

	static BYTE *Resolve(const string &path)
	{
		char value[8] = {};
		if (GetPrivateProfileStringA("Config", "No_Autosave_Alert", "", value, sizeof(value), path.c_str()) != 1 ||
			value[0] != '1') return nullptr;
		const auto image = GetModuleHandleW(nullptr);
		if (!image || image != GetModuleHandleW(L"RDR2.exe") || !Supported(image)) return nullptr;
		return reinterpret_cast<BYTE *>(image) + 0x00BCA9E6;
	}

	static bool Swap(BYTE *address, BYTE from, BYTE to)
	{
		return static_cast<BYTE>(_InterlockedCompareExchange8(reinterpret_cast<volatile char *>(address),
			static_cast<char>(to), static_cast<char>(from))) == from;
	}

	static bool Change(BYTE *site, bool enable)
	{
		const BYTE from = enable ? expected[branch] : skip;
		const BYTE to = enable ? skip : expected[branch];
		BYTE current[sizeof(expected)];
		SIZE_T read = 0;
		const auto process = GetCurrentProcess();
		if (!ReadProcessMemory(process, site, current, sizeof(current), &read) || read != sizeof(current)) return false;
		if (current[branch] != from) return !enable;
		current[branch] = expected[branch];
		if (memcmp(current, expected, sizeof(current))) return false;

		BYTE *address = site + branch;
		DWORD previous = 0, ignored = 0;
		if (!VirtualProtect(address, 1, PAGE_EXECUTE_READWRITE, &previous)) return false;
		const bool changed = Swap(address, from, to);
		if ((!changed || FlushInstructionCache(process, address, 1)) &&
			VirtualProtect(address, 1, previous, &ignored)) return changed;
		if (changed && Swap(address, to, from)) FlushInstructionCache(process, address, 1);
		VirtualProtect(address, 1, previous, &ignored);
		return false;
	}

	static void Restore()
	{
		if (owned && Change(owned, false)) owned = nullptr;
	}

	static DWORD WINAPI EarlyStart(void *module)
	{
		BYTE *site = Resolve(GetIniPath());
		while (site)
		{
			AcquireSRWLockExclusive(&startupLock);
			const bool stop = scriptStarted || attempts >= 600;
			if (!stop)
			{
				++attempts;
				if (Change(site, true)) owned = site;
			}
			const bool done = stop || owned || attempts >= 600;
			ReleaseSRWLockExclusive(&startupLock);
			if (done) break;
			Sleep(1000);
		}
		FreeLibraryAndExitThread(static_cast<HMODULE>(module), 0);
	}

	static void Start(HMODULE module)
	{
		HMODULE hold = nullptr;
		if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(module), &hold)) return;
		const HANDLE thread = CreateThread(nullptr, 0, EarlyStart, hold, 0, nullptr);
		if (thread) CloseHandle(thread);
		else FreeLibrary(hold);
	}

	static void Configure(const string &path)
	{
		BYTE *site = Resolve(path);
		AcquireSRWLockExclusive(&startupLock);
		if (scriptStarted || !site) attempts = 0;
		scriptStarted = true;
		ReleaseSRWLockExclusive(&startupLock);
		requested = site;
		nextCheck = 0;
		if (!requested) Restore();
	}

	static void Tick()
	{
		if (!requested && !owned) return;
		const ULONGLONG now = GetTickCount64();
		if (now < nextCheck) return;
		nextCheck = now + 1000;
		if (!requested || NETWORK::NETWORK_IS_SESSION_ACTIVE() || NETWORK::NETWORK_IS_GAME_IN_PROGRESS())
		{
			Restore();
			return;
		}
		if (owned) return;
		if (attempts < 600)
		{
			++attempts;
			if (Change(requested, true)) owned = requested;
		}
		if (!owned && attempts >= 600) requested = nullptr;
	}
}

static void LoadConfig(bool newSession)
{
	string iniPath = GetIniPath();
	NoAutosaveAlert::Configure(iniPath);
	AcquireSRWLockExclusive(&WorldMarkers::markerLock);
	WorldMarkers::Reset(newSession);
	g_markers.clear();
	ReleaseSRWLockExclusive(&WorldMarkers::markerLock);
	Satchel_LoadConfig(iniPath);
	SaddleStats::Load(iniPath);
	g_gunsmithUnlocker = GetPrivateProfileIntA("Config", "Gunsmith_Unlocker", 0, iniPath.c_str()) == 1;
	g_tailorUnlocker = GetPrivateProfileIntA("Config", "Tailor_Unlocker", 0, iniPath.c_str()) == 1;
	g_functionalBandana = GetPrivateProfileIntA("Config", "Functional_Bandana", 0, iniPath.c_str()) == 1;
	g_horseMangyBackup = GetPrivateProfileIntA("Config", "Horse_Mangy_Backup", 0, iniPath.c_str()) == 1;
	Braithwaite::enabled = GetPrivateProfileIntA("Config", "Braithwaite_Horses", 0, iniPath.c_str()) == 1;
	HorseFence::enabled = GetPrivateProfileIntA("Config", "Horse_Fence", 0, iniPath.c_str()) == 1;
	g_stableUnlocker = GetPrivateProfileIntA("Config", "Stable_Unlocker", 0, iniPath.c_str()) == 1;
	g_horseRaces = GetPrivateProfileIntA("Marker", "Random_Encounters|Horse_Race", 0, iniPath.c_str()) == 1;
	g_escort = GetPrivateProfileIntA("Marker", "Random_Encounters|Escort", 0, iniPath.c_str()) == 1;
	g_horseSpawnpoints = GetPrivateProfileIntA("Marker", "Horse_Spawnpoint", 0, iniPath.c_str()) == 1;
	g_legendaryAnimals = GetPrivateProfileIntA("Marker", "Legendary_Animals", 0, iniPath.c_str()) == 1;
	g_talismansTrinkets = GetPrivateProfileIntA("Marker", "Talismans_Trinkets", 0, iniPath.c_str()) == 1;
	g_pamphlets = GetPrivateProfileIntA("Marker", "Pamphlets", 0, iniPath.c_str()) == 1;
	g_dreamcatchers = GetPrivateProfileIntA("Marker", "Dreamcatchers", 0, iniPath.c_str()) == 1;
	g_cigaretteCards = GetPrivateProfileIntA("Marker", "Cigarette_Cards", 0, iniPath.c_str()) == 1;
	g_dinosaurBones = GetPrivateProfileIntA("Marker", "Dinosaur_Bones", 0, iniPath.c_str()) == 1;
	g_rockCarvings = GetPrivateProfileIntA("Marker", "Rock_Carvings", 0, iniPath.c_str()) == 1;
	g_gangs = GetPrivateProfileIntA("Marker", "Gangs", 0, iniPath.c_str()) == 1;

	if (GetFileAttributesA(iniPath.c_str()) == INVALID_FILE_ATTRIBUTES)
		return;

	LoadKeysFromIni(iniPath);
	LoadHorseCustomStats(iniPath);

	g_bankModelHash = 0;
	g_bankPhrases.clear();
	g_bankPhraseDates.clear();
	g_outfitNpcHash = 0;
	g_outfitPhrases.clear();

	g_bankModelHash = 0x40C51B9B;
	g_bankPhrases.push_back("GREED IS NOW A VIRTUE");
	g_bankPhrases.push_back("THE ROOT OF ALL EVIL, WE THANK YOU!");
	g_bankPhraseDates.resize(g_bankPhrases.size(), "");

	g_outfitNpcHash = 0x2AE5771F;
	g_outfitPhrases.push_back("VANITY. ALL IS VANITY");

	for (size_t i = 0; i < g_bankPhrases.size(); i++)
	{
		char key[32];
		sprintf_s(key, "500(%d)", (int)i + 1);
		char buf[32];
		GetPrivateProfileStringA("Cheat", key, "", buf, sizeof(buf), iniPath.c_str());
		if (buf[0] != '\0')
		{
			g_bankPhraseDates[i] = buf;
		}
	}

	g_tonics.clear();
	g_tonicsConfigLoaded = false;

	char tonicsBuf[128];
	GetPrivateProfileStringA("Config", "Tonics", "", tonicsBuf, sizeof(tonicsBuf), iniPath.c_str());
	string tonicsVal = Trim(string(tonicsBuf));
	if (!tonicsVal.empty())
	{
		size_t pipe = tonicsVal.find('|');
		bool enabled = false;
		int price = 0;
		if (pipe != string::npos)
		{
			string enabledStr = Trim(tonicsVal.substr(0, pipe));
			if (enabledStr == "1") enabled = true;
			string priceStr = Trim(tonicsVal.substr(pipe + 1));
			string numStr;
			for (char c : priceStr)
				if (isdigit(c)) numStr += c;
			price = numStr.empty() ? 0 : atoi(numStr.c_str());
		}
		else
		{
			if (tonicsVal == "1") enabled = true;
		}

		if (enabled)
		{
		auto LoadTonicLocalized = [&](const char *itemLabel, const char *fallbackName, const char *itemHashStr) -> TonicEntry
		{
			TonicEntry t;
			t.name = fallbackName;
			t.itemHash = GAMEPLAY::GET_HASH_KEY(const_cast<char *>(itemHashStr));
			t.enabled = enabled;
			t.price = price;
			char buf[32];
			sprintf_s(buf, "$%d,%02d", price / 100, price % 100);
			t.priceDisplay = buf;

			if (invoke<BOOL>(0x73C258C68D6F55B6ull, itemLabel) == FALSE)
			{
				t.displayName = fallbackName;
			}
			else
			{
				const char *locText = invoke<const char *>(0xCFEDCCAD3C5BA90Dull, itemLabel);
				string locName = TrimText(locText);
				t.displayName = !locName.empty() ? locName : fallbackName;
			}
			return t;
		};

		TonicEntry t1 = LoadTonicLocalized("CONSUMABLE_AGED_PIRATE_RUM", "Aged Pirate Rum", "CONSUMABLE_AGED_PIRATE_RUM");
		g_tonics.push_back(t1);

		TonicEntry t2 = LoadTonicLocalized("CONSUMABLE_GINSENG_ELIXIER", "Ginseng Elixir", "CONSUMABLE_GINSENG_ELIXIER");
		g_tonics.push_back(t2);

		TonicEntry t3 = LoadTonicLocalized("CONSUMABLE_VALERIAN_ROOT", "Valerian Root", "CONSUMABLE_VALERIAN_ROOT");
		g_tonics.push_back(t3);

		g_tonicsConfigLoaded = true;
		}
	}

	g_stables.clear();
	Braithwaite::shopModels.clear();
	HorseFence::stableIndex = -1;
	g_startSpawns.clear();
	g_markerToggle = 0;

	ifstream file(iniPath);
	if (!file.is_open()) return;

	StableZone *currentStable = nullptr;
	bool inSpawnSection = false;
	bool inMarkerSection = false;
	string line;

	auto parseHorseLine = [&](const string &modelLine, const string &valueLine)
	{
		if (modelLine.empty() || valueLine.empty()) return;
		HorseEntry entry;
		entry.model = modelLine;

		size_t semicolon = valueLine.find(';');
		if (semicolon != string::npos)
		{
			string rawDisplayName = Trim(valueLine.substr(0, semicolon));
			constexpr char placeholder[] = " (HORSE_GENDER_UNKNOWN)";
			constexpr size_t suffix = sizeof(placeholder) - 1;
			if (HorseFence::stableIndex >= 0 && currentStable == &g_stables[HorseFence::stableIndex] &&
				rawDisplayName.size() > suffix && !_stricmp(rawDisplayName.c_str() + rawDisplayName.size() - suffix, placeholder))
				rawDisplayName.resize(rawDisplayName.size() - suffix);

			if (rawDisplayName.size() > 6 && rawDisplayName.compare(0, 6, "BREED_") == 0)
			{
				size_t parenOpen = rawDisplayName.find(" (");
				if (HorseFence::stableIndex >= 0 && currentStable == &g_stables[HorseFence::stableIndex])
				{
					const string key = rawDisplayName.substr(0, parenOpen);
					if (key.find('_', 6) == string::npos) entry.fenceBreed = Joaat(key.c_str());
				}
				size_t parenClose = rawDisplayName.find(')', parenOpen);
				if (parenOpen != string::npos && parenClose != string::npos)
				{
					string breedKey = rawDisplayName.substr(6, parenOpen - 6);
					string genderKey = rawDisplayName.substr(parenOpen + 2, parenClose - parenOpen - 2);
					if (parenClose + 1 == rawDisplayName.size() && !_stricmp(genderKey.c_str(), "Braithwaite"))
					{
						if (!Braithwaite::enabled) return;
						const auto model = Joaat(modelLine.c_str());
						if (!STREAMING::IS_MODEL_IN_CDIMAGE(model) || !STREAMING::IS_MODEL_VALID(model) ||
							!invoke<BOOL>(0x772A1969F649E902ull, model)) return;
						Braithwaite::shopModels.insert(model);
						entry.braithwaite = true;
					}

					string breedLocalized = LocalizedBreedName(breedKey);
					string genderLocalized = entry.braithwaite ? "Braithwaite" : LocalizedGenderName(genderKey);

					if (!breedLocalized.empty() && !genderLocalized.empty())
					{
						entry.displayName = breedLocalized + " (" + genderLocalized + ")";
					}
					else if (!breedLocalized.empty())
					{
						entry.displayName = breedLocalized;
					}
					else
					{
						entry.displayName = rawDisplayName;
					}
				}
				else
				{
					string breedLocalized = LocalizedBreedName(rawDisplayName.substr(6));
					entry.displayName = !breedLocalized.empty() ? breedLocalized : rawDisplayName;
				}
			}
			else
			{
				entry.displayName = rawDisplayName;
			}

			string remainder = Trim(valueLine.substr(semicolon + 1));

			size_t semicolon2 = remainder.find(';');
			if (semicolon2 != string::npos)
			{
				string genderStr = Trim(remainder.substr(0, semicolon2));
				string rawPrice = Trim(remainder.substr(semicolon2 + 1));
				string lower = genderStr;
				for (auto &c : lower) c = (char)tolower((unsigned char)c);
				if (lower == "male") entry.gender = 1;
				else if (lower == "female") entry.gender = 0;
				else if (lower == "unknown") entry.gender = -2;

				int multiplier = 1;
				size_t starPos = rawPrice.find('*');
				if (starPos != string::npos)
				{
					string multStr = rawPrice.substr(starPos + 1);
					multiplier = atoi(multStr.c_str());
					if (multiplier < 1) multiplier = 1;
					rawPrice = rawPrice.substr(0, starPos);
				}
				string numStr;
				for (char c : rawPrice)
					if (isdigit(c)) numStr += c;
				int basePrice = numStr.empty() ? 0 : atoi(numStr.c_str());
				entry.price = basePrice * multiplier;
				char displayBuf[32];
				sprintf_s(displayBuf, "$%d,%02d", entry.price / 100, entry.price % 100);
				entry.priceDisplay = displayBuf;
			}
			else
			{
				string rawPrice = remainder;
				int multiplier = 1;
				size_t starPos = rawPrice.find('*');
				if (starPos != string::npos)
				{
					string multStr = rawPrice.substr(starPos + 1);
					multiplier = atoi(multStr.c_str());
					if (multiplier < 1) multiplier = 1;
					rawPrice = rawPrice.substr(0, starPos);
				}
				string numStr;
				for (char c : rawPrice)
					if (isdigit(c)) numStr += c;
				int basePrice = numStr.empty() ? 0 : atoi(numStr.c_str());
				entry.price = basePrice * multiplier;
				char displayBuf[32];
				sprintf_s(displayBuf, "$%d,%02d", entry.price / 100, entry.price % 100);
				entry.priceDisplay = displayBuf;
			}
		}
		else
		{
			entry.displayName = Trim(valueLine);
			entry.priceDisplay = "$0";
			entry.price = 0;
		}
		if (entry.displayName.empty())
			entry.displayName = modelLine;
		currentStable->horses.push_back(entry);
	};

	while (getline(file, line))
	{
		line = Trim(line);
		if (line.empty() || line[0] == ';') continue;

		if (line[0] == '[')
		{
			currentStable = nullptr;
			inSpawnSection = false;
			inMarkerSection = false;

			size_t closeBracket = line.find(']');
			if (closeBracket == string::npos) continue;

			string inner = Trim(line.substr(1, closeBracket - 1));
			if (_stricmp(inner.c_str(), "Horse_Fence") == 0)
			{
				if (!HorseFence::enabled || HorseFence::stableIndex >= 0) continue;
				HorseFence::stableIndex = int(g_stables.size());
				g_stables.emplace_back();
				currentStable = &g_stables.back();
				currentStable->name = "BLIP_SHOP_HORSE_FENCING";
				currentStable->isNpcMode = true;
				currentStable->modelHash = HorseFence::clayModel;
				currentStable->hasSpawnPos = true;
				currentStable->spawnX = 722.0f;
				currentStable->spawnY = -831.0f;
				currentStable->spawnZ = 50.0f;
				continue;
			}

			size_t eqPos = inner.find('=');

			if (inner == "Spawn")
			{
				inSpawnSection = true;
				continue;
			}

		if (inner == "Marker")
		{
			inMarkerSection = true;
			continue;
		}

			if (eqPos == string::npos) continue;

			string sectionName = Trim(inner.substr(0, eqPos));

			if (sectionName == "Keys" || sectionName == "Horses" || sectionName == "Stables" || sectionName == "Config") continue;

			string value = Trim(inner.substr(eqPos + 1));

			StableZone zone;
			zone.isNpcMode = false;
			zone.modelHash = 0;
			zone.hasSpawnPos = false;
			zone.hasZonePos = false;
			zone.range = 1.0f;

			bool hasCoordMarker = (value.find("X:") != string::npos || value.find("x:") != string::npos
				|| value.find("Y:") != string::npos || value.find("y:") != string::npos);

			if (hasCoordMarker && value.find('~') == string::npos &&
				(value.size() > 1 && value[1] == ':') && count(value.begin(), value.end(), ';') == 2)
			{
				if (!ParseStableHeader(sectionName, value, zone)) continue;
			}
			else if (hasCoordMarker)
			{
				bool pureCoords = (value.find("X:") == 0 || value.find("x:") == 0
					|| value.find("Y:") == 0 || value.find("y:") == 0);
				if (pureCoords)
				{
					bool isModelSection = (sectionName.size() > 2 && sectionName[0] == '0' && (sectionName[1] == 'x' || sectionName[1] == 'X'));
					if (isModelSection)
					{
						zone.isNpcMode = true;
						zone.hasZonePos = true;
						zone.modelHash = (DWORD)strtoul(sectionName.c_str(), nullptr, 16);
						zone.range = 30.0f;
						zone.hasSpawnPos = false;
						stringstream ss(value);
						string field;
						int coordIdx = 0;
						while (getline(ss, field, ';'))
						{
							field = Trim(field);
							if (field.empty()) continue;
							if (field.size() >= 2 && field[1] == ':')
							{
								string valStr = field.substr(2);
								size_t tilde = valStr.find('~');
								float val = (float)atof(valStr.substr(0, tilde).c_str());
								if (tilde != string::npos)
									zone.range = (float)atof(valStr.substr(tilde + 1).c_str());
								if (coordIdx < 3)
								{
									if (field[0] == 'X' || field[0] == 'x') zone.x = val;
									else if (field[0] == 'Y' || field[0] == 'y') zone.y = val;
									else if (field[0] == 'Z' || field[0] == 'z') zone.z = val;
									coordIdx++;
								}
								else
								{
									if (field[0] == 'X' || field[0] == 'x') zone.spawnX = val;
									else if (field[0] == 'Y' || field[0] == 'y') zone.spawnY = val;
									else if (field[0] == 'Z' || field[0] == 'z') zone.spawnZ = val;
									zone.hasSpawnPos = true;
								}
							}
							else if (field[0] == '~')
							{
								zone.range = (float)atof(field.c_str() + 1);
							}
							else if (field[0] == '"')
							{
								zone.name = field;
								coordIdx = 3;
							}
						}
					}
					else
					{
						zone.name = sectionName;
						stringstream ss(value);
						string field;
						while (getline(ss, field, ';'))
						{
							field = Trim(field);
							if (field.size() >= 2 && field[1] == ':')
							{
								float val = (float)atof(field.substr(2).c_str());
								if (field[0] == 'X' || field[0] == 'x') zone.x = val;
								else if (field[0] == 'Y' || field[0] == 'y') zone.y = val;
								else if (field[0] == 'Z' || field[0] == 'z') zone.z = val;
							}
							else
							{
								zone.range = (float)atof(field.c_str());
							}
						}
						if (zone.range <= 0.0f) zone.range = 1.0f;
					}
				}
				else
				{
					zone.isNpcMode = true;
					if (sectionName.size() > 2 && sectionName[0] == '0' && (sectionName[1] == 'x' || sectionName[1] == 'X'))
						zone.modelHash = (DWORD)strtoul(sectionName.c_str(), nullptr, 16);
					else
						zone.modelHash = GAMEPLAY::GET_HASH_KEY(const_cast<char *>(sectionName.c_str()));
					zone.range = 2.0f;
					stringstream ss(value);
					string parts[8];
					int partCount = 0;
					string token;
					while (getline(ss, token, ';') && partCount < 8)
					{
						parts[partCount] = Trim(token);
						partCount++;
					}
					int pi = 0;
					if (partCount >= 2)
					{
						token = parts[0];
						if (token.size() >= 2 && token[0] == '"')
						{
							zone.name = token;
							pi = 1;
						}
						else
						{
							token = parts[1];
							zone.name = token;
							pi = 2;
						}
						for (int fi = pi; fi < partCount; fi++)
						{
							string &f = parts[fi];
							if (f.size() >= 2 && f[1] == ':')
							{
								float val = (float)atof(f.substr(2).c_str());
								if (f[0] == 'X' || f[0] == 'x') zone.spawnX = val;
								else if (f[0] == 'Y' || f[0] == 'y') zone.spawnY = val;
								else if (f[0] == 'Z' || f[0] == 'z') zone.spawnZ = val;
							}
						}
						zone.hasSpawnPos = true;
					}
					else if (partCount == 1)
					{
						token = parts[0];
						zone.name = token;
					}
				}
			}
			else
			{
				zone.isNpcMode = true;
				if (sectionName.size() > 2 && sectionName[0] == '0' && (sectionName[1] == 'x' || sectionName[1] == 'X'))
					zone.modelHash = (DWORD)strtoul(sectionName.c_str(), nullptr, 16);
				else
					zone.modelHash = GAMEPLAY::GET_HASH_KEY(const_cast<char *>(sectionName.c_str()));
				zone.range = 2.0f;
				stringstream ss(value);
				string parts[8];
				int partCount = 0;
				string token;
				while (getline(ss, token, ';') && partCount < 8)
				{
					parts[partCount] = Trim(token);
					partCount++;
				}
				if (partCount >= 2)
				{
					token = parts[0];
					if (token.size() >= 2 && token[0] == '"')
					{
						zone.name = token;
					}
					else
					{
						token = parts[1];
						zone.name = token;
					}
				}
				else if (partCount == 1)
				{
					token = parts[0];
					zone.name = token;
				}
			}

			g_stables.push_back(zone);
			currentStable = &g_stables.back();
			continue;
		}

		if (inSpawnSection)
		{
			size_t eq = line.find('=');
			if (eq == string::npos) continue;
			string model = Trim(line.substr(0, eq));
			string value = Trim(line.substr(eq + 1));
			SpawnEntry entry;
			entry.model = model;
			stringstream ss(value);
			string field;
			while (getline(ss, field, ';'))
			{
				field = Trim(field);
				if (field.size() >= 2 && field[1] == ':')
				{
					float val = (float)atof(field.substr(2).c_str());
					if (field[0] == 'X' || field[0] == 'x') entry.x = val;
					else if (field[0] == 'Y' || field[0] == 'y') entry.y = val;
					else if (field[0] == 'Z' || field[0] == 'z') entry.z = val;
					else if (field[0] == 'W' || field[0] == 'w') { entry.w = val; entry.hasHeading = true; }
				}
				else
				{
					string lower = field;
					for (auto &c : lower) c = (char)tolower((unsigned char)c);
					if (lower == "male")
						entry.gender = 1;
					else if (lower == "female")
						entry.gender = 0;
					else if (lower == "unknown")
						entry.gender = -2;
				}
			}
			g_startSpawns.push_back(entry);
			continue;
		}

		if (inMarkerSection)
		{
			size_t eq = line.find('=');
			if (eq == string::npos) continue;
			string name = Trim(line.substr(0, eq));
			string rest = Trim(line.substr(eq + 1));
			if (name.empty() || rest.empty()) continue;

			if (name == "MarkerToggle")
			{
				if (rest[0] == '0' && (rest.size() > 1 && (rest[1] == 'x' || rest[1] == 'X')))
					g_markerToggle = (int)strtol(rest.c_str(), nullptr, 16);
				else
					g_markerToggle = atoi(rest.c_str());
				continue;
			}

			if (_stricmp(name.c_str(), "Pamphlets") == 0 ||
				_stricmp(name.c_str(), "Gangs") == 0 ||
				_stricmp(name.c_str(), "Dreamcatchers") == 0 ||
				_stricmp(name.c_str(), "Cigarette_Cards") == 0 ||
				_stricmp(name.c_str(), "Dinosaur_Bones") == 0 ||
				_stricmp(name.c_str(), "Rock_Carvings") == 0 ||
				_stricmp(name.c_str(), "Talismans_Trinkets") == 0 ||
				_stricmp(name.c_str(), "Random_Encounters|Horse_Race") == 0 ||
				_stricmp(name.c_str(), "Random_Encounters|Escort") == 0 ||
				_stricmp(name.c_str(), "Horse_Spawnpoint") == 0 ||
				_stricmp(name.c_str(), "Legendary_Animals") == 0 ||
				_strnicmp(name.c_str(), "CMPNDM_LEGENDARY_", sizeof("CMPNDM_LEGENDARY_") - 1) == 0) continue;

			const size_t eq2 = rest.find('=');
			if (eq2 == string::npos || name.find_first_of("()") != string::npos) continue;
			const size_t eq3 = rest.find('=', eq2 + 1);
			const string coordStr = Trim(rest.substr(eq2 + 1, eq3 - eq2 - 1));
			if (coordStr.empty() || coordStr.find_first_of("()") != string::npos) continue;
			string items;
			if (eq3 != string::npos)
			{
				const string suffix = Trim(rest.substr(eq3 + 1));
				if (suffix.size() < 3 || suffix.front() != '(' || suffix.back() != ')') continue;
				items = suffix.substr(1, suffix.size() - 2);
			}
			MarkerEntry marker;
			marker.name = name;
			marker.sprite = ParseBlipSprite(rest);
			{
				stringstream ss(coordStr);
				string field;
				while (getline(ss, field, ';'))
				{
					field = Trim(field);
					if (field.size() >= 2 && field[1] == ':')
					{
						float val = (float)atof(field.substr(2).c_str());
						if (field[0] == 'X' || field[0] == 'x') marker.x = val;
						else if (field[0] == 'Y' || field[0] == 'y') marker.y = val;
						else if (field[0] == 'Z' || field[0] == 'z') marker.z = val;
					}
				}
			}

			WorldMarkers::AddMarker(marker, items);
			continue;
		}

		if (!currentStable) continue;

		size_t eq = line.find('=');
		if (eq == string::npos) continue;
		parseHorseLine(Trim(line.substr(0, eq)), Trim(line.substr(eq + 1)));
	}

	file.close();
	HorseFence::Configure();
	WorldMarkers::AddEncounters();
	if (g_talismansTrinkets) WorldMarkers::AddTrinkets(iniPath);
	if (g_horseSpawnpoints) WorldMarkers::AddHorseSpawnpoints();
	if (g_legendaryAnimals) WorldMarkers::AddHunts();
	WorldMarkers::AddCollectibles();
}

void DrawText(float x, float y, char *str);
void DrawRect(float lineLeft, float lineTop, float lineWidth, float lineHeight, int r, int g, int b, int a);

class MenuBase;
class MenuController;

struct ColorRgba
{
	byte	r, g, b, a;
};

namespace F2Menu
{
	static constexpr float rowHeight = 0.040f, listTop = 0.221f, right = 0.947f, inset = 0.007f;
	static constexpr ColorRgba white{255, 255, 255, 255}, ivory{227, 225, 218, 255};
	static constexpr ColorRgba unavailable{255, 32, 27, 255}, muted{153, 150, 144, 255};
	static constexpr ColorRgba red{198, 4, 8, 255};

	struct Atlas
	{
		char *name;
		bool requested = false, loaded = false;

		explicit Atlas(const char *id) : name(const_cast<char *>(id)) {}

		void Update(bool visible)
		{
			if (!visible)
			{
				if (requested) TEXTURE::SET_STREAMED_TEXTURE_DICT_AS_NO_LONGER_NEEDED(name);
				requested = loaded = false;
				return;
			}
			if (!requested)
			{
				TEXTURE::REQUEST_STREAMED_TEXTURE_DICT(name, FALSE);
				requested = true;
			}
			loaded = TEXTURE::HAS_STREAMED_TEXTURE_DICT_LOADED(name) != FALSE;
		}

		void Draw(const char *sprite, float x, float y, float w, float h, ColorRgba c) const
		{
			GRAPHICS::DRAW_SPRITE(name, const_cast<char *>(sprite), x + w * 0.5f, y + h * 0.5f,
				w, h, 0.0f, c.r, c.g, c.b, c.a, FALSE);
		}
	};

	static Atlas ink("generic_textures"), frame("menu_textures");
	static Atlas cores("rpg_menu_item_effects");

	static void Brush(const char *sprite, float x, float y, float w, float h, ColorRgba c)
	{
		if (ink.loaded) ink.Draw(sprite, x, y, w, h, c);
		else DrawRect(x, y, w, h, c.r, c.g, c.b, c.a);
	}

	static void Highlight(float x, float y, float w, float height = rowHeight)
	{
		Brush("selection_box_bg_1d", x, y, w, height, {49, 46, 45, 208});
		if (frame.loaded)
		{
			constexpr float side = 0.012f, edge = 0.021f;
			frame.Draw("crafting_highlight_l", x - side * 0.55f, y, side, height, red);
			frame.Draw("crafting_highlight_r", x + w - side * 0.45f, y, side, height, red);
			frame.Draw("crafting_highlight_t", x - 0.001f, y - edge * 0.25f, w + 0.002f, edge, red);
			frame.Draw("crafting_highlight_b", x - 0.001f, y + height - edge * 0.69f, w + 0.002f, edge, red);
		}
		else
		{
			DrawRect(x, y, w, 0.003f, red.r, red.g, red.b, red.a);
			DrawRect(x, y + height - 0.003f, w, 0.003f, red.r, red.g, red.b, red.a);
			DrawRect(x, y, 0.002f, height, red.r, red.g, red.b, red.a);
			DrawRect(x + w - 0.002f, y, 0.002f, height, red.r, red.g, red.b, red.a);
		}
	}

	static void Text(float x, float y, const char *text, float scale, ColorRgba c, bool center = false)
	{
		UI::SET_TEXT_SCALE(0.0f, scale);
		UI::SET_TEXT_COLOR_RGBA(c.r, c.g, c.b, c.a);
		UI::SET_TEXT_DROPSHADOW(0, 0, 0, 0, 0);
		UI::SET_TEXT_CENTRE(center);
		DrawText(x, y, const_cast<char *>(text));
		if (center) UI::SET_TEXT_CENTRE(FALSE);
	}

	static float Units(const string &s)
	{
		float units = 0.0f;
		for (unsigned char ch : s)
		{
			if ((ch & 0xC0) == 0x80) continue;
			if (ch >= 0xE0) units += 1.8f;
			else if (strchr(" .,:;!|'ijlI()", ch)) units += 0.58f;
			else if (strchr("WwMm@", ch)) units += 1.4f;
			else units += 1.0f;
		}
		return units;
	}

	static float Fit(const string &label, float space, float scale)
	{
		return (std::min)(scale, space * 49.0f / (std::max)(1.0f, Units(label)));
	}

	static void Label(float x, float mid, const string &value, float scale, ColorRgba color,
		bool center = false, bool title = false)
	{
		const float y = mid - scale * 0.049f;
		Text(x, y, value.c_str(), scale, color, center);
		if (title) Text(x + 0.0008f, y, value.c_str(), scale, color, center);
	}

	static void Backdrop(float x, float y, float w, float h)
	{
		Brush("inkroller_1a", x - 0.030f, y, w + 0.060f, h, {0, 0, 0, 245});
		DrawRect(x - 0.006f, y + 0.022f, w + 0.012f, h - 0.044f, 2, 2, 2, 158);
	}

	static void Banner(float x, float y, float w, const string &label, bool stable)
	{
		constexpr float h = 0.100f;
		if (ink.loaded) ink.Draw("menu_header_1a", x, y, w, h, white);
		const size_t split = label.find('|');
		if (stable && split != string::npos)
		{
			const string first = label.substr(0, split), second = label.substr(split + 1);
			Label(x + w * 0.5f, y + 0.038f, first, Fit(first, w - 0.043f, 0.412f), white, true, true);
			Label(x + w * 0.5f, y + 0.077f, second, Fit(second, w - 0.043f, 0.342f), ivory, true, true);
			return;
		}
		const float scale = Fit(label, w - 0.037f, 0.64f) * (stable ? 0.78f : 1.0f);
		Label(x + w * 0.5f, y + h * 0.56f, label, scale, white, true, true);
	}

	static void Line(float x, float y, float w)
	{
		Brush("list_item_h_line_narrow", x, y - 0.002f, w, 0.004f, {210, 206, 202, 187});
	}

	static void Tabs(float mid, const string &caption, int page)
	{
		const float offset = (std::min)(0.111f, 0.020f + Units(caption) * 0.00365f);
		Label(mid, 0.176f, caption, Fit(caption, 2 * offset - 0.031f, 0.36f), white, true, true);
		for (int i = 0; i < 2; ++i)
		{
			const float sign = i ? 1.0f : -1.0f;
			const float x = mid + sign * offset;
			DrawRect(x - 0.009f, 0.160f, 0.018f, 0.029f, 235, 234, 229, 255);
			Label(x, 0.1745f, i ? "E" : "Q", 0.255f, {8, 6, 5, 255}, true, true);
			Brush("filter_dot", mid + sign * 0.0042f - 0.0024f, 0.200f, 0.0048f, 0.0077f,
				i == page ? white : ColorRgba{103, 100, 98, 255});
		}
	}

	struct Preview
	{
		int values[4] = {};
		string handling, coat;
	};

	static Preview ReadPreview(string model);

	static constexpr float priceRight = right - 0.010f;

	static float PriceWidth(const string &price)
	{
		const size_t pos = price.find_last_of(",.");
		return pos != string::npos && pos + 3 == price.size() ?
			0.021f * (float(pos) + 1.5f) : 0.020f * Units(price);
	}

	static void Price(float mid, const string &price, float scale, ColorRgba color, float end = priceRight)
	{
		const size_t separator = price.find_last_of(",.");
		if (separator == string::npos || separator + 3 != price.size())
		{
			Label(end - Units(price) * scale * 0.010f, mid, price, scale, color, true);
			return;
		}
		const float digit = scale * 0.021f;
		const float fraction = end - digit * 0.70f;
		const float integer = end - digit * (1.50f + float(separator) * 0.5f);
		char dollars[32] = {};
		if (separator >= sizeof(dollars)) return;
		memcpy(dollars, price.data(), separator);
		Text(integer, mid - scale * 0.049f, dollars, scale, color, true);
		Text(integer + 0.0006f, mid - scale * 0.049f, dollars, scale, color, true);
		Text(fraction, mid - scale * 0.042f, price.c_str() + separator + 1, scale * 0.67f, color, true);
		DrawRect(fraction - digit * 0.65f, mid + scale * 0.013f, digit * 1.3f, 0.0015f, color.r, color.g, color.b, color.a);
	}

	static void Bar(float mid, int level)
	{
		constexpr float step = 0.012f;
		for (int i = 0; i < 10; ++i)
		{
			const int shade = i < level ? 236 : 82;
			DrawRect(right - inset - (10 - i) * step, mid - 0.0037f, step - 0.0015f, 0.0074f,
				shade, shade, shade, 245);
		}
	}

	static void Core(float x, int value, const char *symbol)
	{
		if (!cores.loaded) return;
		char tank[24];
		sprintf_s(tank, "rpg_tank_%d", value);
		cores.Draw(tank, x - 0.019f, 0.659f, 0.038f, 0.061f, white);
		cores.Draw(symbol, x - 0.019f, 0.659f, 0.038f, 0.061f, white);
	}

	struct Layout
	{
		float width = 0.252f;
		bool horses;
		string buy, subtitle, description, speed, acceleration, handling;

		explicit Layout(bool stable, bool fence = false) : horses(stable)
		{
			if (!horses) return;
			buy = LocalizedMenuTitle("SHOP_BUY", "Buy");
			subtitle = LocalizedMenuTitle("HORSE_SHOP_BUY_HORSE", "Buy Horses");
			if (!fence) description = LocalizedMenuTitle("HORSE_SHOP_BUY_HORSE_DESC", "View the horses available for purchase.");
			speed = LocalizedMenuTitle("HORSE_STAT_SPEED", "Speed");
			acceleration = LocalizedMenuTitle("HORSE_STAT_ACCELERATION", "Acceleration");
			handling = LocalizedMenuTitle("HORSE_STAT_HANDLING", "Handling");
		}

		void Include(const string &name, const string &price, bool gender = false)
		{
			const float needed = (Units(name) + (gender ? 9.0f : 0.0f)) * 0.0058f + Units(price) * 0.0084f + 0.028f;
			width = (std::max)(width, (std::min)(needed, horses ? 0.31f : 0.375f));
		}

		void Row(float y, const string &name, const string &price, bool active, ColorRgba color) const
		{
			const float x = right - width, mid = y + rowHeight * 0.5f;
			if (active) Highlight(x, y, width);
			else Brush("selection_box_bg_1d", x, y + 0.0015f, width, rowHeight - 0.003f, {51, 49, 49, 167});
			if (active) color = white;
			const float space = width - 0.029f - float(price.size()) * 0.009f;
			Label(x + inset, mid, name, Fit(name, space, 0.33f), color);
			Price(mid, price, 0.425f, color);
		}

		void Details(const Preview &horse, const string &price, const string &regular) const
		{
			const float x = right - width + inset, mid = right - width * 0.5f;
			if (!horse.coat.empty())
				Label(mid, 0.638f, horse.coat, Fit(horse.coat, width - 0.025f, 0.278f), ivory, true);
			Core(mid - 0.022f, horse.values[1], "stamina_horse");
			Core(mid + 0.022f, horse.values[0], "health_horse");

			const float room = width - 0.145f;
			Label(x, 0.752f, speed, Fit(speed, room, 0.32f), ivory);
			Bar(0.752f, horse.values[2]);
			Label(x, 0.788f, acceleration, Fit(acceleration, room, 0.32f), ivory);
			Bar(0.788f, horse.values[3]);
			Label(x, 0.824f, handling, Fit(handling, room, 0.32f), ivory);
			const float scale = Fit(horse.handling, 0.119f, 0.32f);
			Label(right - inset - 0.0104f * scale * Units(horse.handling), 0.824f, horse.handling, scale, ivory, true);
			Line(right - width, 0.852f, width);
			constexpr float y = 0.874f, gap = 0.006f;
			float priceScale = 0.455f, buyRoom = room;
			if (!regular.empty())
			{
				const float normal = PriceWidth(regular), special = PriceWidth(price);
				priceScale = (std::min)(priceScale, (width - 0.109f) / (normal + special));
				const float end = priceRight - special * priceScale - gap;
				const float start = end - normal * priceScale;
				buyRoom = start - x - 0.010f;
				Price(y, regular, priceScale, {123, 120, 116, 255}, end);
				DrawRect(start, y - priceScale * 0.014f - 0.001f, end - start, 0.0023f, 169, 165, 159, 245);
			}
			Label(x, y, buy, Fit(buy, buyRoom, 0.34f), white, false, true);
			Price(y, price, priceScale, white);
			Line(right - width, 0.897f, width);
			if (!description.empty()) Label(mid, 0.922f, description, Fit(description, width - 0.02f, 0.292f), ivory, true);
		}
	};
}

class MenuItemBase
{
	MenuBase *m_menu = nullptr;
protected:
	void WaitAndDraw(int ms);
public:
	virtual ~MenuItemBase() {}
	virtual void OnDraw(float lineTop, bool active) = 0;
	virtual void OnSelect() = 0;
	virtual bool IsSelectable() = 0;

	void SetMenu(MenuBase *menu) { m_menu = menu; }
	MenuBase *GetMenu() { return m_menu; }
};

static constexpr int MenuBase_linesPerScreen = 10;

static wstring HorseFenceSortName(const string &name);

static string MenuHeading(const string &title)
{
	wstring upper = HorseFenceSortName(title);
	if (upper.empty()) return title;
	CharUpperBuffW(&upper[0], DWORD(upper.size()));
	const int length = WideCharToMultiByte(CP_UTF8, 0, upper.data(), int(upper.size()), nullptr, 0, nullptr, nullptr);
	if (length <= 0) return title;
	string result(length, '\0');
	WideCharToMultiByte(CP_UTF8, 0, upper.data(), int(upper.size()), &result[0], length, nullptr, nullptr);
	return result;
}

class MenuBase
{
	struct Page
	{
		vector<MenuItemBase *> items;
		int selected = 0, first = 0;
	};
	Page m_pages[2];
	int m_tab = 0;
	string m_title, m_braithwaiteTab, m_cash;
	bool m_waitForSelectRelease = false;
	bool m_tabDown = false;
	MenuController *m_controller = nullptr;
	void MoveSelection(int direction);
public:
	F2Menu::Layout layout;
	bool IsFence() const { return !m_braithwaiteTab.empty(); }

	explicit MenuBase(const string &title, bool fence = false, bool stable = false)
		: m_title(title), m_cash(LocalizedMenuTitle("CURRENCY_CASH", "Cash")), layout(stable || fence, fence)
	{
		if (m_title.size() > 1 && m_title.front() == '"' && m_title.back() == '"')
			m_title = m_title.substr(1, m_title.size() - 2);
		if (layout.horses) m_title = MenuHeading(m_title);
		if (fence)
		{
			m_braithwaiteTab = layout.subtitle + " - " + LocalizedMenuTitle("SPEAKER_BART_BW", "Braithwaite");
			m_tabDown = IsKeyDown('Q') || IsKeyDown('E');
		}
	}
	~MenuBase()
	{
		for (auto &page : m_pages)
			for (auto *item : page.items) delete item;
	}
	void AddItem(MenuItemBase *item, bool special = false)
	{
		item->SetMenu(this);
		m_pages[special ? 1 : 0].items.push_back(item);
	}
	bool HasTabs() const { return IsFence() && !m_pages[1].items.empty(); }
	bool SwitchTab();
	void OnDraw();
	int OnInput();
	void SetController(MenuController *controller) { m_controller = controller; }
	MenuController *GetController() { return m_controller; }
};

struct MenuInputButtonState
{
	bool a, b, up, down, l, r;
};

class MenuInput
{
public:
	static bool MenuSwitchPressed()
	{
		return IsKeyJustUp(g_menuToggle);
	}
	static MenuInputButtonState GetButtonState()
	{
		return {
			IsKeyDown(g_selectKey),
			IsKeyDown(g_backKey) || MenuSwitchPressed(),
			IsKeyDown(g_upKey),
			IsKeyDown(g_downKey),
			IsKeyDown(g_rightKey),
			IsKeyDown(g_leftKey)
		};
	}
	static void MenuInputBeep()
	{
		AUDIO::STOP_SOUND_FRONTEND("NAV_RIGHT", "HUD_SHOP_SOUNDSET");
		AUDIO::PLAY_SOUND_FRONTEND("NAV_RIGHT", "HUD_SHOP_SOUNDSET", 1, 0);
	}
};

class MenuController
{
	std::vector<MenuBase *>		m_menuList;
	std::vector<MenuBase *>		m_menuStack;

	DWORD	m_inputTurnOnTime;


	void InputWait(int ms)		{	m_inputTurnOnTime = GetTickCount() + ms; }
	bool InputIsOnWait()		{	return m_inputTurnOnTime > GetTickCount(); }
	MenuBase *GetActiveMenu()	{	return m_menuStack.size() ? m_menuStack[m_menuStack.size() - 1] : nullptr; }
	void OnDraw()
	{
		auto menu = GetActiveMenu();
		const bool visible = menu || g_bankState == GB_KEYBOARD || g_outfitState == OUTFITS_KEYBOARD;
		F2Menu::ink.Update(visible);
		F2Menu::frame.Update(visible);
		const bool horses = menu && menu->layout.horses;
		F2Menu::cores.Update(horses);
		if (menu) menu->OnDraw();
	}
	void OnInput()
	{
		auto menu = GetActiveMenu();
		if (!menu) return;
		if (menu->SwitchTab())
		{
			InputWait(100);
			return;
		}
		if (InputIsOnWait()) return;
		if (int waitTime = menu->OnInput()) InputWait(waitTime);
	}
public:
	MenuController()
		: m_inputTurnOnTime(0) {}
	~MenuController()
	{
		for (auto *menu : m_menuList)
			delete menu;
	}
	bool HasActiveMenu()			{	return m_menuStack.size() > 0; }
	void PushMenu(MenuBase *menu)	{	if (IsMenuRegistered(menu)) m_menuStack.push_back(menu); }
	void PopMenu()
	{
		if (m_menuStack.empty()) return;
		m_menuStack.pop_back();
		if (m_menuStack.empty()) { g_activeStableIndex = -1; g_activeTonicNpc = -1; }
	}
	bool IsMenuRegistered(MenuBase *menu)
	{
		for (size_t i = 0; i < m_menuList.size(); i++)
			if (m_menuList[i] == menu)
				return true;
		return false;
	}
	void RegisterMenu(MenuBase *menu)
	{
		if (!IsMenuRegistered(menu))
		{
			if (m_menuStack.empty())
			{
				for (auto *previous : m_menuList) delete previous;
				m_menuList.clear();
			}
			menu->SetController(this);
			m_menuList.push_back(menu);
		}
	}
	void Update()
	{
		OnDraw();
		OnInput();
	}
};

static void FadeAndSpawn(const function<bool(bool)> &prepare, const function<void()> &onReveal)
{
	const DWORD start = GetTickCount();
	constexpr DWORD fade = 1500, hold = 2000, timeout = 7500;
	DWORD next = fade, reveal = 0;
	bool done = false;
	for (;;)
	{
		const DWORD elapsed = GetTickCount() - start;
		if (reveal && elapsed - reveal >= fade) break;
		CONTROLS::DISABLE_ALL_CONTROL_ACTIONS(0);
		if (!done && elapsed >= next)
		{
			done = prepare(elapsed >= fade + hold);
			next = elapsed + 80;
		}
		if (!reveal && ((done && elapsed >= fade + hold) || elapsed >= timeout))
		{
			reveal = elapsed;
			done = true;
			onReveal();
		}
		const int alpha = elapsed < fade ? int(255 * elapsed / fade) :
			reveal ? 255 - int(255 * (elapsed - reveal) / fade) : 255;
		DrawRect(0.0f, 0.0f, 1.0f, 1.0f, 0, 0, 0, alpha);
		WAIT(0);
	}
}

static int ShopCashBalance()
{
	return invoke<int>(0x0C02DABFA3B98176ull);
}

static bool ShopCanAfford(int price)
{
	return price == 0 || (price > 0 && ShopCashBalance() >= price);
}

static bool ShopTakePayment(int price)
{
	if (price == 0) return true;
	const int before = ShopCashBalance();
	if (price < 0 || before < price) return false;
	return invoke<BOOL>(0x466BC8769CF26A7Aull, price) != FALSE || ShopCashBalance() == before - price;
}

struct ShopHorse
{
	Ped ped;
	DWORD model;
};

static vector<ShopHorse> g_shopHorses;

static bool ShopHorseExists(const ShopHorse &horse)
{
	return horse.ped && ENTITY::DOES_ENTITY_EXIST(horse.ped) &&
		ENTITY::GET_ENTITY_MODEL(horse.ped) == horse.model;
}

static bool ShopMountRegistered(const ShopHorse &horse);

static void ShopGrantBond(const ShopHorse &horse)
{
	constexpr int bonding = 7;
	const Ped ped = horse.ped;
	int rank = int(ATTRIBUTE::_0xA4C8E23E29040DE0(ped, bonding));
	if (rank < 1 || int(ATTRIBUTE::_0x219DA04BAA9CB065(ped, bonding)) < 1)
	{
		const int required = int(ATTRIBUTE::_0x94A7F191DB49A44D(horse.model, bonding, 1));
		const int points = int(ATTRIBUTE::_0x219DA04BAA9CB065(ped, bonding));
		if (points < required || points < 1)
			ATTRIBUTE::_0x09A59688C26D88DF(ped, bonding, required > 0 ? required : 1);
		rank = int(ATTRIBUTE::_0xA4C8E23E29040DE0(ped, bonding));
	}
	if (rank >= 1 && rank <= 4) PED::_0xA69899995997A63B(ped, rank);
}

static void ShopHorses_Tick()
{
	if (g_shopHorses.empty()) return;
	if (DLC2::GET_IS_LOADING_SCREEN_ACTIVE())
	{
		g_shopHorses.clear();
		return;
	}
	static DWORD last = 0;
	const DWORD now = GetTickCount();
	if (now - last < 250) return;
	last = now;
	const Ped player = PLAYER::PLAYER_PED_ID();
	if (!player || !ENTITY::DOES_ENTITY_EXIST(player)) return;
	const Ped mount = PED::GET_MOUNT(player);
	const Vector3 pos = ENTITY::GET_ENTITY_COORDS(player, TRUE, TRUE);
	for (size_t i = 0; i < g_shopHorses.size();)
	{
		const ShopHorse &horse = g_shopHorses[i];
		if (ShopHorseExists(horse))
		{
			const Vector3 here = ENTITY::GET_ENTITY_COORDS(horse.ped, TRUE, TRUE);
			const float dx = pos.x - here.x, dy = pos.y - here.y;
			if (!ENTITY::IS_ENTITY_DEAD(horse.ped) && dx * dx + dy * dy < 10000.0f)
			{
				if (mount != horse.ped || !ShopMountRegistered(horse))
				{
					++i;
					continue;
				}
			}
			else
			{
				Ped release = horse.ped;
				ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&release);
			}
		}
		g_shopHorses.erase(g_shopHorses.begin() + i);
	}
}

static bool ShopHorseDelivered(const ShopHorse &horse, const Vector3 &spot)
{
	if (!ShopHorseExists(horse) || ENTITY::IS_ENTITY_DEAD(horse.ped) ||
		!ENTITY::IS_ENTITY_VISIBLE(horse.ped) || !PED::_0xA0BC8FAED8CFEB3C(horse.ped)) return false;
	const Vector3 here = ENTITY::GET_ENTITY_COORDS(horse.ped, TRUE, TRUE);
	const float dx = here.x - spot.x, dy = here.y - spot.y, dz = here.z - spot.z;
	return dx * dx + dy * dy <= 36.0f && dz * dz <= 9.0f;
}

static Vector3 ShopDropPoint(const StableZone &zone, Ped player)
{
	Vector3 p = zone.hasSpawnPos ? Vector3{zone.spawnX, zone.spawnY, zone.spawnZ} :
		ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(player, 0.0f, 3.0f, -0.3f);
	float ground = 0;
	if (GAMEPLAY::GET_GROUND_Z_FOR_3D_COORD(p.x, p.y, p.z + 4.0f, &ground, FALSE) &&
		std::fabs(ground - p.z) <= 4.0f) p.z = ground;
	return p;
}

static bool ShopDropOccupied(const Vector3 &point, Ped delivery = 0)
{
	constexpr float radius = 2.0f;
	auto atPoint = [&](Ped ped) {
		if (!ped || ped == delivery || !ENTITY::DOES_ENTITY_EXIST(ped)) return false;
		const auto pos = ENTITY::GET_ENTITY_COORDS(ped, TRUE, TRUE);
		const float x = pos.x - point.x, y = pos.y - point.y;
		return x * x + y * y <= radius * radius && std::fabs(pos.z - point.z) <= 2.5f;
	};
	for (const auto &horse : g_shopHorses)
		if (ShopHorseExists(horse) && atPoint(horse.ped)) return true;
	if (!delivery && PED::IS_ANY_PED_NEAR_POINT(point.x, point.y, point.z + 0.8f, radius)) return true;

	int peds[256];
	const int count = SafeWorldGetAllPeds(peds, _countof(peds));
	for (int i = 0; i < count && i < int(_countof(peds)); ++i)
		if (atPoint(peds[i])) return true;
	return false;
}

class MenuItemHorseSpawn : public MenuItemBase
{
	string m_model;
	int m_price;
	string m_displayName;
	string m_priceDisplay, m_regularPrice;
	int m_gender;
	bool m_braithwaite;
	int m_offer;
	int m_shownGender = -1;
	string m_stockLabel;
	F2Menu::Preview m_preview;

	bool IsSelectable() override
	{
		return m_offer < 0 || HorseFence::StockGender(m_offer) >= 0;
	}

	void OnDraw(float lineTop, bool active) override
	{
		const int gender = m_offer < 0 ? -1 : HorseFence::StockGender(m_offer);
		const bool available = m_offer < 0 || gender >= 0;
		if (gender != m_shownGender && m_gender == -2)
		{
			m_shownGender = gender;
			m_stockLabel.clear();
			if (gender >= 0)
			{
				const string label = LocalizedGenderName(gender ? "HORSE_GENDER_MALE" : "HORSE_GENDER_FEMALE");
				if (!label.empty()) m_stockLabel = m_displayName + " (" + label + ")";
			}
		}
		const string &name = m_stockLabel.empty() ? m_displayName : m_stockLabel;
		auto &layout = GetMenu()->layout;
		layout.Row(lineTop, name, m_priceDisplay, active && available, available ? F2Menu::ivory : F2Menu::unavailable);
		if (active && available)
		{
			if (m_preview.handling.empty()) m_preview = F2Menu::ReadPreview(m_model);
			layout.Details(m_preview, m_priceDisplay, m_regularPrice);
		}
	}

	void OnSelect() override
	{
		const int shop = g_activeStableIndex;
		if (shop < 0 || shop >= int(g_stables.size())) return;
		auto &zone = g_stables[shop];
		const bool clay = shop == HorseFence::stableIndex;
		const Ped playerPed = PLAYER::PLAYER_PED_ID();
		if (!ENTITY::DOES_ENTITY_EXIST(playerPed) || !ShopCanAfford(m_price)) return;
		const auto canTrade = [&](bool delivering = false) {
			if (clay) return HorseFence::CanTrade(delivering);
			return !zone.requiresVendor || (ENTITY::DOES_ENTITY_EXIST(playerPed) &&
				!DLC2::GET_IS_LOADING_SCREEN_ACTIVE() && StableVendorNearby(zone.vendor, ENTITY::GET_ENTITY_COORDS(playerPed, TRUE, TRUE)));
		};
		if (!canTrade() || ShopDropOccupied(ShopDropPoint(zone, playerPed))) return;

		const DWORD model = GAMEPLAY::GET_HASH_KEY(const_cast<char *>(m_model.c_str()));
		const Ped stock = clay ? HorseFence::StockPed(m_offer, model) : 0;
		if (clay && !stock) return;
		if (!clay)
		{
			if (!STREAMING::IS_MODEL_IN_CDIMAGE(model) || !STREAMING::IS_MODEL_VALID(model)) return;
			STREAMING::REQUEST_MODEL(model, FALSE);
			for (int n = 0; n < 500 && !STREAMING::HAS_MODEL_LOADED(model); ++n) WaitAndDraw(0);
			if (!STREAMING::HAS_MODEL_LOADED(model) || !ShopCanAfford(m_price) || !canTrade() ||
				ShopDropOccupied(ShopDropPoint(zone, playerPed)))
			{
				STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(model);
				return;
			}
		}

		const Vector3 coords = ShopDropPoint(zone, playerPed);
		STREAMING::REQUEST_COLLISION_AT_COORD(coords.x, coords.y, coords.z);
		if (auto ctrl = GetMenu()->GetController()) ctrl->PopMenu();
		ShopHorse delivery = {0, model};
		Vector3 origin = {};
		bool paid = false;
		auto prepare = [&](bool canReveal) {
			if (!canTrade(true)) return true;
			if (delivery.ped) return canReveal && ShopHorseDelivered(delivery, coords);
			if (ShopDropOccupied(coords)) return true;
			if (clay)
			{
				if (HorseFence::StockPed(m_offer, model) != stock) return true;
				origin = ENTITY::GET_ENTITY_COORDS(stock, TRUE, TRUE);
				delivery.ped = stock;
				AI::CLEAR_PED_TASKS(stock, TRUE, FALSE);
				ENTITY::SET_ENTITY_COORDS(stock, coords.x, coords.y, coords.z, FALSE, FALSE, FALSE, FALSE);
			}
			else
			{
				Ped horse = PED::CREATE_PED(model, coords.x, coords.y, coords.z, float(rand() % 360), FALSE, TRUE, FALSE, FALSE);
				if (!horse || !ENTITY::DOES_ENTITY_EXIST(horse)) return true;
				if (ENTITY::GET_ENTITY_MODEL(horse) != model)
				{
					PED::DELETE_PED(&horse);
					return true;
				}
				delivery.ped = horse;
				ENTITY::SET_ENTITY_AS_MISSION_ENTITY(horse, TRUE, FALSE);
				PED::SET_PED_VISIBLE(horse, TRUE);
				ENTITY::SET_ENTITY_VISIBLE(horse, TRUE);
				const int sex = m_gender == -2 ? int(GetTickCount64() & 1) : m_gender;
				if (sex >= 0) PED::_0x5653AB26C82938CF(horse, 0xA28B, sex == 1 ? 0.0f : 1.0f);
				PED::_0xCC8CA3E88256E58F(horse, FALSE, TRUE, TRUE, FALSE, FALSE);
				ApplyPerfectHorseStats(horse);
			}
			ENTITY::_0x9587913B9E772D29(delivery.ped, TRUE);
			AI::TASK_STAND_STILL(delivery.ped, 60000);
			return false;
		};
		FadeAndSpawn(prepare, [&]() {
			if (ShopHorseDelivered(delivery, coords) && canTrade(true) && !ShopDropOccupied(coords, delivery.ped))
				paid = ShopTakePayment(m_price);
		});
		if (!clay) STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(model);

		if (paid && ShopHorseDelivered(delivery, coords))
		{
			PED::_0xBCC76708E5677E1D(delivery.ped, FALSE);
			PED::_0x931B241409216C1F(playerPed, delivery.ped, FALSE);
			ANIMALTUNING::_0xAEB97D84CDF3C00B(delivery.ped, FALSE);
			if (stock) HorseFence::Sold(m_offer, stock);
			ShopGrantBond(delivery);
			if (stock) ApplyPerfectHorseStats(stock);
			g_shopHorses.push_back(delivery);
			if (m_braithwaite && Braithwaite::enabled)
			{
				if (!Braithwaite::HasBrand(delivery.ped)) Braithwaite::ApplyBrand(delivery.ped);
				Braithwaite::Track(delivery.ped, model, true);
			}
			return;
		}
		if (paid && m_price > 0) invoke<BOOL>(0xBC3422DC91667621ull, m_price, Joaat("ADD_REASON_DEFAULT"));
		if (!ShopHorseExists(delivery) || PED::GET_MOUNT(playerPed) == delivery.ped ||
			invoke<Ped>(0xB676EFDA03DADA52ull, delivery.ped, FALSE)) return;
		if (!stock) PED::DELETE_PED(&delivery.ped);
		else if (!PED::IS_PED_DEAD_OR_DYING(stock, TRUE))
		{
			AI::CLEAR_PED_TASKS(stock, TRUE, FALSE);
			ENTITY::SET_ENTITY_COORDS(stock, origin.x, origin.y, origin.z, FALSE, FALSE, FALSE, FALSE);
			ENTITY::_0x9587913B9E772D29(stock, TRUE);
		}
	}

public:
	MenuItemHorseSpawn(string model, int price,
		string displayName, string priceDisplay, int gender = -1,
		bool braithwaite = false,
		int offer = -1, const string &regularPrice = {})
		: m_model(model), m_price(price), m_displayName(displayName), m_priceDisplay(priceDisplay), m_regularPrice(regularPrice),
			m_gender(gender), m_braithwaite(braithwaite), m_offer(offer) {}
};

enum class TonicState { Available, NoMoney, NoSpace, Unavailable };

static int TonicCount(DWORD item)
{
	return invoke<int>(0xE787F05DFC977BDEull, kSatchelStoryInventory, item, FALSE);
}

static TonicState CheckTonic(DWORD item, int price, int &owned)
{
	if (!ShopCanAfford(price)) return TonicState::NoMoney;
	const Ped player = PLAYER::PLAYER_PED_ID();
	if (!item || !player || !ENTITY::DOES_ENTITY_EXIST(player) ||
		ITEMS::_0x13D234A2A3F66E63(player) != kSatchelStoryInventory ||
		ITEMS::_0x7C7E4AB748EA3B07()) return TonicState::Unavailable;

	static const uint32_t slot = Joaat("SLOTID_SATCHEL");
	const int capacity = Satchel_ReadCapacity(item, slot);
	owned = TonicCount(item);
	if (capacity <= 0 || owned < 0) return TonicState::Unavailable;
	return owned < capacity ? TonicState::Available : TonicState::NoSpace;
}

static bool ShopGiveTonic(DWORD item, int owned, int price)
{
	SatchelTrimInventory inventory;
	Satchel_ReadTrimInventory(inventory);
	if (!inventory.ready) return false;
	static const uint32_t slot = Joaat("SLOTID_SATCHEL");
	alignas(8) Any guid[8] = {};
	auto readStack = [&]() -> int
	{
		if (!ITEMS::_0x886DFD3E185C8A89(kSatchelStoryInventory, inventory.characterGuid, item, slot, guid) ||
			!ITEMS::_0xB881CA836CC4B6D4(guid)) return 0;
		return invoke<int>(0xC97E0D2302382211ull, kSatchelStoryInventory, guid, FALSE);
	};
	if (readStack() != owned) return false;
	if (!ITEMS::_0xCB5D11F9508A928D(kSatchelStoryInventory, guid, inventory.characterGuid,
			item, slot, 1, Joaat("ADD_REASON_PURCHASED"))) return false;
	if (readStack() != owned + 1) return false;

	if (ITEMS::_0xF9933164965533B7(kSatchelStoryInventory, guid))
		ITEMS::_0xD740F11FBC8AEF43(kSatchelStoryInventory, guid, FALSE);
	if (!ITEMS::_0xF9933164965533B7(kSatchelStoryInventory, guid) &&
		TonicCount(item) == owned + 1 && ShopTakePayment(price)) return true;
	ITEMS::_0x3E4E811480B3AE79(kSatchelStoryInventory, guid, 1, Joaat("REMOVE_REASON_DEFAULT"));
	return false;
}

class MenuItemTonic : public MenuItemBase
{
	DWORD m_itemHash;
	int m_price;
	string m_displayName;
	string m_priceDisplay;
	TonicState m_state = TonicState::Unavailable;
	DWORD m_lastCheck = 0;
	bool m_checked = false;

public:
	explicit MenuItemTonic(const TonicEntry &item)
		: m_itemHash(item.itemHash), m_price(item.price),
		  m_displayName(item.displayName), m_priceDisplay(item.priceDisplay) {}

	bool IsSelectable() override
	{
		const DWORD now = GetTickCount();
		if (!m_checked || now - m_lastCheck >= 150)
		{
			int owned = 0;
			m_state = CheckTonic(m_itemHash, m_price, owned);
			m_lastCheck = now;
			m_checked = true;
		}
		return m_state == TonicState::Available;
	}

	void OnDraw(float lineTop, bool active) override
	{
		const bool available = IsSelectable();
		const auto color = available ? F2Menu::ivory :
			m_state == TonicState::NoMoney ? F2Menu::unavailable : F2Menu::muted;
		GetMenu()->layout.Row(lineTop, m_displayName, m_priceDisplay, active && available, color);
	}

	void OnSelect() override
	{
		m_checked = false;
		int owned = 0;
		m_state = CheckTonic(m_itemHash, m_price, owned);
		if (m_state != TonicState::Available) return;

		if (!ShopGiveTonic(m_itemHash, owned, m_price)) return;
		if (auto ctrl = GetMenu()->GetController()) ctrl->PopMenu();
	}
};

static bool TonicShopEnabled()
{
	if (!g_tonicsConfigLoaded) return false;
	for (size_t i = 0; i < g_tonics.size(); i++) if (g_tonics[i].enabled) return true;
	return false;
}

static string LocalizedMenuTitle(const char *labelKey, const char *fallback)
{
	if (invoke<BOOL>(0x73C258C68D6F55B6ull, labelKey) == FALSE)
		return fallback;
	const char *text = invoke<const char *>(0xCFEDCCAD3C5BA90Dull, labelKey);
	string locName = TrimText(text);
	return !locName.empty() ? locName : fallback;
}

static MenuBase *CreateTonicMenu(MenuController *controller)
{
	auto menu = new MenuBase(LocalizedMenuTitle("BUY_DRINK", "Tonics"));
	controller->RegisterMenu(menu);

	for (size_t i = 0; i < g_tonics.size(); i++)
	{
		auto &t = g_tonics[i];
		if (!t.enabled) continue;
		menu->layout.Include(t.displayName, t.priceDisplay);
		menu->AddItem(new MenuItemTonic(t));
	}

	return menu;
}

static bool IsPlayerNearTrapNpc()
{
	if (g_trapNpcHash == 0 || g_tonics.empty()) return false;
	Ped playerPed = PLAYER::PLAYER_PED_ID();
	if (!ENTITY::DOES_ENTITY_EXIST(playerPed)) return false;
	Vector3 pos = ENTITY::GET_ENTITY_COORDS(playerPed, TRUE, TRUE);

	Vector3 foundPos;
	if (FindModelNearby(g_trapNpcHash, 3.0f, pos, foundPos))
		return true;

	return false;
}

static string StableTitle(const string &name)
{
	const string key = name.size() >= 2 && name.front() == '"' && name.back() == '"'
		? Trim(name.substr(1, name.size() - 2)) : name;
	if (key.empty() || key.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_") != string::npos)
		return key;
	return WorldMarkers::Label(key, key);
}

static wstring HorseFenceSortName(const string &name)
{
	if (name.empty()) return {};
	const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, name.c_str(), -1, nullptr, 0);
	if (length <= 1) return wstring(name.begin(), name.end());
	wstring wide(length, L'\0');
	MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, name.c_str(), -1, &wide[0], length);
	wide.pop_back();
	return wide;
}

static vector<size_t> HorseMenuOrder(const vector<HorseEntry> &offers, bool fence)
{
	vector<size_t> order;
	order.reserve(offers.size());
	for (size_t i = 0; i < offers.size(); ++i)
	{
		if (fence && offers[i].braithwaite && !HorseFence::StockPed(int(i), Joaat(offers[i].model.c_str()))) continue;
		order.push_back(i);
	}
	if (!fence || order.size() < 2) return order;
	static const wchar_t *const locales[] = {
		L"en-US", L"fr-FR", L"de-DE", L"it-IT", L"es-ES", L"pt-BR", L"pl-PL",
		L"ru-RU", L"ko-KR", L"zh-TW", L"ja-JP", L"es-MX", L"zh-CN"
	};
	const unsigned language = LANGUAGE::_GET_CURRENT_LANGUAGE_ID();
	const wchar_t *locale = language < _countof(locales) ? locales[language] : LOCALE_NAME_INVARIANT;
	vector<wstring> names;
	names.reserve(offers.size());
	for (const auto &horse : offers) names.push_back(HorseFenceSortName(horse.displayName));
	stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
		const int result = CompareStringEx(locale, NORM_IGNORECASE, names[a].c_str(), -1,
			names[b].c_str(), -1, nullptr, nullptr, 0);
		return result ? result == CSTR_LESS_THAN : names[a] < names[b];
	});
	return order;
}

static void TryOpenHorseMenu(MenuController *controller, int stableIdx)
{
	if (stableIdx < 0 || stableIdx >= int(g_stables.size())) return;
	const auto &stable = g_stables[stableIdx];
	const Ped player = PLAYER::PLAYER_PED_ID();
	if (!ENTITY::DOES_ENTITY_EXIST(player) || ShopDropOccupied(ShopDropPoint(stable, player))) return;

	const bool fence = stableIdx == HorseFence::stableIndex;
	string title = StableTitle(stable.name);
	if (!stable.secondTitleKey.empty()) title += "|" + StableTitle(stable.secondTitleKey);
	auto menu = new MenuBase(title, fence, true);
	controller->RegisterMenu(menu);

	for (size_t i : HorseMenuOrder(stable.horses, fence))
	{
		auto &h = stable.horses[i];
		string rowName = h.displayName;
		const size_t coat = rowName.find(" - ");
		if (coat != string::npos)
		{
			const size_t gender = rowName.find(" (", coat);
			rowName.erase(coat, gender == string::npos ? string::npos : gender - coat);
		}
		if (fence && h.braithwaite && rowName.size() >= 14 && rowName.compare(rowName.size() - 14, 14, " (Braithwaite)") == 0)
			rowName.resize(rowName.size() - 14);
		menu->layout.Include(rowName, h.priceDisplay, fence && h.gender == -2);
		menu->AddItem(new MenuItemHorseSpawn(h.model, h.price, rowName, h.priceDisplay, h.gender,
			h.braithwaite,
			fence ? int(i) : -1,
			fence && h.braithwaite ? HorseFence::RegularPrice(h.model, h.price) : string{}), fence && h.braithwaite);
	}

	g_activeStableIndex = stableIdx;
	MenuInput::MenuInputBeep();
	controller->PushMenu(menu);
}

namespace RamHerbs
{
	struct Site { int16_t x, y; };
	struct Record
	{
		uint64_t type, xy, lastPick, flags, slots, plants[4];
	};
	static_assert(sizeof(Record) == 9 * sizeof(uint64_t), "Herb record");
	static struct
	{
		uint64_t size;
		Record records[500];
	} herbs;

	struct Pin
	{
		int key, kind;
		float x, y;
		Blip blip = 0;
	};

	static constexpr uint32_t types[] = { 27, 12, 41 };
	static constexpr Hash color11 = 0xA6964198u, color20 = 0x121C9983u, color8 = 0xA1B5A82Du;
	static constexpr Hash colors[] = {color11, color20, color8};
	static constexpr Hash radarEdgeNever = 0xF366785Fu;
	static string names[3];
	static vector<Pin> active, wanted;
	static ULONGLONG nextUpdate = 0;
	static size_t cursor = 0;

	static void Remove(Pin &pin)
	{
		if (pin.blip && RADAR::DOES_BLIP_EXIST(pin.blip))
			RADAR::REMOVE_BLIP(&pin.blip);
		pin.blip = 0;
	}

	static void Clear()
	{
		for (auto &pin : active) Remove(pin);
		active.clear();
		cursor = 0;
		nextUpdate = 0;
	}

	static int Kind(const Record &r)
	{
		for (int k = 0; k < 3; ++k)
			if (static_cast<uint32_t>(r.type) == types[k]) return k;
		return -1;
	}

	static Site Center(const Record &r)
	{
		const uint32_t p = static_cast<uint32_t>(r.xy);
		int x = p & 0x7FFF, y = (p >> 15) & 0x7FFF;
		return {static_cast<int16_t>((p & 0x40000000u) ? x : -x),
			static_cast<int16_t>((p & 0x80000000u) ? y : -y)};
	}

	static bool Available(uint64_t plant)
	{
		return (plant & 0x40001000u) == 0x40000000u;
	}

	static float Distance2(const Site &site, float x, float y)
	{
		const float dx = site.x - x, dy = site.y - y;
		return dx * dx + dy * dy;
	}

	static bool ReadHerbs()
	{
		constexpr int table = 27573;
		const auto begin = reinterpret_cast<uintptr_t>(getGlobalPtr(table));
		if (!begin || reinterpret_cast<uintptr_t>(getGlobalPtr(table + 4500)) != begin + sizeof(herbs) - sizeof(uint64_t))
			return false;
		return Satchel_Read(begin, herbs) && static_cast<uint32_t>(herbs.size) == _countof(herbs.records);
	}

	static void Refresh(const Vector3 &pos)
	{
		static int index[_countof(herbs.records) * 4];
		for (size_t i = 0; i < active.size(); ++i) index[active[i].key] = static_cast<int>(i + 1);
		wanted.clear();
		for (int i = 0; i < static_cast<int>(_countof(herbs.records)); ++i)
		{
			const Record &r = herbs.records[i];
			const int kind = Kind(r);
			if (kind < 0 || static_cast<uint32_t>(r.slots) != 4) continue;
			const Site center = Center(r);
			if ((!center.x && !center.y) || center.x < -7168 || center.x > 5120 ||
				center.y < -5632 || center.y > 4096) continue;
			float distance2 = Distance2(center, pos.x, pos.y);
			if (distance2 > 90.0f * 90.0f) continue;
			float ground = 0.0f;
			if (GAMEPLAY::GET_GROUND_Z_FOR_3D_COORD(center.x, center.y, pos.z + 100.0f, &ground, FALSE))
			{
				const float dz = ground - pos.z;
				distance2 += dz * dz;
				if (distance2 > 90.0f * 90.0f) continue;
			}
			for (int p = 0; p < 4; ++p)
			{
				const uint32_t bits = static_cast<uint32_t>(r.plants[p]);
				if (!Available(bits)) continue;
				const int key = i * 4 + p;
				const float radius = static_cast<float>((bits >> 9) & 7);
				const float angle = static_cast<float>(bits & 511) * 0.01745329252f;
				const float x = center.x + radius * std::cos(angle), y = center.y + radius * std::sin(angle);
				Pin pin = {key, kind, x, y};
				if (index[key])
				{
					auto &old = active[index[key] - 1];
					if (old.kind == kind && old.x == x && old.y == y)
					{
						if (old.blip && RADAR::DOES_BLIP_EXIST(old.blip)) pin.blip = old.blip;
						old.blip = 0;
						wanted.push_back(pin);
						continue;
					}
				}
				if (distance2 < 70.0f * 70.0f) wanted.push_back(pin);
			}
		}
		for (auto &old : active)
		{
			index[old.key] = 0;
			Remove(old);
		}
		active.swap(wanted);
		cursor = 0;
	}

	static void Draw()
	{
		int budget = 18;
		while (cursor < active.size() && budget > 0)
		{
			Pin &pin = active[cursor++];
			if (pin.blip) continue;
			--budget;
			const Blip b = invoke<Blip>(0x554D9D53F696D002ull, 0xE27F3ACCu, pin.x, pin.y, 0.0f);
			if (!b || !RADAR::DOES_BLIP_EXIST(b))
			{
				cursor = active.size();
				break;
			}
			pin.blip = b;
			if (!g_markersVisible) PositionMarker(b, pin.x, pin.y, 0.0f);
			RADAR::SET_BLIP_SPRITE(b, static_cast<int>(0xD7BA5EA3u), TRUE);
			invoke<BOOL>(0x662D364ABF16DE2Full, b, colors[pin.kind]);
			invoke<BOOL>(0x662D364ABF16DE2Full, b, radarEdgeNever);
			RADAR::SET_BLIP_SCALE(b, 0.54f);
			RADAR::_0x9CB1A1623062F402(b, reinterpret_cast<Any *>(const_cast<char *>(names[pin.kind].c_str())));
		}
	}

	static void Tick()
	{
		if (!g_talismansTrinkets) return;
		if (!g_markersReady)
		{
			if (!active.empty()) Clear();
			return;
		}
		const ULONGLONG now = GetTickCount64();
		if (now >= nextUpdate)
		{
			const Ped ped = PLAYER::PLAYER_PED_ID();
			if (NETWORK::NETWORK_IS_SESSION_ACTIVE() || NETWORK::NETWORK_IS_GAME_IN_PROGRESS() ||
				DLC2::GET_IS_LOADING_SCREEN_ACTIVE() || !ENTITY::DOES_ENTITY_EXIST(ped) ||
				ITEMS::_0x13D234A2A3F66E63(ped) != kSatchelStoryInventory || ITEMS::_0x7C7E4AB748EA3B07() ||
				invoke<int>(0xE787F05DFC977BDEull, kSatchelStoryInventory, 0x6C44BAEBu, FALSE) <= 0 ||
				!ReadHerbs())
			{
				Clear();
				nextUpdate = now + 1000;
				return;
			}
			if (names[0].empty())
			{
				names[0] = LocalizedMenuTitle("CONSUMABLE_HERB_OREGANO", "Oregano");
				names[1] = LocalizedMenuTitle("CONSUMABLE_HERB_CREEPING_THYME", "Creeping Thyme");
				names[2] = LocalizedMenuTitle("CONSUMABLE_HERB_WILD_MINT", "Wild Mint");
			}
			Refresh(ENTITY::GET_ENTITY_COORDS(ped, TRUE, TRUE));
			nextUpdate = now + (g_markersVisible ? 350 : 700);
		}
		Draw();
	}
}

struct CheatProximity
{
	Ped player = 0;
	DWORD nextCheck = 0;
	bool nearby = false;

	bool Check(bool (*findNearby)())
	{
		const Ped current = PLAYER::PLAYER_PED_ID();
		const DWORD now = GetTickCount();
		if (current != player || static_cast<LONG>(now - nextCheck) >= 0)
		{
			player = current;
			nextCheck = now + 100;
			nearby = findNearby();
		}
		return nearby;
	}
};

enum class PhraseKeyboard { Bank, Outfits };
enum class PhraseAction { Editing, Submit, Cancel };

static void ClearPhraseText()
{
	g_kbBuffer[0] = '\0';
	g_kbLen = 0;
}

static bool TryOpenPhraseKeyboard(bool &toggleHeld, DWORD &stateTick)
{
	const bool down = (GetAsyncKeyState(g_menuToggle) & 0x8000) != 0;
	const bool pressed = down && !toggleHeld;
	toggleHeld = down;
	if (!pressed) return false;

	ClearPhraseText();
	memset(g_keyWasDown, 0, sizeof(g_keyWasDown));
	stateTick = GetTickCount();
	g_kbOpenTick = GetTickCount();
	g_backspaceDue = 0;
	return true;
}

static void ClosePhraseKeyboard(bool &toggleHeld)
{
	ClearPhraseText();
	toggleHeld = false;
}

static int FindTypedPhrase(const vector<string> &phrases)
{
	if (g_kbLen == 0) return -1;
	string typed = g_kbBuffer;
	for (auto &c : typed) c = (char)tolower((unsigned char)c);
	for (size_t i = 0; i < phrases.size(); ++i)
	{
		string target = phrases[i];
		for (auto &c : target) c = (char)tolower((unsigned char)c);
		if (typed == target) return (int)i;
	}
	return -1;
}

static void PastePhraseText()
{
	if (!OpenClipboard(NULL)) return;
	HANDLE data = GetClipboardData(CF_TEXT);
	if (data)
	{
		const char *text = (const char *)GlobalLock(data);
		if (text)
		{
			const size_t room = sizeof(g_kbBuffer) - 1 - g_kbLen;
			const size_t count = strnlen(text, room);
			memcpy(g_kbBuffer + g_kbLen, text, count);
			g_kbLen += (int)count;
			g_kbBuffer[g_kbLen] = '\0';
			GlobalUnlock(data);
		}
	}
	CloseClipboard();
}

static PhraseAction ReadPhraseKeyboard(PhraseKeyboard keyboard)
{
	if (GetTickCount() - g_kbOpenTick < 300) return PhraseAction::Editing;

	auto isDown = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
	auto pressed = [&](int vk)
	{
		const bool down = isDown(vk);
		const bool first = down && !g_keyWasDown[vk];
		g_keyWasDown[vk] = down;
		return first;
	};

	const bool shift = isDown(VK_LSHIFT) || isDown(VK_RSHIFT);
	const bool ctrl = isDown(VK_LCONTROL) || isDown(VK_RCONTROL);
	const bool enter = isDown(VK_RETURN);
	const bool separator = isDown(VK_SEPARATOR);
	const bool submit = (enter || separator) && !g_keyWasDown[VK_RETURN] && !g_keyWasDown[VK_SEPARATOR];
	g_keyWasDown[VK_RETURN] = enter;
	g_keyWasDown[VK_SEPARATOR] = separator;
	if (submit) return PhraseAction::Submit;
	if (pressed(VK_ESCAPE)) return PhraseAction::Cancel;

	bool &pasteWasDown = keyboard == PhraseKeyboard::Bank ? g_pasteWasDownBK : g_pasteWasDownOutfit;
	if (ctrl && isDown('V') && !pasteWasDown) PastePhraseText();
	pasteWasDown = ctrl && isDown('V');

	const bool firstBack = pressed(VK_BACK);
	const DWORD now = GetTickCount();
	if (firstBack || (g_keyWasDown[VK_BACK] && static_cast<LONG>(now - g_backspaceDue) >= 0))
	{
		g_backspaceDue = now + (firstBack ? 350u : 45u);
		if (g_kbLen > 0) g_kbBuffer[--g_kbLen] = '\0';
	}

	auto typeKey = [&](int vk, char normal, char shifted)
	{
		if (!pressed(vk) || ctrl || g_kbLen >= (int)sizeof(g_kbBuffer) - 1) return;
		g_kbBuffer[g_kbLen++] = shift ? shifted : normal;
		g_kbBuffer[g_kbLen] = '\0';
	};

	for (int vk = 'A'; vk <= 'Z'; ++vk)
		typeKey(vk, (char)(vk - 'A' + 'a'), (char)vk);
	static const char shiftSymbols[] = ")!@#$%^&*(";
	for (int vk = '0'; vk <= '9'; ++vk)
		typeKey(vk, (char)vk, shiftSymbols[vk - '0']);
	for (int vk = VK_NUMPAD0; vk <= VK_NUMPAD9; ++vk)
	{
		const char digit = (char)(vk - VK_NUMPAD0 + '0');
		typeKey(vk, digit, digit);
	}
	typeKey(VK_SPACE, ' ', ' ');

	struct SpecialKey { int vk; char normal; char shifted; };
	static const SpecialKey bankKeys[] = {
		{0xBC, ',', '<'}, {0xBE, '.', '>'}, {0xBD, '-', '_'}, {0xBB, '=', '+'},
		{0xBA, ';', ':'}, {0xBF, '/', '?'}, {0xC0, '`', '~'}, {0xDB, '[', '{'},
		{0xDD, ']', '}'}, {0xDE, '\'', '"'}, {0xDC, '\\', '|'}
	};
	static const SpecialKey outfitKeys[] = {
		{0xBF, '?', '/'}, {0xDE, '\'', '"'}, {0xBC, ',', '<'}, {0xBE, '.', '>'},
		{0xBD, '-', '_'}, {0xBA, ';', ':'}, {0xC0, '`', '~'}, {0xDB, '[', '{'},
		{0xDD, ']', '}'}, {0xDC, '\\', '|'}
	};
	if (keyboard == PhraseKeyboard::Bank)
	{
		for (const auto &key : bankKeys) typeKey(key.vk, key.normal, key.shifted);
	}
	else
	{
		for (const auto &key : outfitKeys) typeKey(key.vk, key.normal, key.shifted);
	}
	return PhraseAction::Editing;
}

void main()
{
	LoadConfig(true);
	Braithwaite::Reset();
	MangyBackup::Begin();
	LockdownReturn::Begin();

	OnlineHorses_Init();

	bool prevFreeRoam = (g_clear_All_Bounties_and_Lockdown_Areas != 0);
	if (prevFreeRoam)
		SniperHook_Initialize();
	else
		SniperHook_Shutdown();

	auto menuController = new MenuController();
	CheatProximity bankProximity, outfitProximity;

	while (true)
	{
		{
			static bool refreshHeld = false;
			bool refreshDown = g_refreshKey != 0 && (GetAsyncKeyState(g_refreshKey) & 0x8000) != 0;
			if (refreshDown && !refreshHeld)
			{
				if (menuController->HasActiveMenu())
					menuController->PopMenu();
				g_activeStableIndex = -1;

				ClearSpawnedPeds();

				LoadConfig(false);
				bankProximity = {};
				outfitProximity = {};

				g_spawnsDone = false;

				bool curFreeRoam = (g_clear_All_Bounties_and_Lockdown_Areas != 0);
				if (curFreeRoam && !prevFreeRoam)
					SniperHook_Initialize();
				else if (!curFreeRoam && prevFreeRoam)
					SniperHook_Shutdown();
				prevFreeRoam = curFreeRoam;
			}
			refreshHeld = refreshDown;
		}

		BountyFreeRoam_Tick();
		NoAutosaveAlert::Tick();
		SaddleStats::Tick();
		MangyBackup::Tick();

		if (!g_bankPhrases.empty())
		{
			const bool nearBank = bankProximity.Check(IsPlayerNearBank);

			switch (g_bankState)
			{
			case GB_INACTIVE:
				if (nearBank)
				{
					g_bankState = GB_PROMPT;
					g_bankStateTick = GetTickCount();
				}
				break;

			case GB_PROMPT:
				if (!nearBank)
				{
					g_bankState = GB_INACTIVE;
					break;
				}
				if (TryOpenPhraseKeyboard(g_bankF2Held, g_bankStateTick))
					g_bankState = GB_KEYBOARD;
				break;

			case GB_KEYBOARD:
			{
				if (g_outfitState == OUTFITS_KEYBOARD) break;
				const PhraseAction action = ReadPhraseKeyboard(PhraseKeyboard::Bank);
				if (action == PhraseAction::Editing) break;

				const int matchedIndex = action == PhraseAction::Submit ? FindTypedPhrase(g_bankPhrases) : -1;
				if (matchedIndex >= 0)
				{
					int result = GiveCashToPlayer(matchedIndex);
					if (result == 0)
					{
						g_bankState = GB_SUCCESS;
						g_bankStateTick = GetTickCount();
					}
					else if (result == 1)
					{
						g_bankState = GB_ROBBERY;
						g_bankStateTick = GetTickCount();
					}
					else
					{
						g_bankState = GB_INACTIVE;
					}
				}
				else
				{
					g_bankState = GB_INACTIVE;
				}
				ClosePhraseKeyboard(g_bankF2Held);
			}
			break;

			case GB_SUCCESS:
				if (GetTickCount() - g_bankStateTick > 3000)
					g_bankState = nearBank ? GB_PROMPT : GB_INACTIVE;
				break;

			case GB_ROBBERY:
				if (GetTickCount() - g_bankStateTick > 3000)
					g_bankState = nearBank ? GB_PROMPT : GB_INACTIVE;
				break;
			}
		}

		if (!g_outfitPhrases.empty())
		{
			const bool nearNpc = outfitProximity.Check(IsPlayerNearOutfitNpc);

			switch (g_outfitState)
			{
			case OUTFITS_INACTIVE:
				if (nearNpc)
				{
					g_outfitState = OUTFITS_PROMPT;
					g_outfitStateTick = GetTickCount();
				}
				break;

			case OUTFITS_PROMPT:
				if (!nearNpc)
				{
					g_outfitState = OUTFITS_INACTIVE;
					break;
				}
				if (TryOpenPhraseKeyboard(g_outfitF2Held, g_outfitStateTick))
					g_outfitState = OUTFITS_KEYBOARD;
				break;

			case OUTFITS_KEYBOARD:
			{
				const PhraseAction action = ReadPhraseKeyboard(PhraseKeyboard::Outfits);
				if (action == PhraseAction::Editing) break;

				if (action == PhraseAction::Submit && FindTypedPhrase(g_outfitPhrases) >= 0 && UnlockAllOutfits())
				{
					UINT64 cash = invoke<UINT64>(0x0C02DABFA3B98176);
					if (cash > 0)
					{
						invoke<Void>(0x466BC8769CF26A7A, cash);
					}
					g_outfitState = OUTFITS_SUCCESS;
					g_outfitStateTick = GetTickCount();
				}
				else
				{
					g_outfitState = OUTFITS_INACTIVE;
				}
				ClosePhraseKeyboard(g_outfitF2Held);
			}
			break;

			case OUTFITS_SUCCESS:
				if (GetTickCount() - g_outfitStateTick > 3000)
					g_outfitState = nearNpc ? OUTFITS_PROMPT : OUTFITS_INACTIVE;
				break;
			}
		}

		if (!menuController->HasActiveMenu())
		{
			if (MenuInput::MenuSwitchPressed() && g_bankState != GB_PROMPT && g_outfitState != OUTFITS_PROMPT)
			{
				const int stableIdx = GetStableAtPlayerPos();
				if (stableIdx >= 0)
					TryOpenHorseMenu(menuController, stableIdx);
				else if (TonicShopEnabled() && IsPlayerNearTrapNpc())
				{
					g_activeTonicNpc = 0;
					MenuInput::MenuInputBeep();
					auto menu = CreateTonicMenu(menuController);
					menuController->PushMenu(menu);
				}
			}
		}
		else
		{
			if (g_activeStableIndex >= 0)
			{
				int curIdx = GetStableAtPlayerPos();
				if (curIdx != g_activeStableIndex)
				{
					menuController->PopMenu();
					g_activeStableIndex = -1;
				}
			}
			if (g_activeTonicNpc >= 0)
			{
				if (!IsPlayerNearTrapNpc())
				{
					menuController->PopMenu();
					g_activeTonicNpc = -1;
				}
			}
			if (menuController->HasActiveMenu())
			{
				for (size_t i = 0; i < g_menuExitKeys.size(); i++)
				{
					if (GetAsyncKeyState(g_menuExitKeys[i]) & 0x8000)
					{
						CONTROLS::DISABLE_ALL_CONTROL_ACTIONS(0);
						menuController->PopMenu();
						g_activeStableIndex = -1;
						g_activeTonicNpc = -1;
						break;
					}
				}
			}
		}
		bool worldReady = false;
		{
			Player player = PLAYER::PLAYER_ID();
			Ped pp = PLAYER::PLAYER_PED_ID();
			worldReady = ENTITY::DOES_ENTITY_EXIST(pp)
				&& PLAYER::IS_PLAYER_PLAYING(player)
				&& PLAYER::IS_PLAYER_CONTROL_ON(player);

			if (worldReady)
			{
				bool reinject = false;

				if (pp != g_lastPlayerPed)
				{
					g_lastPlayerPed = pp;
					reinject = true;
				}

				if (reinject)
				{
					ClearSpawnedPeds();
					g_spawnsDone = false;
				}
			}
		}

		{
			if (worldReady && !g_spawnsDone && !g_startSpawns.empty())
			{
				Ped playerPed = PLAYER::PLAYER_PED_ID();
				if (ENTITY::DOES_ENTITY_EXIST(playerPed))
				{
					g_spawnsDone = true;

					vector<SpawnEntry> spawnList;
					{
						vector<bool> handled(g_startSpawns.size(), false);
						for (size_t i = 0; i < g_startSpawns.size(); i++)
						{
							if (handled[i]) continue;
							vector<size_t> group;
							group.push_back(i);
							handled[i] = true;
							for (size_t j = i + 1; j < g_startSpawns.size(); j++)
							{
								if (handled[j]) continue;
								if (g_startSpawns[j].x == g_startSpawns[i].x
									&& g_startSpawns[j].y == g_startSpawns[i].y
									&& g_startSpawns[j].z == g_startSpawns[i].z)
								{
									group.push_back(j);
									handled[j] = true;
								}
							}
							size_t pick = group.size() > 1 ? group[rand() % group.size()] : group[0];
							spawnList.push_back(g_startSpawns[pick]);
						}
					}

					for (size_t i = 0; i < spawnList.size(); i++)
					{
						auto &s = spawnList[i];
						Ped horse = SpawnOneHorse(s, s.gender);
						if (horse != 0)
							g_spawnedPeds.push_back({ s, horse, s.x, s.y, s.z, false, false, false, 0 });
					}
				}
			}
		}

		WorldMarkers::Tick();

		if (!g_spawnedPeds.empty())
		{
			Ped playerPed = PLAYER::PLAYER_PED_ID();
			if (ENTITY::DOES_ENTITY_EXIST(playerPed))
			{
				Vector3 ppos = ENTITY::GET_ENTITY_COORDS(playerPed, TRUE, TRUE);
				for (size_t i = 0; i < g_spawnedPeds.size(); i++)
				{
					SpawnedPed &sp = g_spawnedPeds[i];

					float dx = sp.x - ppos.x;
					float dy = sp.y - ppos.y;
					bool isNear = (dx * dx + dy * dy <= 333.0f * 333.0f);

					bool exists = ENTITY::DOES_ENTITY_EXIST(sp.ped) && !ENTITY::IS_ENTITY_DEAD(sp.ped);

					if (!exists)
					{
						if (isNear && sp.released)
						{
							SpawnEntry respawnEntry = sp.entry;
							vector<size_t> group;
							for (size_t k = 0; k < g_startSpawns.size(); k++)
							{
								if (g_startSpawns[k].x == sp.entry.x
									&& g_startSpawns[k].y == sp.entry.y
									&& g_startSpawns[k].z == sp.entry.z)
								{
									group.push_back(k);
								}
							}
							if (group.size() > 1)
								respawnEntry = g_startSpawns[group[rand() % group.size()]];
							Ped horse = SpawnOneHorse(respawnEntry, respawnEntry.gender);
							if (horse != 0)
							{
								sp.ped = horse;
								sp.entry = respawnEntry;
								sp.grounded = false;
								sp.released = false;
							}
						}
						continue;
					}

					if (!isNear && !sp.released)
					{
						Ped tmp = sp.ped;
						ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&tmp);
						sp.released = true;
						continue;
					}

					if (!isNear) continue;

					if (!sp.grounded)
					{
						Vector3 hp = ENTITY::GET_ENTITY_COORDS(sp.ped, TRUE, TRUE);
						STREAMING::REQUEST_COLLISION_AT_COORD(hp.x, hp.y, hp.z);
						float groundZ = 0.0f;
						if (GAMEPLAY::GET_GROUND_Z_FOR_3D_COORD(hp.x, hp.y, hp.z + 5.0f, &groundZ, FALSE))
						{
							if (fabsf(hp.z - groundZ) > 0.25f)
								ENTITY::SET_ENTITY_COORDS(sp.ped, hp.x, hp.y, groundZ, FALSE, FALSE, FALSE, FALSE);
							sp.grounded = true;
						}
					}

					if (!sp.genderApplied && (sp.entry.gender >= 0 || sp.entry.gender == -2))
					{
						sp.genderDelay++;
						if (sp.genderDelay >= 10)
						{
							int genderToApply = sp.entry.gender;
							if (genderToApply == -2)
								genderToApply = (int)(GetTickCount64() & 1);
							invoke<Void>(0x5653AB26C82938CF, sp.ped, 0xA28B, (float)(genderToApply == 1 ? 0.0 : 1.0));
							invoke<Void>(0xCC8CA3E88256E58F, sp.ped, false, true, true, false, false);
							sp.genderApplied = true;
						}
					}

					if (sp.grounded && !sp.released)
					{
						Ped tmp = sp.ped;
						ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&tmp);
						sp.released = true;
					}
				}
			}
		}

		if (g_gps != 0)
		{
			Ped playerPed = PLAYER::PLAYER_PED_ID();
			if (ENTITY::DOES_ENTITY_EXIST(playerPed))
			{
				Vector3 pos = ENTITY::GET_ENTITY_COORDS(playerPed, TRUE, TRUE);
				char gpsBuf[64];
				if (g_gps >= 2)
					sprintf_s(gpsBuf, "X:%.0f,Y:%.0f,Z:%.0f,W:%.0f", pos.x, pos.y, pos.z, ENTITY::GET_ENTITY_HEADING(playerPed));
				else
					sprintf_s(gpsBuf, "X:%.0f,Y:%.0f,Z:%.0f", pos.x, pos.y, pos.z);
				UI::SET_TEXT_SCALE(0.0, 0.24f);
				UI::SET_TEXT_COLOR_RGBA(255, 255, 255, 200);
				UI::SET_TEXT_DROPSHADOW(2, 0, 0, 0, 0);
				UI::SET_TEXT_CENTRE(0);
				DrawText(0.01f, 0.98f, gpsBuf);
			}
		}

		if (g_kmh != 0)
		{
			Ped playerPed = PLAYER::PLAYER_PED_ID();
			if (ENTITY::DOES_ENTITY_EXIST(playerPed))
			{
				Ped mount = PED::GET_MOUNT(playerPed);
				if (mount != 0)
				{
					float speedMs = ENTITY::GET_ENTITY_SPEED(mount);
					float speedKmh = speedMs * 3.6f;
					char kmhBuf[32];
					sprintf_s(kmhBuf, "Speed: %.0f km/h", speedKmh);
					float textWidth = strlen(kmhBuf) * 0.005f;
					UI::SET_TEXT_SCALE(0.0, 0.24f);
					UI::SET_TEXT_COLOR_RGBA(255, 255, 255, 200);
					UI::SET_TEXT_DROPSHADOW(2, 0, 0, 0, 0);
					UI::SET_TEXT_CENTRE(0);
					DrawText(0.99f - textWidth, 0.98f, kmhBuf);
				}
			}
		}

		NoForcedHolstering_Tick();
		StableNpcCalm_Tick();

		if (g_fog_of_War != 0)
			RADAR::_SET_MINIMAP_REVEALED(TRUE);

		{
			Ped playerPed = PLAYER::PLAYER_PED_ID();
			const bool havePlayer = ENTITY::DOES_ENTITY_EXIST(playerPed) != FALSE;
			FunctionalBandana::Tick(havePlayer ? playerPed : 0);
			if (havePlayer)
			{
				Ped mount = PED::GET_MOUNT(playerPed);
				if (mount != 0 && ENTITY::DOES_ENTITY_EXIST(mount) && !ENTITY::IS_ENTITY_DEAD(mount))
				{
					ApplyPerfectHorseStats(mount);
				}

				Vector3 ppos = ENTITY::GET_ENTITY_COORDS(playerPed, TRUE, TRUE);
				for (size_t i = 0; i < g_spawnedPeds.size(); i++)
				{
					SpawnedPed &sp = g_spawnedPeds[i];
					if (sp.ped != mount && ENTITY::DOES_ENTITY_EXIST(sp.ped) && !ENTITY::IS_ENTITY_DEAD(sp.ped))
					{
						float dx = sp.x - ppos.x;
						float dy = sp.y - ppos.y;
						if (dx * dx + dy * dy <= 500.0f * 500.0f)
						{
							ApplyPerfectHorseStats(sp.ped);
						}
					}
				}
			}
		}

		ShopHorses_Tick();
		menuController->Update();

		StableShopFrame stable;
		OnlineHorses_Tick(stable);
		Braithwaite::Tick(stable);
		BlanketRemover_Tick(stable);
		StoryHorseRename_Tick();
		HorseFence::Tick();
		Satchel_Tick(stable);
		Gunsmith::Tick();
		Tailor::Tick();
		StableUnlocker::Tick();
		BlackwaterShops::Tick();
		RoadEncounters_Tick();

		WAIT(0);
	}
}

static void DrawPhraseKeyboard()
{
	using namespace F2Menu;
	static string title, confirm, cancel;
	static int language = -1;
	const int current = LANGUAGE::_GET_CURRENT_LANGUAGE_ID();
	if (language != current || title.empty())
	{
		language = current;
		title = MenuHeading(LocalizedMenuTitle("HONOR_EVENT_CHEAT", "Cheat"));
		confirm = LocalizedMenuTitle("IB_CONFIRM", "Confirm");
		cancel = LocalizedMenuTitle("IB_CANCEL", "Cancel");
	}

	constexpr float width = 0.35f, left = (1.0f - width) * 0.5f;
	DrawRect(0.0f, 0.0f, 1.0f, 1.0f, 0, 0, 0, 82);
	Backdrop(left, 0.367f, width, 0.266f);
	const float size = Fit(title, width * 0.58f, 0.50f);
	const float rule = (width - Units(title) * size * 0.021f) * 0.5f - 0.016f;
	Line(left, 0.430f, rule);
	Line(1.0f - left - rule, 0.430f, rule);
	Label(0.5f, 0.436f, title, size, white, true, true);

	Highlight(left, 0.469f, width, 0.061f);
	string line = g_kbBuffer;
	for (char &ch : line) if (ch == '\r' || ch == '\n' || ch == '\t') ch = ' ';
	line += '|';
	constexpr float room = width - 0.030f;
	const float scale = (std::max)(0.30f, Fit(line, room, 0.365f));
	if (Units(line) * scale > room * 49.0f)
	{
		size_t start = line.size();
		float remaining = room * 49.0f / scale - Units("...");
		while (start)
		{
			size_t prev = start - 1;
			while (prev && (line[prev] & 0xC0) == 0x80) --prev;
			remaining -= Units(line.substr(prev, start - prev));
			if (remaining < 0.0f) break;
			start = prev;
		}
		line = "..." + line.substr(start);
	}
	const float inputWidth = Units(line) * scale / 49.0f;
	if (line.size() > 1 && (GetTickCount() - g_kbOpenTick) % 1000 >= 620)
		line.pop_back();
	Label(0.5f - inputWidth * 0.5f, 0.504f, line, scale, white);

	auto hint = [](float x, float w, const char *key, const string &caption) {
		DrawRect(x, 0.556f, w, 0.028f, 236, 233, 223, 255);
		Label(x + w * 0.5f, 0.572f, key, 0.222f, {9, 8, 7, 255}, true, true);
		Label(x + w + 0.007f, 0.573f, caption, Fit(caption, 0.104f, 0.29f), ivory);
	};
	const float a = (std::min)(0.104f, Units(confirm) * 0.29f / 49.0f);
	const float b = (std::min)(0.104f, Units(cancel) * 0.29f / 49.0f);
	const float x = 0.5f - (0.109f + a + b) * 0.5f;
	hint(x, 0.040f, "ENTER", confirm);
	hint(x + 0.074f + a, 0.028f, "ESC", cancel);
}

static void HudScriptMain()
{
	while (true)
	{
		if (g_bankState == GB_KEYBOARD || g_outfitState == OUTFITS_KEYBOARD)
			CONTROLS::DISABLE_ALL_CONTROL_ACTIONS(0);

		if (g_fps != 0)
		{
			static DWORD fpsLastTick = GetTickCount();
			static int fpsFrames = 0;
			static float fpsValue = 0.0f;
			static char fpsBuf[32] = "FPS: 0";
			DWORD now = GetTickCount();
			fpsFrames++;
			if (now - fpsLastTick >= 500)
			{
				fpsValue = (float)fpsFrames * 1000.0f / (float)(now - fpsLastTick);
				fpsFrames = 0;
				fpsLastTick = now;
				sprintf_s(fpsBuf, "FPS: %.0f", fpsValue);
			}
			UI::SET_TEXT_SCALE(0.0, 0.24f);
			if (g_fps >= 2)
			{
				if (fpsValue >= 60.0f)      UI::SET_TEXT_COLOR_RGBA(255, 255, 255, 255);
				else if (fpsValue >= 30.0f) UI::SET_TEXT_COLOR_RGBA(255, 255, 0, 255);
				else                        UI::SET_TEXT_COLOR_RGBA(255, 0, 0, 255);
			}
			else
			{
				UI::SET_TEXT_COLOR_RGBA(255, 255, 255, 255);
			}
			UI::SET_TEXT_DROPSHADOW(2, 0, 0, 0, 0);
			UI::SET_TEXT_CENTRE(0);
			DrawText(0.01f, 0.01f, fpsBuf);
		}


		if (!g_bankPhrases.empty())
		{
			if (g_bankState == GB_PROMPT)
			{
				UI::SET_TEXT_SCALE(0.0, 0.32f);
				UI::SET_TEXT_COLOR_RGBA(255, 0, 0, 64);
				UI::SET_TEXT_DROPSHADOW(2, 0, 0, 0, 0);
				UI::SET_TEXT_CENTRE(1);
				DrawText(0.5f, 0.90f, "???");
			}
			else if (g_bankState == GB_KEYBOARD)
			{
				DrawPhraseKeyboard();
			}
			else if (g_bankState == GB_SUCCESS)
			{
				UI::SET_TEXT_SCALE(0.0, 0.32f);
				UI::SET_TEXT_COLOR_RGBA(0, 255, 0, 255);
				UI::SET_TEXT_DROPSHADOW(2, 0, 0, 0, 0);
				UI::SET_TEXT_CENTRE(1);
				DrawText(0.5f, 0.90f, "$500");
			}
			else if (g_bankState == GB_ROBBERY)
			{
				UI::SET_TEXT_SCALE(0.0, 0.32f);
				UI::SET_TEXT_COLOR_RGBA(255, 0, 0, 255);
				UI::SET_TEXT_DROPSHADOW(2, 0, 0, 0, 0);
				UI::SET_TEXT_CENTRE(1);
				DrawText(0.5f, 0.90f, "!!!");
			}
		}

		if (!g_outfitPhrases.empty())
		{
			if (g_outfitState == OUTFITS_PROMPT)
			{
				UI::SET_TEXT_SCALE(0.0, 0.32f);
				UI::SET_TEXT_COLOR_RGBA(255, 0, 0, 64);
				UI::SET_TEXT_DROPSHADOW(2, 0, 0, 0, 0);
				UI::SET_TEXT_CENTRE(1);
				DrawText(0.5f, 0.90f, "???");
			}
			else if (g_outfitState == OUTFITS_KEYBOARD)
			{
				DrawPhraseKeyboard();
			}
			else if (g_outfitState == OUTFITS_SUCCESS)
			{
				UI::SET_TEXT_SCALE(0.0, 0.32f);
				UI::SET_TEXT_COLOR_RGBA(0, 255, 0, 255);
				UI::SET_TEXT_DROPSHADOW(2, 0, 0, 0, 0);
				UI::SET_TEXT_CENTRE(1);
				DrawText(0.5f, 0.90f, "!!!");
			}
		}

		WAIT(0);
	}
}

void ScriptMain()
{
	srand(GetTickCount());
	main();
}

struct NfhState
{
	bool wasMounted = false, rearmA = false, rearmB = false;
	bool heldActive = false, heldDone = false, wheelSession = false, wheelConfirmed = false;
	int lastPed = 0, lockUntil = 0, nextCheck = 0, blockUntil = 0, wheelOpenTime = 0, heldSince = 0;
	int lastSeenX = 0, firstSeenX = 0, lastSeenY = 0, firstSeenY = 0;
	DWORD heldWeapon = 0, wheelSel = 0, sideA = 0, sideB = 0, candX = 0, candY = 0, prevCur = 0xFFFFFFFF;
	DWORD slotPrev[4] = { 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF };
	int slotSince[4] = { 0, 0, 0, 0 };
};

static void NFH_ClearHeld(NfhState &s)
{
	s.heldWeapon = 0; s.heldSince = 0; s.heldActive = false; s.heldDone = false;
}

static void NFH_ResetCommon(NfhState &s)
{
	s.lockUntil = 0; s.nextCheck = 0; s.blockUntil = 0; s.sideA = 0; s.sideB = 0;
	s.wheelSel = 0; s.wheelOpenTime = 0; s.wheelSession = false; s.wheelConfirmed = false;
	NFH_ClearHeld(s);
}

static void NFH_ResetHistory(NfhState &s)
{
	s.prevCur = 0xFFFFFFFF;
	for (int k = 0; k < 4; k++) { s.slotPrev[k] = 0xFFFFFFFF; s.slotSince[k] = 0; }
}

static void NFH_Equip(Ped ped, DWORD w)
{
	WEAPON::SET_CURRENT_PED_WEAPON(ped, w, TRUE, 0, FALSE, FALSE);
}

static bool NFH_AnyRemoved(const NfhState &s, int now, DWORD cur, const DWORD w[4])
{
	for (int k = 0; k < 4; k++)
		if (s.slotPrev[k] == cur && s.slotSince[k] != 0 && now - s.slotSince[k] >= 5000 && w[k] != cur) return true;
	return false;
}

static void NFH_TrackSlots(NfhState &s, int now, DWORD cur, const DWORD w[4], DWORD unarmed)
{
	if (w[0] != 0 && w[0] != unarmed)
	{
		if (s.candX != w[0]) s.firstSeenX = now;
		s.candX = w[0]; s.lastSeenX = now;
	}
	else if (s.candX != 0)
	{
		if (w[1] == s.candX) s.lastSeenX = now;
		else if (cur == s.candX || (s.lastSeenX != 0 && now - s.lastSeenX > 5000)) { s.candX = 0; s.lastSeenX = 0; s.firstSeenX = 0; }
	}

	if (w[1] != 0 && w[1] != unarmed)
	{
		if (s.candY != w[1]) s.firstSeenY = now;
		s.candY = w[1]; s.lastSeenY = now;
	}
	else if (s.candY != 0)
	{
		if (w[0] == s.candY) s.lastSeenY = now;
		else if (cur == s.candY || (s.lastSeenY != 0 && now - s.lastSeenY > 5000)) { s.candY = 0; s.lastSeenY = 0; s.firstSeenY = 0; }
	}

	for (int k = 0; k < 4; k++)
		if (w[k] != s.slotPrev[k]) s.slotSince[k] = (w[k] != 0 && w[k] != unarmed) ? now : 0;

	s.prevCur = cur;
	for (int k = 0; k < 4; k++) s.slotPrev[k] = w[k];
}

static void NoForcedHolstering_Tick()
{
	static NfhState s;
	static bool applied = false, init = false;
	static DWORD cWheel = 0, cHolster = 0, cAim = 0, cAttack = 0, wUnarmed = 0, wBow = 0, wBowImp = 0;

	Ped ped = PLAYER::PLAYER_PED_ID();
	bool pedOk = ped != 0 && ENTITY::DOES_ENTITY_EXIST(ped);

	if (!g_noForcedHolstering)
	{
		if (applied && pedOk)
		{
			invoke<Void>(0xBE711B14A159E84F, ped, TRUE);
			invoke<Void>(0xB832F1A686B9B810, ped, TRUE, 0);
		}
		applied = false;
		s = NfhState();
		return;
	}
	if (!pedOk) return;

	if (!init)
	{
		wUnarmed = (DWORD)GAMEPLAY::GET_HASH_KEY((char*)"WEAPON_UNARMED");
		wBow = (DWORD)GAMEPLAY::GET_HASH_KEY((char*)"WEAPON_BOW");
		wBowImp = (DWORD)GAMEPLAY::GET_HASH_KEY((char*)"WEAPON_BOW_IMPROVED");
		cWheel = (DWORD)GAMEPLAY::GET_HASH_KEY((char*)"INPUT_OPEN_WHEEL_MENU");
		cAim = (DWORD)GAMEPLAY::GET_HASH_KEY((char*)"INPUT_HORSE_AIM");
		cHolster = (DWORD)GAMEPLAY::GET_HASH_KEY((char*)"INPUT_TOGGLE_HOLSTER");
		cAttack = (DWORD)GAMEPLAY::GET_HASH_KEY((char*)"INPUT_HORSE_ATTACK");
		init = true;
	}

	int now = GAMEPLAY::GET_GAME_TIMER();

	if (ped != s.lastPed)
	{
		NFH_ResetCommon(s);
		NFH_ResetHistory(s);
		s.candX = 0; s.firstSeenX = 0; s.lastSeenX = 0;
		s.candY = 0; s.firstSeenY = 0; s.lastSeenY = 0;
		s.wasMounted = false;
		s.lastPed = ped;
	}

	applied = true;
	invoke<Void>(0xBE711B14A159E84F, ped, FALSE);
	invoke<Void>(0xB832F1A686B9B810, ped, FALSE, 0);

	DWORD cur = 0, w[4] = { 0, 0, 0, 0 };

	if (!PED::IS_PED_ON_MOUNT(ped))
	{
		if (s.wasMounted) NFH_ResetCommon(s);
		s.wasMounted = false;

		Hash h = 0;
		WEAPON::GET_CURRENT_PED_WEAPON(ped, &h, FALSE, 0, FALSE); cur = (DWORD)h;
		for (int k = 0; k < 4; k++)
		{
			h = 0;
			WEAPON::GET_CURRENT_PED_WEAPON(ped, &h, FALSE, 7 + k, FALSE);
			w[k] = (DWORD)h;
		}

		bool removed = NFH_AnyRemoved(s, now, cur, w);
		bool bowX = cur == wBow && s.candX == cur && s.firstSeenX != 0 && now - s.firstSeenX >= 5000 &&
			s.lastSeenX != 0 && now - s.lastSeenX <= 5000 && w[0] != cur && w[1] != cur;
		bool bowY = cur == wBow && s.candY == cur && s.firstSeenY != 0 && now - s.firstSeenY >= 5000 &&
			s.lastSeenY != 0 && now - s.lastSeenY <= 5000 && w[0] != cur && w[1] != cur;

		if (cur != 0 && cur != wUnarmed && cur != s.prevCur &&
			((removed && invoke<int>(0x0556E9D2ECF39D01, cur) != 0) || bowX || bowY))
			NFH_Equip(ped, cur);

		NFH_TrackSlots(s, now, cur, w, wUnarmed);
		return;
	}

	if (!s.wasMounted)
	{
		NFH_ResetCommon(s);
		NFH_ResetHistory(s);
		s.wasMounted = true;
	}

	bool fx = GRAPHICS::ANIMPOSTFX_IS_RUNNING((char*)"WheelHUDIn") != 0;
	bool wheelJP = CONTROLS::IS_CONTROL_JUST_PRESSED(0, (int)cWheel) != 0;
	bool wheelPR = CONTROLS::IS_CONTROL_PRESSED(0, (int)cWheel) != 0;
	bool wheelJR = CONTROLS::IS_CONTROL_JUST_RELEASED(0, (int)cWheel) != 0;
	bool aimJP = CONTROLS::IS_CONTROL_JUST_PRESSED(0, (int)cAim) != 0;
	bool holsterJP = CONTROLS::IS_CONTROL_JUST_PRESSED(0, (int)cHolster) != 0;
	bool attackJP = CONTROLS::IS_CONTROL_JUST_PRESSED(0, (int)cAttack) != 0;
	bool aimPR = CONTROLS::IS_CONTROL_PRESSED(0, (int)cAim) != 0;

	bool sess = s.wheelSession, conf = s.wheelConfirmed;
	int t0 = s.wheelOpenTime;
	DWORD pick = s.wheelSel;
	if (wheelJP)
	{
		t0 = now; sess = true; conf = false; pick = 0;
		s.wheelOpenTime = now; s.wheelSession = true; s.wheelConfirmed = false; s.wheelSel = 0;
	}

	bool track = false;
	if (fx)
	{
		s.wheelConfirmed = true; s.wheelSession = true;
		s.wheelOpenTime = sess ? t0 : now;
		track = true;
	}
	else if (sess && wheelPR && now - t0 >= 180) { s.wheelConfirmed = true; track = true; }
	else if (conf) track = true;

	if (track && (fx || wheelPR))
	{
		DWORD sel = (DWORD)invoke<Any>(0x9C409BBC492CB5B1);
		if (sel) pick = sel;
		s.wheelSel = pick;
	}

	bool justSel = false;
	DWORD selW = 0;
	if (wheelJR)
	{
		if (s.wheelSession && s.wheelConfirmed)
		{
			s.blockUntil = 0;
			justSel = true;
			DWORD sel = (DWORD)invoke<Any>(0x9C409BBC492CB5B1);
			s.wheelSession = false; s.wheelConfirmed = false;
			selW = sel ? sel : s.wheelSel;
			s.wheelOpenTime = 0;
		}
		else { s.wheelSession = false; s.wheelConfirmed = false; s.wheelOpenTime = 0; }
	}

	if (fx || wheelJP || wheelPR || wheelJR) { s.nextCheck = now + 5000; s.lockUntil = now + 5000; }
	else if (aimJP || holsterJP || attackJP) s.lockUntil = now + 5000;

	Hash h = 0;
	WEAPON::GET_CURRENT_PED_WEAPON(ped, &h, FALSE, 0, FALSE); cur = (DWORD)h;
	for (int k = 0; k < 4; k++)
	{
		h = 0;
		WEAPON::GET_CURRENT_PED_WEAPON(ped, &h, FALSE, 7 + k, FALSE);
		w[k] = (DWORD)h;
	}
	bool armed = invoke<BOOL>(0x2387D6E9C6B478AA, ped) != 0;

	if (wheelJR)
	{
		if (justSel)
		{
			bool valid = selW != 0 && selW != wUnarmed &&
				(invoke<int>(0x0556E9D2ECF39D01, selW) != 0 || selW == wBow || selW == wBowImp);
			if (valid)
			{
				if (selW == cur || selW == w[0] || selW == w[1] || selW == w[2] || selW == w[3]) NFH_ClearHeld(s);
				else
				{
					s.heldWeapon = selW; s.heldSince = now; s.heldActive = true; s.heldDone = false;
					s.rearmA = false; s.rearmB = false;
				}
			}
			else
			{
				NFH_ClearHeld(s);
				s.blockUntil = now + 3500;
			}
		}
		s.wheelSel = 0;
	}

	bool removed = NFH_AnyRemoved(s, now, cur, w);

	if ((!s.heldActive || now - s.heldSince >= 3500) && now >= s.blockUntil && cur != 0 && cur != wUnarmed &&
		removed && cur != s.prevCur && invoke<int>(0x0556E9D2ECF39D01, cur) != 0)
	{
		s.lockUntil = now + 5000;
		NFH_Equip(ped, cur);
	}

	if (s.heldActive)
	{
		if (wheelJP || holsterJP)
		{
			NFH_ClearHeld(s);
			s.rearmA = false; s.rearmB = false;
		}
		else
		{
			DWORD held = s.heldWeapon;
			int elapsed = now - s.heldSince;
			bool inSlot = w[0] == held || w[1] == held || w[2] == held || w[3] == held;

			bool tryB = s.rearmA;
			if (!s.rearmA && cur == held && cur != s.prevCur)
			{
				NFH_Equip(ped, cur);
				s.lockUntil = now + 5000;
				s.rearmA = true;
				tryB = true;
			}
			if (tryB && !s.rearmB && cur != held && !inSlot && elapsed >= 250 && (!armed || elapsed >= 1200))
			{
				NFH_Equip(ped, held);
				s.lockUntil = now + 5000;
				s.rearmB = true;
			}
			if (!s.heldDone && elapsed >= 700 && cur != held && inSlot && (!armed || elapsed >= 1800))
			{
				NFH_Equip(ped, held);
				s.lockUntil = now + 5000;
				s.heldDone = true;
			}
			if (elapsed >= 3500) NFH_ClearHeld(s);
		}
	}

	if (cur == wUnarmed && now > s.lockUntil && !aimPR)
	{
		NFH_Equip(ped, cur);
		s.lockUntil = now + 1;
	}

	if (now > s.nextCheck)
	{
		if (invoke<int>(0x0556E9D2ECF39D01, cur) == 0 && !(s.sideA != 0 && s.sideB != 0) && cur != s.sideA && cur != s.sideB)
		{
			if (!(armed || aimPR)) NFH_Equip(ped, cur);
			if (s.sideA == 0) s.sideA = cur;
			else if (s.sideB == 0) s.sideB = cur;
		}
		s.nextCheck = now + 1;
	}

	NFH_TrackSlots(s, now, cur, w, wUnarmed);
}

static void StableNpcCalm_Tick()
{
	static vector<Ped> s_npcs;
	static DWORD s_lastScan = 0;

	Ped player = PLAYER::PLAYER_PED_ID();
	if (!player || g_stables.empty() || DLC2::GET_IS_LOADING_SCREEN_ACTIVE() || !ENTITY::DOES_ENTITY_EXIST(player))
	{
		s_npcs.clear();
		return;
	}

	DWORD now = GetTickCount();
	if (now - s_lastScan >= 500)
	{
		s_lastScan = now;
		s_npcs.clear();

		int buf[32 + 1] = {};
		buf[0] = 32;
		int count = PED::GET_PED_NEARBY_PEDS(player, buf, -1, -1);
		for (int i = 0; i < count && i < 32; i++)
		{
			Ped ped = (Ped)buf[i + 1];
			if (!ped || !ENTITY::DOES_ENTITY_EXIST(ped) || ENTITY::IS_ENTITY_DEAD(ped)) continue;

			DWORD model = (DWORD)ENTITY::GET_ENTITY_MODEL(ped);
			if (model == 0) continue;

			bool isStableNpc = false;
			for (size_t k = 0; k < g_stables.size() && !isStableNpc; k++)
				if (g_stables[k].isNpcMode && g_stables[k].modelHash == model) isStableNpc = true;
			if (!isStableNpc) continue;

			s_npcs.push_back(ped);
			PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(ped, TRUE);
			PED::SET_PED_FLEE_ATTRIBUTES(ped, 0, FALSE);
			PED::SET_PED_CONFIG_FLAG(ped, 113, TRUE);
			PED::SET_PED_CONFIG_FLAG(ped, 217, TRUE);
			PED::SET_PED_CONFIG_FLAG(ped, 296, TRUE);
		}
	}

	for (size_t i = 0; i < s_npcs.size(); i++)
	{
		Ped ped = s_npcs[i];
		if (!ENTITY::DOES_ENTITY_EXIST(ped)) continue;
		PED::SET_PED_RESET_FLAG(ped, 49, TRUE);
		PED::SET_PED_RESET_FLAG(ped, 53, TRUE);
		PED::SET_PED_RESET_FLAG(ped, 185, TRUE);
	}
}

static void SetLockdownRegions(BOOL enabled)
{
	static const Any kRegions[] = {
		0x41759831, 0xD69B5B49, 0x5647E155, 0x129E1411, 0x0E95FF51,
		0x763A8A87, 0x33D88587, 0x99B6A1E6, 0x8966022D, 0x3AC128F9,
		0x27253ED3, 0x5046DD11, 0xD428627B, 0xFAF570C5
	};
	for (size_t i = 0; i < sizeof(kRegions) / sizeof(kRegions[0]); i++)
	{
		MAPREGION::_0xBE551C2CC421185D(kRegions[i], enabled);
		MAPREGION::_0x5B23DFF8E0948BB2(kRegions[i], enabled);
	}
}

namespace LAWEXT
{
	static void _SET_LAW_DISABLED(BOOL toggle) { invoke<Void>(0x8DE82BC774F3B862, toggle); }
	static void SET_LAW_SENSE_RANGE_MODIFIER(Player player, float range) { invoke<Void>(0xFEC85339AACA2A35, player, range); }
	static Blip BLIP_ADD_FOR_ENTITY(Any style, Entity entity) { return invoke<Blip>(0x23F74C2FDA6E7C61ull, style, entity); }
}

struct LawBlipState { Ped ped; Blip blip; };
static vector<LawBlipState> g_lawBlips;

static void UpdateLawBlips(Ped playerPed, const Vector3 &playerPos)
{
	for (size_t i = 0; i < g_lawBlips.size();)
	{
		Ped p = g_lawBlips[i].ped;
		bool keep = ENTITY::DOES_ENTITY_EXIST(p) && !ENTITY::IS_ENTITY_DEAD(p) && PED::GET_PED_TYPE(p) == 6;
		if (keep)
		{
			Vector3 pos = ENTITY::GET_ENTITY_COORDS(p, TRUE, TRUE);
			float dx = pos.x - playerPos.x, dy = pos.y - playerPos.y, dz = pos.z - playerPos.z;
			keep = (dx * dx + dy * dy + dz * dz <= 120.0f * 120.0f);
		}
		if (keep) { ++i; continue; }
		if (RADAR::DOES_BLIP_EXIST(g_lawBlips[i].blip))
		{
			Blip b = g_lawBlips[i].blip;
			RADAR::REMOVE_BLIP(&b);
		}
		g_lawBlips.erase(g_lawBlips.begin() + i);
	}

	int nearArr[64 + 1] = {}; nearArr[0] = 64;
	int nearCount = PED::GET_PED_NEARBY_PEDS(playerPed, nearArr, -1, -1);
	for (int i = 0; i < nearCount && i < 64; i++)
	{
		Ped p = (Ped)nearArr[i + 1];
		if (p == 0 || !ENTITY::DOES_ENTITY_EXIST(p) || PED::GET_PED_TYPE(p) != 6) continue;
		bool known = false;
		for (size_t k = 0; k < g_lawBlips.size(); k++)
			if (g_lawBlips[k].ped == p) { known = true; break; }
		if (known) continue;

		Blip b = LAWEXT::BLIP_ADD_FOR_ENTITY(0xE793A75A, p);
		if (b != 0)
		{
			RADAR::SET_BLIP_SCALE(b, 0.8f);
			LawBlipState entry = { p, b };
			g_lawBlips.push_back(entry);
		}
	}
}

static void ClearLawBlips()
{
	for (size_t i = 0; i < g_lawBlips.size(); i++)
		if (RADAR::DOES_BLIP_EXIST(g_lawBlips[i].blip))
		{
			Blip b = g_lawBlips[i].blip;
			RADAR::REMOVE_BLIP(&b);
		}
	g_lawBlips.clear();
}

static void BountyFreeRoam_Tick()
{
	static const DWORD ZERO_DEBOUNCE_MS = 1500;

	static bool  s_wasActive = false;
	static bool  s_disguised = false;
	static bool  s_lawEnabled = false;
	static bool  s_lawOff = false;
	static DWORD s_wantedZeroSince = 0;
	static DWORD s_lastRegion = 0;
	static DWORD s_lastMask = 0;
	static bool  s_lastMaskState = false;

	Ped ped = PLAYER::PLAYER_PED_ID();
	Player player = PLAYER::PLAYER_ID();
	bool havePed = ENTITY::DOES_ENTITY_EXIST(ped) && PLAYER::IS_PLAYER_PLAYING(player);
	bool newStory = false;
	const bool restoring = LockdownReturn::Tick(ped, havePed, newStory);
	if (newStory)
	{
		s_lawEnabled = s_lawOff = s_disguised = s_lastMaskState = false;
		s_wantedZeroSince = s_lastRegion = s_lastMask = 0;
		g_lawBlips.clear();
		SniperHook_SetDisguised(restoring);
	}

	if (g_clear_All_Bounties_and_Lockdown_Areas == 0)
	{
		if (s_wasActive)
		{
			PLAYER::SET_MAX_WANTED_LEVEL(5);
			PLAYER::SET_WANTED_LEVEL_MULTIPLIER(1.0f);
			PLAYER::RESET_WANTED_LEVEL_DIFFICULTY(player);
			SetLockdownRegions(TRUE);
			if (s_lawOff)
			{
				LAWEXT::_SET_LAW_DISABLED(FALSE);
				LAWEXT::SET_LAW_SENSE_RANGE_MODIFIER(player, 1.0f);
				s_lawOff = false;
			}
			s_wasActive = false;
		}
		ClearLawBlips();
		s_disguised = false;
		s_lastMaskState = false;
		s_lawEnabled = false;
		s_wantedZeroSince = 0;
		s_lastRegion = 0;
		s_lastMask = 0;
		SniperHook_SetDisguised(false);
		return;
	}

	if (!havePed)
	{
		SniperHook_SetDisguised(restoring);
		return;
	}
	s_wasActive = true;

	Vector3 lawPos = ENTITY::GET_ENTITY_COORDS(ped, TRUE, TRUE);
	UpdateLawBlips(ped, lawPos);

	DWORD now = GetTickCount();

	bool maskedNow = restoring || IsFaceCovered(ped);
	bool maskChanged = (maskedNow != s_lastMaskState);
	s_lastMaskState = maskedNow;
	if (maskChanged || now - s_lastMask >= 100)
	{
		s_lastMask = now;
		s_disguised = maskedNow;
	}
	SniperHook_SetDisguised(s_disguised);

	if (!s_lawEnabled && PED::IS_PED_SHOOTING(ped) != 0)
	{
		PLAYER::SET_MAX_WANTED_LEVEL(5);
		PLAYER::SET_WANTED_LEVEL_MULTIPLIER(1.0f);
		PLAYER::RESET_WANTED_LEVEL_DIFFICULTY(player);
		SetLockdownRegions(TRUE);
		if (s_lawOff)
		{
			LAWEXT::_SET_LAW_DISABLED(FALSE);
			LAWEXT::SET_LAW_SENSE_RANGE_MODIFIER(player, 1.0f);
			s_lawOff = false;
		}
		s_lawEnabled = true;
		s_wantedZeroSince = 0;
	}

	bool isWanted = PLAYER::GET_PLAYER_WANTED_LEVEL(player) != 0;

	if (s_lawEnabled || isWanted)
	{
		if (!isWanted)
		{
			if (!s_wantedZeroSince) s_wantedZeroSince = now;
			else if (now - s_wantedZeroSince >= ZERO_DEBOUNCE_MS)
			{
				s_lawEnabled = false;
				s_wantedZeroSince = 0;
			}
		}
		else
		{
			s_wantedZeroSince = 0;
			s_lawEnabled = true;
			if (s_lawOff)
			{
				LAWEXT::_SET_LAW_DISABLED(FALSE);
				LAWEXT::SET_LAW_SENSE_RANGE_MODIFIER(player, 1.0f);
				s_lawOff = false;
			}
		}
	}
	else if (s_disguised)
	{
		if (!s_lawOff || maskChanged)
		{
			LAWEXT::_SET_LAW_DISABLED(FALSE);
			LAWEXT::SET_LAW_SENSE_RANGE_MODIFIER(player, 0.0f);
			s_lawOff = true;
		}

		PLAYER::SET_MAX_WANTED_LEVEL(0);
		PLAYER::SET_WANTED_LEVEL_MULTIPLIER(0.0f);
		PLAYER::RESET_WANTED_LEVEL_DIFFICULTY(player);
		if (PLAYER::GET_PLAYER_WANTED_LEVEL(player) != 0)
			PLAYER::SET_PLAYER_WANTED_LEVEL(player, 0, FALSE);
		PLAYER::CLEAR_PLAYER_WANTED_LEVEL(player);
		PURSUIT::SET_PLAYER_WANTED_INTENSITY(player, 0);

		if (now - s_lastRegion >= 100 || maskChanged)
		{
			s_lastRegion = now;
			SetLockdownRegions(FALSE);
		}
	}
	else
	{
		if (s_lawOff || maskChanged)
		{
			LAWEXT::_SET_LAW_DISABLED(FALSE);
			LAWEXT::SET_LAW_SENSE_RANGE_MODIFIER(player, 1.0f);
			s_lawOff = false;
		}

		PLAYER::SET_MAX_WANTED_LEVEL(5);
		PLAYER::SET_WANTED_LEVEL_MULTIPLIER(1.0f);
		PLAYER::RESET_WANTED_LEVEL_DIFFICULTY(player);

		if (now - s_lastRegion >= 100 || maskChanged)
		{
			s_lastRegion = now;
			SetLockdownRegions(TRUE);
		}
	}
}

struct scrVector {
	float x, y, z, _pad;
};

struct scrVec3N {
	float x, y, z;
};

class scrNativeCallContext {
public:
	void* m_ReturnValue;
	uint32_t m_ArgCount;
	uint64_t* m_Args;
	uint32_t m_DataCount;
	uint32_t pad2;
	scrVector* m_OutVectors[4];
	scrVec3N m_InVectors[4];
	uint8_t _pad[96];

	template <typename T>
	T GetArg(int Index) const
	{
		return *(T*)&m_Args[Index];
	}
};

using scrNativeHandler = void(*)(scrNativeCallContext*);

static constexpr uint32_t joaat_hash(const char* String)
{
	uint32_t Hash = 0;
	while (*String)
	{
		char c = *String++;
		if (c >= 'A' && c <= 'Z')
			c += ('a' - 'A');
		Hash += c;
		Hash += (Hash << 10);
		Hash ^= (Hash >> 6);
	}
	Hash += (Hash << 3);
	Hash ^= (Hash >> 11);
	Hash += (Hash << 15);
	return Hash;
}

struct PatternByte {
	uint8_t value;
	bool wildcard;
};

static bool ParsePattern(const char* str, PatternByte* out, int* outCount)
{
	if (!str || !out || !outCount)
		return false;

	int count = 0;
	while (*str)
	{
		while (*str == ' ' || *str == '\t')
			str++;
		if (!*str)
			break;
		if (count >= 128)
			return false;

		if (*str == '?')
		{
			out[count].wildcard = true;
			out[count].value = 0;
			count++;
			if (str[1] == '?')
				str++;
			str++;
			continue;
		}

		auto hex = [](char c) -> int {
			if (c >= '0' && c <= '9') return c - '0';
			if (c >= 'a' && c <= 'f') return c - 'a' + 10;
			if (c >= 'A' && c <= 'F') return c - 'A' + 10;
			return -1;
		};

		if (!str[1])
			return false;
		int high = hex(str[0]);
		int low = hex(str[1]);
		if (high < 0 || low < 0)
			return false;

		out[count].wildcard = false;
		out[count].value = static_cast<uint8_t>((high << 4) | low);
		count++;
		str += 2;
	}

	*outCount = count;
	return count > 0;
}

static uintptr_t PatternScan(HMODULE module, const char* patternStr)
{
	if (!module || !patternStr)
		return 0;

	MODULEINFO info{};
	if (!GetModuleInformation(GetCurrentProcess(), module, &info, sizeof(info)))
		return 0;

	PatternByte pattern[128];
	int patLen = 0;
	if (!ParsePattern(patternStr, pattern, &patLen) || info.SizeOfImage < static_cast<SIZE_T>(patLen))
		return 0;

	const uint8_t* start = static_cast<const uint8_t*>(info.lpBaseOfDll);
	const uint8_t* end = start + info.SizeOfImage - patLen;

	for (const uint8_t* p = start; p <= end; ++p)
	{
		bool match = true;
		for (int i = 0; i < patLen; ++i)
		{
			if (!pattern[i].wildcard && p[i] != pattern[i].value)
			{
				match = false;
				break;
			}
		}
		if (match)
			return reinterpret_cast<uintptr_t>(p);
	}
	return 0;
}

static constexpr int HOOK_SIZE = 14;

struct NativeHook {
	uintptr_t target;
	uint8_t originalBytes[HOOK_SIZE];
	uintptr_t detour;
	DWORD originalProtect;
	bool active;
};

static void ApplyJump(uint8_t* dst, uintptr_t target)
{
	dst[0] = 0xFF;
	dst[1] = 0x25;
	const uint32_t zeroDisplacement = 0;
	const uint64_t absoluteTarget = static_cast<uint64_t>(target);
	memcpy(dst + 2, &zeroDisplacement, sizeof(zeroDisplacement));
	memcpy(dst + 6, &absoluteTarget, sizeof(absoluteTarget));
}

static bool HookInstall(NativeHook* hook, uintptr_t target, uintptr_t detour)
{
	if (!hook || !target || !detour)
		return false;
	if (hook->active)
		return hook->target == target && hook->detour == detour;

	hook->target = target;
	hook->detour = detour;
	hook->originalProtect = 0;

	memcpy(hook->originalBytes, (void*)target, HOOK_SIZE);

	DWORD oldProtect;
	if (!VirtualProtect((void*)target, HOOK_SIZE, PAGE_EXECUTE_READWRITE, &oldProtect))
		return false;
	hook->originalProtect = oldProtect;

	ApplyJump((uint8_t*)target, detour);
	FlushInstructionCache(GetCurrentProcess(), (LPCVOID)target, HOOK_SIZE);

	DWORD ignoredProtect = 0;
	VirtualProtect((void*)target, HOOK_SIZE, oldProtect, &ignoredProtect);
	hook->active = true;
	return true;
}

static void HookRemove(NativeHook* hook)
{
	if (!hook->active) return;

	DWORD oldProtect;
	if (!VirtualProtect((void*)hook->target, HOOK_SIZE, PAGE_EXECUTE_READWRITE, &oldProtect))
		return;
	memcpy((void*)hook->target, hook->originalBytes, HOOK_SIZE);
	FlushInstructionCache(GetCurrentProcess(), (LPCVOID)hook->target, HOOK_SIZE);
	DWORD ignoredProtect = 0;
	VirtualProtect((void*)hook->target, HOOK_SIZE, hook->originalProtect, &ignoredProtect);

	hook->active = false;
}

static void HookCallOriginal(NativeHook* hook, scrNativeCallContext* ctx)
{
	if (!hook || !hook->active || !hook->target || !ctx)
		return;

	DWORD oldProtect = 0;
	if (!VirtualProtect((void*)hook->target, HOOK_SIZE, PAGE_EXECUTE_READWRITE, &oldProtect))
		return;

	memcpy((void*)hook->target, hook->originalBytes, HOOK_SIZE);
	FlushInstructionCache(GetCurrentProcess(), (LPCVOID)hook->target, HOOK_SIZE);
	DWORD ignoredProtect = 0;
	VirtualProtect((void*)hook->target, HOOK_SIZE, hook->originalProtect, &ignoredProtect);

	using Fn = void(*)(scrNativeCallContext*);
	((Fn)hook->target)(ctx);

	if (VirtualProtect((void*)hook->target, HOOK_SIZE, PAGE_EXECUTE_READWRITE, &oldProtect))
	{
		ApplyJump((uint8_t*)hook->target, hook->detour);
		FlushInstructionCache(GetCurrentProcess(), (LPCVOID)hook->target, HOOK_SIZE);
		VirtualProtect((void*)hook->target, HOOK_SIZE, hook->originalProtect, &ignoredProtect);
	}
}

using GetNativeHandlerFn = scrNativeHandler(*)(uint64_t hash);

static GetNativeHandlerFn g_GetNativeHandler = nullptr;

static scrNativeHandler QueryNativeHandler(uint64_t hash)
{
	if (!g_GetNativeHandler) return nullptr;
	return g_GetNativeHandler(hash);
}

static NativeHook g_shootHook{};
static NativeHook g_angledAreaHook{};
static bool g_disguised = false;

static constexpr uint32_t WEAPON_SNIPERRIFLE_CARCANO_HASH = joaat_hash("WEAPON_SNIPERRIFLE_CARCANO");
static constexpr uint32_t GUARMA_ORIGIN_X_BITS = 0x44BBD654;

static void Detour_ShootSingleBullet(scrNativeCallContext* ctx)
{
	if (g_disguised && ctx && ctx->m_Args && ctx->m_ArgCount > 8 &&
		ctx->GetArg<uint32_t>(8) == WEAPON_SNIPERRIFLE_CARCANO_HASH)
	{
		return;
	}

	HookCallOriginal(&g_shootHook, ctx);
}

static void Detour_IsEntityInAngledArea(scrNativeCallContext* ctx)
{
	if (g_disguised && ctx && ctx->m_Args && ctx->m_ArgCount > 1 &&
		ctx->GetArg<uint32_t>(1) == GUARMA_ORIGIN_X_BITS)
	{
		if (ctx->m_ReturnValue) *static_cast<BOOL *>(ctx->m_ReturnValue) = FALSE;
		return;
	}

	HookCallOriginal(&g_angledAreaHook, ctx);
}

static void SniperHook_SetDisguised(bool disguised)
{
	g_disguised = disguised;
}

static GetNativeHandlerFn ResolveNativeHandlerLookup()
{
	HMODULE gameModule = GetModuleHandle(NULL);
	if (!gameModule) return nullptr;

	uintptr_t callSite = PatternScan(gameModule, "E8 ?? ?? ?? ?? 42 8B 9C FE");
	if (!callSite) return nullptr;

	int32_t relOffset = 0;
	memcpy(&relOffset, reinterpret_cast<const void*>(callSite + 1), sizeof(relOffset));
	return reinterpret_cast<GetNativeHandlerFn>(callSite + 5 + static_cast<intptr_t>(relOffset));
}

static bool SniperHook_Initialize()
{
	if (g_shootHook.active && g_angledAreaHook.active)
		return true;

	g_GetNativeHandler = ResolveNativeHandlerLookup();
	if (!g_GetNativeHandler)
		return false;

	scrNativeHandler shootHandler = QueryNativeHandler(0x867654CBC7606F2C);
	scrNativeHandler angledAreaHandler = QueryNativeHandler(0xD3151E53134595E5);

	if (!shootHandler || !angledAreaHandler)
		return false;

	if (!HookInstall(&g_shootHook, (uintptr_t)shootHandler, (uintptr_t)Detour_ShootSingleBullet))
		return false;

	if (!HookInstall(&g_angledAreaHook, (uintptr_t)angledAreaHandler, (uintptr_t)Detour_IsEntityInAngledArea))
	{
		HookRemove(&g_shootHook);
		return false;
	}

	return true;
}

void SniperHook_Shutdown()
{
	HookRemove(&g_shootHook);
	HookRemove(&g_angledAreaHook);
	g_GetNativeHandler = nullptr;
}

#include <cstdio>
#include <cctype>

static const int kArrayHeader = 40 + 1095 + 1;
static constexpr int kAcceptedHorseShop = 1931204;
static const int kStride      = 436;
static const int kSlots       = 7;
static const int kHorsePedArray = 1900383;
static const int kHorsePedStride = 45;
static const int kFBreed      = 8;
static const int kFModel      = 9;
static const int kFGender     = 10;
static const int kFState      = 14;
static inline int GIdx(int slot, int field) { return kArrayHeader + 1 + slot * kStride + field; }

static bool   g_enabled = false;

static bool ReadScriptValue(const volatile uint64_t *p, uint64_t &out)
{
	if (!p) return false;
	__try { out = *p; } __except (1) { return false; }
	return true;
}
static bool RdG64(int idx, uint64_t &out)
{
	return ReadScriptValue(getGlobalPtr(idx), out);
}
static bool RdG(int idx, uint32_t &out)
{
	uint64_t v = 0;
	if (!RdG64(idx, v)) return false;
	out = (uint32_t)(v & 0xFFFFFFFFull);
	return true;
}
static bool WrG(int idx, uint32_t v)
{
	UINT64 *p = getGlobalPtr(idx);
	if (!p) return false;
	__try { *(volatile uint32_t *)p = v; } __except (1) { return false; }
	return true;
}

namespace HorseRaceProgress
{
	struct RaceRival
	{
		const char *breed;
		const char *fallback;
		uint32_t historyId;
		Hash mount;
	};
	static constexpr RaceRival rivals[] = {
		{ "BREED_AMERICANSTANDARDBRED_BLACK", "Black American Standardbred", 27, joaat_hash("A_C_HORSE_AMERICANSTANDARDBRED_BLACK") },
		{ "BREED_NOKOTA_WHITEROAN", "White Roan Nokota", 147, joaat_hash("A_C_HORSE_NOKOTA_WHITEROAN") },
		{ "BREED_THOROUGHBRED_BRINDLE", "Brindle Thoroughbred", 267, joaat_hash("A_C_HORSE_THOROUGHBRED_BRINDLE") }
	};

	using Results = std::array<uint32_t, _countof(rivals)>;

	static constexpr int riderAtPoint[] = { 2, 1, 1, 1, 1, 0, 0, 0, 2, 2, 2 };
	static constexpr float points[][3] = {
		{1908.322f, -1583.275f, 42.6331f}, {-1738.734f, 391.4279f, 108.8374f},
		{-1130.605f, 460.2371f, 56.677f}, {-1731.106f, -832.389f, 97.45f},
		{-1555.696f, 153.446f, 104.902f}, {703.0021f, 1421.519f, 177.4066f},
		{1481.706f, 1013.085f, 167.6041f}, {2159.43f, 444.6013f, 83.4389f},
		{1688.494f, -1617.637f, 52.7785f}, {1548.366f, -1415.864f, 61.3286f},
		{860.2926f, -890.3083f, 51.4971f}
	};
	static_assert(_countof(riderAtPoint) == _countof(points), "Race point count mismatch");

	static constexpr uint32_t Sites(int rival)
	{
		uint32_t mask = 0;
		for (int i = 0; i < int(_countof(points)); ++i)
			if (riderAtPoint[i] == rival) mask |= 1u << i;
		return mask;
	}

	static bool Read(Results &result, Results *refusals = nullptr)
	{
		constexpr int history = 17504 + 1003;
		static uint64_t records[180][6];
		uint32_t count = 0, sp = 0;
		if (!RdG(1572887 + 12, sp) || sp != 0xFFFFFFFFu ||
			!RdG(history, count) || !count || count > _countof(records)) return false;
		auto *data = getGlobalPtr(history + 1);
		if (!data || !Satchel_Read(reinterpret_cast<uintptr_t>(data), records, count * sizeof(records[0]))) return false;

		for (size_t i = 0; i < _countof(rivals); ++i)
		{
			for (uint32_t row = 0; row < count; ++row)
			{
				if (static_cast<uint32_t>(records[row][0]) != rivals[i].historyId) continue;
				result[i] = static_cast<uint32_t>(records[row][1]);
				if (refusals) (*refusals)[i] = static_cast<uint32_t>(records[row][2]);
				break;
			}
		}
		return true;
	}

	static bool CanRequest(int rider, int history, const Results &result, uint32_t closed)
	{
		if (result[rider] >= 3) return false;
		if (!closed) return true;
		uint32_t total = 0;
		if (closed != 1 || !result[rider] || !RdG(history, total) || total < 6) return false;
		for (int i = 0; i < int(_countof(rivals)); ++i)
			if (i != rider && result[i] != 3) return false;
		return true;
	}
}

namespace RoadEncounters
{
	static constexpr int table = 1310750, coords = table + 13358, slots = table + 13321, pending = 1327479;
	static constexpr int raceId = 27, escortId = 17, escortStart = 187, escortCount = 12;
	static constexpr int escortBeforeStart = escortCount - 1, escortEntry = table + 1 + escortId * 111;
	static constexpr int raceStart = 259, raceEntry = table + 1 + raceId * 111;
	static constexpr int raceHistory = 17504 + 43 + raceId * 8;
	static constexpr int32_t encounterDelay = 12 * 60 * 60;
	static constexpr uint32_t naturalBlock = 1u << 19;
	static bool raceBlocked = false;
	static bool escortBlocked = false;
	static constexpr uint32_t none = 0xFFFFFFFFu;

	static bool Matches(int index, uint32_t expected)
	{
		uint32_t value;
		return RdG(index, value) && value == expected;
	}

	static float Distance2(const Vector3 &a, float x, float y)
	{
		const float dx = a.x - x, dy = a.y - y;
		return dx * dx + dy * dy;
	}

	static bool EscortTableReady()
	{
		char name[sizeof("beat_escort")] = {};
		return Matches(1572887 + 12, none) && Matches(table, 120) && Matches(coords, 892) &&
			Satchel_Read(reinterpret_cast<uintptr_t>(getGlobalPtr(escortEntry + 40)), name, sizeof(name)) &&
			memcmp(name, "beat_escort", sizeof(name)) == 0;
	}

	static void ReleaseEscortBlock()
	{
		if (!escortBlocked) return;
		uint32_t flags;
		if (EscortTableReady() && RdG(escortEntry + 1, flags) && (flags & naturalBlock))
			WrG(escortEntry + 1, flags & ~naturalBlock);
		escortBlocked = false;
	}

	static void BlockNaturalEscort()
	{
		uint32_t flags;
		if (!RdG(escortEntry + 1, flags) || (flags & naturalBlock)) return;
		escortBlocked = WrG(escortEntry + 1, flags | naturalBlock);
	}

	static bool RaceTableReady()
	{
		char name[sizeof("beat_horse_race")] = {};
		return Matches(1572887 + 12, none) && Matches(table, 120) && Matches(coords, 892) &&
			Matches(slots, 4) && Matches(raceEntry + 2, 3) && Matches(raceEntry + 37, _countof(HorseRaceProgress::points)) &&
			Matches(raceEntry + 38, 8192) && Matches(raceEntry + 44, 0x430C0000u) && Matches(raceEntry + 62, 5400) &&
			Satchel_Read(reinterpret_cast<uintptr_t>(getGlobalPtr(raceEntry + 40)), name, sizeof(name)) &&
			memcmp(name, "beat_horse_race", sizeof(name)) == 0;
	}

	static void ReleaseRaceBlock()
	{
		if (!raceBlocked) return;
		uint32_t flags;
		if (RaceTableReady() && RdG(raceEntry + 1, flags) && (flags & naturalBlock))
			WrG(raceEntry + 1, flags & ~naturalBlock);
		raceBlocked = false;
	}

	static void BlockNaturalRace()
	{
		uint32_t flags;
		if (!RdG(raceEntry + 1, flags) || (flags & naturalBlock)) return;
		raceBlocked = WrG(raceEntry + 1, flags | naturalBlock);
	}

	static bool StartEnabled(int event)
	{
		uint32_t flags;
		if (!RdG(table + 1 + event * 111 + 1, flags)) return false;
		if ((event == escortId && escortBlocked) || (event == raceId && raceBlocked)) flags &= ~naturalBlock;
		return !(flags & ((1u << 9) | naturalBlock));
	}

	struct EscortSites
	{
		Vector3 points[escortCount] = {};
		uint32_t used = none;

		bool Valid(int i) const
		{
			if (i < 0 || i >= escortCount) return false;
			const auto &p = points[i];
			return fabsf(p.x) < 10000.0f && fabsf(p.y) < 10000.0f && fabsf(p.z) < 3000.0f &&
				(fabsf(p.x) > 1.0f || fabsf(p.y) > 1.0f);
		}

		bool Available(int i) const
		{
			return Valid(i) && !(used & (1u << i));
		}

		bool Read()
		{
			constexpr int history = 17504 + 43 + escortId * 8;
			static_assert(escortStart / 31 == (escortStart + escortCount - 1) / 31, "Escort point flags");
			uint32_t flags;
			if (!EscortTableReady() ||
				!Matches(history + 6, 0) || !Matches(history + 7, 1) ||
				!StartEnabled(escortId) || !RdG(history + 5, flags) || flags >= 7 ||
				!RdG(17504 + 13 + escortStart / 31, flags) ||
				!Satchel_Read(reinterpret_cast<uintptr_t>(getGlobalPtr(coords + 1 + escortStart * 3)), points, sizeof(points)))
				return false;
			used = flags >> (escortStart % 31);
			return true;
		}
	};

	static constexpr float visitRadius2 = 33.0f * 33.0f;

	static int ClockSeconds()
	{
		const int day = TIME::GET_CLOCK_DAY_OF_WEEK(), hour = TIME::GET_CLOCK_HOURS();
		const int minute = TIME::GET_CLOCK_MINUTES(), second = TIME::GET_CLOCK_SECONDS();
		if (day < 0 || day >= 7 || hour < 0 || hour >= 24 || minute < 0 || minute >= 60 ||
			second < 0 || second >= 60) return -1;
		return day * 86400 + hour * 3600 + minute * 60 + second;
	}

	static int Elapsed(int start, int end)
	{
		if (start < 0 || end < 0) return 0;
		int elapsed = end - start;
		if (elapsed < -5 * 86400) elapsed += 7 * 86400;
		return (std::max)(0, elapsed);
	}

	struct Route
	{
		int order[escortCount] = {};
		int count = 0, step = 0;
		bool available = false, waiting = false;
		uint32_t since = 0;

		int Point() const { return step < count ? order[step] : -1; }
		int Target() const { return available ? Point() : -1; }
		bool Final() const { return available && step + 1 == count; }

		template<class Location>
		void Plan(Vector3 pos, uint32_t remaining, uint32_t eligible, Location location, int departing = -1)
		{
			while (remaining && count < escortCount)
			{
				uint32_t candidates = remaining;
				const uint32_t last = remaining & eligible;
				if (last && !(last & (last - 1)) && remaining != last) candidates &= ~last;
				if (!count && departing >= 0 && (candidates & (candidates - 1))) candidates &= ~(1u << departing);
				int best = -1;
				float shortest = 1.0e10f;
				for (int i = 0; i < escortCount; ++i)
				{
					if (!(candidates & (1u << i))) continue;
					const auto &p = location(i);
					const float d2 = Distance2(pos, p.x, p.y);
					if (d2 < shortest) { shortest = d2; best = i; }
				}
				if (best < 0) { count = 0; return; }
				order[count++] = best;
				remaining &= ~(1u << best);
				pos = location(best);
			}
		}

		void Visit(float distance2, uint32_t now)
		{
			if (!available || step + 1 >= count) return;
			if (!waiting)
			{
				if (distance2 > visitRadius2) return;
				waiting = true;
				since = now;
			}
			if (now - since < 5000u) return;
			waiting = false;
			++step;
		}
	};

	struct EscortVisit : Route
	{
		bool encountered = false, responded = false;
		uint32_t lastRequest = 0;
		Vector3 origin = {};
		int departing = -1, cooldown = -1;

		bool Cooling() const { return cooldown >= 0; }
		bool Ready() const { return Final() && !encountered && !Cooling(); }

		void Finish()
		{
			const int lastSite = Point();
			const bool ignored = encountered && !responded;
			*this = {};
			departing = lastSite;
			if (ignored) cooldown = ClockSeconds();
		}

		void UpdateCooldown()
		{
			if (Cooling() && Elapsed(cooldown, ClockSeconds()) >= encounterDelay) cooldown = -1;
		}
	};

	struct RaceRoute : Route
	{
		bool reachedFinal = false;

		int Number(int site) const
		{
			if (available)
				for (int i = step; i < count; ++i)
					if (order[i] == site) return i + 1;
			return 0;
		}

		void Update(const Vector3 &pos, uint32_t sites, uint32_t now)
		{
			using namespace HorseRaceProgress;
			static_assert(_countof(points) <= _countof(order), "Race route capacity");
			available = sites != 0;
			if (!available || Final()) return;
			if (!count)
				for (int i = 0; i < int(_countof(points)); ++i)
					if (sites & (1u << i)) order[count++] = i;

			float distance[_countof(points)];
			for (int i = step; i < count; ++i)
			{
				const int site = order[i];
				distance[site] = Distance2(pos, points[site][0], points[site][1]);
			}
			const int first = step + (waiting ? 1 : 0);
			for (int i = first + 1; i < count; ++i)
			{
				const int site = order[i];
				int j = i;
				while (j > first && distance[site] < distance[order[j - 1]])
				{
					order[j] = order[j - 1];
					--j;
				}
				order[j] = site;
			}
			Visit(distance[Point()], now);
		}
	};

	struct RaceAttempt
	{
		int rider = -1, decisionClock = -1;
		uint32_t lastRequest = 0, previousResult = 0, previousRefusals = 0;
		bool answered = false;
	};

	struct RaceClock
	{
		int previous = -1, limit = -1;
		int32_t remaining = 0;
		uint32_t state = 0;
		Ped ped = 0;
		ULONGLONG sampled = 0;
	};

	struct Selection
	{
		RaceRoute races[_countof(HorseRaceProgress::rivals)];
		EscortVisit escort;
		RaceAttempt attempt;
		RaceClock clock;

		void ResetRaces()
		{
			for (auto &race : races) race = {};
			attempt = {};
			clock = {};
		}

		bool Final(int i) const
		{
			if (i < 0 || i >= int(_countof(HorseRaceProgress::points))) return false;
			const int r = HorseRaceProgress::riderAtPoint[i];
			const auto &v = races[r];
			return v.Final() && v.Point() == i;
		}
	};
	static Selection selected;

	static uint32_t RaceMask(HorseRaceProgress::Results &progress,
		HorseRaceProgress::Results *refusals = nullptr)
	{
		constexpr int history = raceHistory;
		const int hour = TIME::GET_CLOCK_HOURS();
		uint32_t remaining, state, closed;
		if (selected.attempt.answered || hour < 6 || hour >= 20 ||
			!StartEnabled(raceId) || !Matches(history + 7, 1) ||
			!RdG(history + 5, state) || !state || state >= 7 ||
			!RdG(history + 4, remaining) || static_cast<int32_t>(remaining) > 0 ||
			!RdG(history + 6, closed) ||
			!HorseRaceProgress::Read(progress, refusals)) return 0;
		uint32_t mask = 0;
		for (int i = 0; i < int(progress.size()); ++i)
			if (HorseRaceProgress::CanRequest(i, history, progress, closed)) mask |= HorseRaceProgress::Sites(i);
		return mask;
	}

	static bool TownOpen(int region)
	{
		uint32_t flags;
		return RdG(23118 + 1 + region * 11, flags) && !(flags & ((1u << 25) | (1u << 26)));
	}

	static bool EscortTownOpen(int i)
	{
		return TownOpen((i < 2 || i >= 9) ? 3 : 69);
	}

	static void Select(const Vector3 &pos, const EscortSites &sites, bool raceRunning, bool escortRunning)
	{
		if (!g_horseRaces && !g_escort) return;
		const uint32_t now = GAMEPLAY::GET_GAME_TIMER();
		if (g_horseRaces)
		{
			using namespace HorseRaceProgress;
			Results progress = {};
			const uint32_t allowed = raceRunning || Matches(pending, raceId) ? 0 : RaceMask(progress);
			for (int r = 0; r < int(_countof(rivals)); ++r)
				selected.races[r].Update(pos, allowed & Sites(r), now);
		}
		if (!g_escort) return;
		auto &route = selected.escort;
		if (route.Cooling()) return;
		if (escortRunning) return;
		if (route.encountered) { route.Finish(); return; }
		route.available = false;
		if (sites.used == none) return;
		if (!route.count)
		{
			uint32_t eligible = 0;
			const bool lagras = TownOpen(3), emerald = TownOpen(69);
			for (int i = 0; i < escortCount; ++i)
			{
				if (!sites.Valid(i)) return;
				if (sites.Available(i) && ((i < 2 || i >= 9) ? lagras : emerald)) eligible |= 1u << i;
			}
			if (!eligible) return;
			route.Plan(pos, (1u << escortCount) - 1, eligible, [&](int i) { return sites.points[i]; }, route.departing);
		}
		const int i = route.Point();
		if (!sites.Valid(i)) return;
		const auto &p = sites.points[i];
		route.available = true;
		route.Visit(Distance2(pos, p.x, p.y), now);
		if (route.Final()) route.available = sites.Available(route.Point()) && EscortTownOpen(route.Point());
	}

	static bool Queue(Player player, int event, int closest)
	{
		if ((event != raceId && event != escortId) || closest < 0 ||
			closest >= (event == raceId ? int(_countof(HorseRaceProgress::points)) : escortCount)) return false;
		const int entry = table + 1 + event * 111, history = 17504 + 43 + event * 8;
		if (event == raceId && (!g_horseRaces || !selected.Final(closest) || selected.attempt.answered)) return false;
		if (!Matches(1572887 + 12, none) || !Matches(table, 120) || !Matches(coords, 892) || !Matches(slots, 4)) return false;
		if (!Matches(16, 0) || !Matches(18, 0) || !Matches(pending, none) || !Matches(pending + 3, 0) || !Matches(entry + 48, 0) ||
			!Matches(table + 16075, 0) || !Matches(table + 16076, 0) || !Matches(table + 16077, 0) ||
			!Matches(table + 16103, 0) || !Matches(table + 16104, 0) || !Matches(table + 16105, 0) ||
			!Matches(history + 7, 1)) return false;
		uint32_t cooldown = 0;
		if (event == raceId && (!RdG(history + 4, cooldown) || static_cast<int32_t>(cooldown) > 0)) return false;
		uint32_t state = 0;
		if (!RdG(history + 5, state) || state >= 7 || (event == raceId && !state)) return false;
		uint32_t block = 0;
		if (!RdG(table + 16035, block) || (block & 1u) || !StartEnabled(event)) return false;
		if (event == escortId)
		{
			const int site = escortStart + closest;
			uint32_t pointFlags;
			if (!selected.escort.Ready() || selected.escort.Point() != closest || !Matches(history + 6, 0) ||
				!RdG(17504 + 13 + site / 31, pointFlags) || (pointFlags & (1u << (site % 31)))) return false;
		}
		const int controllers = SCRIPT::_GET_NUMBER_OF_INSTANCES_OF_SCRIPT_WITH_NAME_HASH(Joaat("medium_update"));
		const int races = SCRIPT::_GET_NUMBER_OF_INSTANCES_OF_SCRIPT_WITH_NAME_HASH(Joaat("beat_horse_race"));
		if (controllers != 1 || races != 0 ||
			SCRIPT::_GET_NUMBER_OF_INSTANCES_OF_SCRIPT_WITH_NAME_HASH(joaat_hash("beat_escort")) != 0) return false;

		int slot = -1, occupied = 0;
		for (int i = 0; i < 4; ++i)
		{
			uint32_t id = 0;
			if (!RdG(slots + 1 + i * 9, id)) return false;
			if (id == none) { if (i && slot < 0) slot = i; }
			else { if (id >= 120 || id == raceId || id == escortId) return false; ++occupied; }
		}
		if (slot < 0 || occupied >= 3) return false;

		uint32_t previous[4] = {};
		const int fields[4] = { pending + 1, pending + 2, pending + 10, table + 16075 };
		const uint32_t values[4] = { static_cast<uint32_t>(player), static_cast<uint32_t>(slot), static_cast<uint32_t>(closest), 1 };
		for (int i = 0; i < 4; ++i) if (!RdG(fields[i], previous[i])) return false;
		if (!Matches(pending, none) || !Matches(pending + 3, 0) || !Matches(table + 16075, 0)) return false;
		int written = 0;
		for (; written < 4; ++written)
			if (!WrG(fields[written], values[written])) break;
		if (written == 4 && WrG(pending, event)) return true;
		while (written > 0)
		{
			--written;
			WrG(fields[written], previous[written]);
		}
		return false;
	}

	static bool CanApproach(Player player, Ped ped)
	{
		return PLAYER::IS_PLAYER_PLAYING(player) && !PED::IS_PED_INJURED(ped) &&
			PED::IS_PED_ON_MOUNT(ped) && !PED::IS_PED_IN_COMBAT(ped, 0) && CAM::IS_SCREEN_FADED_IN() &&
			PLAYER::IS_PLAYER_CONTROL_ON(player) && PLAYER::GET_PLAYER_WANTED_LEVEL(player) == 0 &&
			!GAMEPLAY::GET_MISSION_FLAG();
	}

	static bool StartFinalEscort(Player player, Ped ped, const Vector3 &pos)
	{
		auto &route = selected.escort;
		const int site = route.Point();
		EscortSites sites;
		if (!sites.Read() || !sites.Available(site) || !EscortTownOpen(site)) return false;
		const auto &p = sites.points[site];
		if (Distance2(pos, p.x, p.y) > 210.0f * 210.0f) return false;
		const uint32_t now = GAMEPLAY::GET_GAME_TIMER();
		if ((route.lastRequest && now - route.lastRequest < 3500u) || !CanApproach(player, ped)) return true;
		const Ped mount = PED::GET_MOUNT(ped);
		if (!mount || !ENTITY::DOES_ENTITY_EXIST(mount) || ENTITY::IS_ENTITY_DEAD(mount) ||
			PED::_0xA911EE21EDF69DAF(mount)) return true;
		if (Queue(player, escortId, site))
		{
			ReleaseEscortBlock();
			route.lastRequest = now;
		}
		return true;
	}

	static void ObserveRace()
	{
		auto read = [](int index, uint32_t &value) {
			auto *slot = getStaticPtr("beat_horse_race", index);
			return slot && Satchel_Read(reinterpret_cast<uintptr_t>(slot), value);
		};
		uint32_t event, point, rider, phase;
		if (!read(18, event) || event != raceId ||
			!read(70, point) || point >= _countof(HorseRaceProgress::points) ||
			!read(402, rider) || rider != uint32_t(HorseRaceProgress::riderAtPoint[point]) ||
			!read(1011, phase) || phase < 5 || phase > 12) return;
		auto &attempt = selected.attempt;
		attempt.rider = static_cast<int>(rider);
		attempt.answered = true;
		if (attempt.decisionClock < 0 && (phase == 5 || phase >= 9))
			attempt.decisionClock = ClockSeconds();
	}

	static bool RaceDelayActive(Player player, Ped ped, ULONGLONG now)
	{
		auto &attempt = selected.attempt;
		auto &timer = selected.clock;
		uint32_t raw, state;
		if (!RdG(raceHistory + 4, raw) || !RdG(raceHistory + 5, state) || !state || state >= 7 ||
			!Matches(raceHistory + 7, 1)) return true;
		if (!attempt.answered && attempt.rider >= 0)
		{
			HorseRaceProgress::Results results = {}, refusals = {};
			if (!HorseRaceProgress::Read(results, &refusals)) return true;
			const int r = attempt.rider;
			if (results[r] > attempt.previousResult || refusals[r] > attempt.previousRefusals)
				attempt.answered = true;
			else if (uint32_t(GAMEPLAY::GET_GAME_TIMER()) - attempt.lastRequest >= 3500u) attempt = {};
			else return true;
		}
		const int32_t current = static_cast<int32_t>(raw);
		if (!attempt.answered && current <= 0)
		{
			timer = {};
			return false;
		}
		const int clock = ClockSeconds();
		int32_t target = (std::min)(current, encounterDelay);
		if (attempt.answered)
		{
			target = (std::max)(0, encounterDelay - Elapsed(attempt.decisionClock, clock));
			timer = {};
		}
		else
		{
			const bool continuous = timer.previous >= 0 && clock >= 0 && timer.state == state &&
				timer.ped == ped && now - timer.sampled <= 10000 && current <= timer.remaining;
			if (!continuous) timer.limit = -1;
			else
			{
				if (timer.limit >= 0) timer.limit = (std::max)(0, timer.limit - (timer.remaining - current));
				const int elapsed = Elapsed(timer.previous, clock);
				if (elapsed > 300)
				{
					const int limit = (std::max)(0, (std::min)(timer.remaining, encounterDelay) - elapsed);
					timer.limit = timer.limit < 0 ? limit : (std::min)(timer.limit, limit);
				}
			}
			if (timer.limit >= 0) target = (std::min)(target, timer.limit);
		}
		const bool applied = target == current || (PLAYER::IS_PLAYER_PLAYING(player) && !GAMEPLAY::GET_MISSION_FLAG() &&
			Matches(raceHistory + 4, raw) && WrG(raceHistory + 4, static_cast<uint32_t>(target)));
		if (applied)
		{
			timer.limit = -1;
			if (attempt.answered)
			{
				selected.races[attempt.rider] = {};
				attempt = {};
			}
		}
		timer.previous = clock;
		timer.ped = ped;
		timer.sampled = now;
		timer.remaining = applied ? target : current;
		timer.state = state;
		return true;
	}

	static bool RoutedToEscort(const Vector3 &pos)
	{
		const int site = selected.escort.Target();
		if (!g_escort || site < 0 || !RADAR::IS_WAYPOINT_ACTIVE()) return false;
		EscortSites sites;
		if (!sites.Read() || !sites.Valid(site)) return false;
		const auto &p = sites.points[site];
		return Distance2(pos, p.x, p.y) <= 550.0f * 550.0f &&
			Distance2(RADAR::GET_WAYPOINT_COORDS_3D(), p.x, p.y) < 45.0f * 45.0f;
	}
}

static void RoadEncounters_Tick()
{
	using namespace RoadEncounters;
	const bool finalEscort = g_escort && selected.escort.Ready();
	if ((!g_horseRaces && !finalEscort) || !g_markersReady) return;
	static ULONGLONG nextCheck = 0;
	const ULONGLONG now = GetTickCount64();
	if (now < nextCheck) return;
	nextCheck = now + 500;
	if (NETWORK::NETWORK_IS_SESSION_ACTIVE() || NETWORK::NETWORK_IS_GAME_IN_PROGRESS()) return;
	const Player player = PLAYER::PLAYER_ID();
	const Ped ped = PLAYER::PLAYER_PED_ID();
	if (!ENTITY::DOES_ENTITY_EXIST(ped)) return;
	const Vector3 pos = ENTITY::GET_ENTITY_COORDS(ped, TRUE, TRUE);
	bool available = false;
	if (g_horseRaces && RaceTableReady())
	{
		const bool running = SCRIPT::_GET_NUMBER_OF_INSTANCES_OF_SCRIPT_WITH_NAME_HASH(joaat_hash("beat_horse_race")) > 0;
		if (running || Matches(raceEntry + 48, 1) || Matches(pending, raceId))
		{
			ReleaseRaceBlock();
			if (running) ObserveRace();
			return;
		}
		BlockNaturalRace();
		available = !RaceDelayActive(player, ped, now);
	}
	if (finalEscort && StartFinalEscort(player, ped, pos)) return;
	if (!available) return;
	using namespace HorseRaceProgress;
	int closest = -1;
	float distance2 = 180.0f * 180.0f;
	for (const auto &route : selected.races)
	{
		const int i = route.Target();
		if (!selected.Final(i)) continue;
		const float d2 = Distance2(pos, points[i][0], points[i][1]);
		if (d2 <= distance2) { closest = i; distance2 = d2; }
	}
	if (closest < 0 || !CanApproach(player, ped) || RoutedToEscort(pos)) return;
	Results results = {}, refusals = {};
	if (!(RaceMask(results, &refusals) & (1u << closest))) return;
	for (int axis = 0; axis < 3; ++axis)
	{
		uint32_t bits;
		float value;
		if (!RdG(coords + 1 + (raceStart + closest) * 3 + axis, bits)) return;
		memcpy(&value, &bits, sizeof(value));
		if (!(fabsf(value - points[closest][axis]) < 0.05f)) return;
	}
	if (!Queue(player, raceId, closest)) return;
	const int r = riderAtPoint[closest];
	selected.attempt = { r, -1, uint32_t(GAMEPLAY::GET_GAME_TIMER()), results[r], refusals[r], false };
	ReleaseRaceBlock();
}

struct SlotInfo { bool ok; uint32_t state, breed, model, gender; };
static SlotInfo ReadSlot(int slot)
{
	SlotInfo s = {};
	if (!RdG(GIdx(slot, kFState), s.state)) return s;
	if (!RdG(GIdx(slot, kFBreed), s.breed)) return s;
	if (!RdG(GIdx(slot, kFModel), s.model)) return s;
	if (!RdG(GIdx(slot, kFGender), s.gender)) return s;
	s.ok = true;
	return s;
}
static bool WritePair(int slot, uint32_t breed, uint32_t model)
{
	const SlotInfo previous = ReadSlot(slot);
	if (!previous.ok || !previous.state) return false;
	if (previous.breed == breed && previous.model == model) return true;
	if (WrG(GIdx(slot, kFBreed), breed) && WrG(GIdx(slot, kFModel), model))
	{
		const SlotInfo current = ReadSlot(slot);
		if (current.ok && current.breed == breed && current.model == model) return true;
	}
	const SlotInfo actual = ReadSlot(slot);
	if (actual.ok && actual.state == previous.state && actual.gender == previous.gender &&
		(actual.breed == previous.breed || actual.breed == breed) &&
		(actual.model == previous.model || actual.model == model))
	{
		if (actual.breed != previous.breed) WrG(GIdx(slot, kFBreed), previous.breed);
		if (actual.model != previous.model) WrG(GIdx(slot, kFModel), previous.model);
	}
	return false;
}

static uint32_t Joaat(const char *s)
{
	uint32_t h = 0;
	for (; *s; ++s)
	{
		char c = *s; if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
		h += (uint8_t)c; h += h << 10; h ^= h >> 6;
	}
	h += h << 3; h ^= h >> 11; h += h << 15;
	return h;
}

static constexpr struct { const char *name; int dollars; } kOnlineModels[] = {
	{ "A_C_HORSE_AMERICANSTANDARDBRED_LIGHTBUCKSKIN", 400 },
	{ "A_C_HORSE_APPALOOSA_BLACKSNOWFLAKE", 500 },
	{ "A_C_HORSE_ARABIAN_GREY", 1200 },
	{ "A_C_HORSE_BRETON_GRULLODUN", 550 },
	{ "A_C_HORSE_BRETON_MEALYDAPPLEBAY", 950 },
	{ "A_C_HORSE_BRETON_REDROAN", 150 },
	{ "A_C_HORSE_BRETON_SEALBROWN", 550 },
	{ "A_C_HORSE_BRETON_SORREL", 150 },
	{ "A_C_HORSE_BRETON_STEELGREY", 950 },
	{ "A_C_HORSE_CRIOLLO_BAYBRINDLE", 550 },
	{ "A_C_HORSE_CRIOLLO_BAYFRAMEOVERO", 950 },
	{ "A_C_HORSE_CRIOLLO_BLUEROANOVERO", 150 },
	{ "A_C_HORSE_CRIOLLO_DUN", 150 },
	{ "A_C_HORSE_CRIOLLO_MARBLESABINO", 950 },
	{ "A_C_HORSE_CRIOLLO_SORRELOVERO", 550 },
	{ "A_C_HORSE_GYPSYCOB_PALOMINOBLAGDON", 550 },
	{ "A_C_HORSE_GYPSYCOB_PIEBALD", 150 },
	{ "A_C_HORSE_GYPSYCOB_SKEWBALD", 550 },
	{ "A_C_HORSE_GYPSYCOB_SPLASHEDBAY", 950 },
	{ "A_C_HORSE_GYPSYCOB_SPLASHEDPIEBALD", 950 },
	{ "A_C_HORSE_GYPSYCOB_WHITEBLAGDON", 150 },
	{ "A_C_HORSE_HUNGARIANHALFBRED_LIVERCHESTNUT", 1 },
	{ "A_C_HORSE_KLADRUBER_BLACK", 150 },
	{ "A_C_HORSE_KLADRUBER_CREMELLO", 550 },
	{ "A_C_HORSE_KLADRUBER_DAPPLEROSEGREY", 950 },
	{ "A_C_HORSE_KLADRUBER_GREY", 550 },
	{ "A_C_HORSE_KLADRUBER_SILVER", 950 },
	{ "A_C_HORSE_KLADRUBER_WHITE", 150 },
	{ "A_C_HORSE_MISSOURIFOXTROTTER_BLACKTOVERO", 1125 },
	{ "A_C_HORSE_MISSOURIFOXTROTTER_BLUEROAN", 1125 },
	{ "A_C_HORSE_MISSOURIFOXTROTTER_BUCKSKINBRINDLE", 1125 },
	{ "A_C_HORSE_MISSOURIFOXTROTTER_DAPPLEGREY", 1125 },
	{ "A_C_HORSE_MISSOURIFOXTROTTER_SABLECHAMPAGNE", 1125 },
	{ "A_C_HORSE_MUSTANG_BLACKOVERO", 500 },
	{ "A_C_HORSE_MUSTANG_BUCKSKIN", 500 },
	{ "A_C_HORSE_MUSTANG_CHESTNUTTOVERO", 500 },
	{ "A_C_HORSE_MUSTANG_GOLDENDUN", 500 },
	{ "A_C_HORSE_MUSTANG_REDDUNOVERO", 500 },
	{ "A_C_HORSE_NORFOLKROADSTER_BLACK", 150 },
	{ "A_C_HORSE_NORFOLKROADSTER_DAPPLEDBUCKSKIN", 950 },
	{ "A_C_HORSE_NORFOLKROADSTER_PIEBALDROAN", 550 },
	{ "A_C_HORSE_NORFOLKROADSTER_ROSEGREY", 550 },
	{ "A_C_HORSE_NORFOLKROADSTER_SPECKLEDGREY", 150 },
	{ "A_C_HORSE_NORFOLKROADSTER_SPOTTEDTRICOLOR", 950 },
	{ "A_C_HORSE_THOROUGHBRED_BLACKCHESTNUT", 450 },
	{ "A_C_HORSE_TURKOMAN_BLACK", 1000 },
	{ "A_C_HORSE_TURKOMAN_CHESTNUT", 1000 },
	{ "A_C_HORSE_TURKOMAN_GREY", 1000 },
	{ "A_C_HORSE_TURKOMAN_PERLINO", 1000 },
};

enum { DONOR_1 = 0, DONOR_2, DONOR_3, DONOR_4, F_COUNT };
struct Donor { uint32_t breed, model, item; };
static const Donor kDonors[F_COUNT] = {
	{ 0xF1F348C6, 0x36AE742C, joaat_hash("HORSE_BREED_MURFREEBROOD_MANGE_01") },
	{ 0xFFE664AC, 0xC97A99C6, joaat_hash("HORSE_BREED_MURFREEBROOD_MANGE_02") },
	{ 0xC5B77047, 0xDC4D3F6B, joaat_hash("HORSE_BREED_MURFREEBROOD_MANGE_03") },
	{ 0xCC41EF1A, 0x400B3937, joaat_hash("HORSE_BREED_TENNESSEEWALKER_CHESTNUT") },
};

static uint32_t BreedOf(const char *model)
{
	string n(model);
	if (n.size() > 10 && (n.compare(0, 10, "A_C_HORSE_") == 0 || n.compare(0, 10, "a_c_horse_") == 0)) n = n.substr(10);
	n = "BREED_" + n;
	return Joaat(n.c_str());
}

struct OnlineModel { uint32_t hash; uint32_t breed; string name; int baseCents; };
static string BreedKey(const string &modelName)
{
	string n = modelName;
	if (n.size() > 10 && n.compare(0, 10, "A_C_HORSE_") == 0) n = n.substr(10);
	return "BREED_" + n + "_BREED";
}
static const OnlineModel *FindOnline(uint32_t model)
{
	static const auto models = [] {
		vector<OnlineModel> out;
		out.reserve(_countof(kOnlineModels));
		for (const auto &horse : kOnlineModels)
			out.push_back({ Joaat(horse.name), BreedOf(horse.name), horse.name, horse.dollars * 100 });
		return out;
	}();
	for (const auto &horse : models) if (horse.hash == model) return &horse;
	return nullptr;
}

struct MapEntry
{
	bool valid = false;
	uint32_t realBreed = 0, realModel = 0;
	int ownerSlot = -1;
	uint32_t gender = 0;
	string name;
	Ped ped = 0;
};
static MapEntry g_map[F_COUNT];

static int DonorOfPair(uint32_t breed, uint32_t model);
static Ped SlotPed(int slot);
static bool g_donorMode = false;

static string BreedSuffix(const string &modelName)
{
	string n = modelName;
	if (n.size() > 10 && n.compare(0, 10, "A_C_HORSE_") == 0) n = n.substr(10);
	size_t us = n.find('_');
	return us == string::npos ? n : n.substr(0, us);
}
static string TrimText(const char *text)
{
	string out;
	if (text)
	{
		char buf[128] = {};
		_snprintf_s(buf, sizeof(buf), _TRUNCATE, "%s", text);
		size_t b = 0, e = strlen(buf);
		while (b < e && (buf[b] == ' ' || buf[b] == '\t' || buf[b] == '\r' || buf[b] == '\n')) b++;
		while (e > b && (buf[e - 1] == ' ' || buf[e - 1] == '\t' || buf[e - 1] == '\r' || buf[e - 1] == '\n')) e--;
		out.assign(buf + b, e - b);
	}
	return out;
}
static string LocalizedBreedName(const string &suffix)
{
	const string label = "BREED_" + suffix;
	if (invoke<BOOL>(0x73C258C68D6F55B6ull, label.c_str()) == FALSE)
		return string();
	const char *text = invoke<const char *>(0xCFEDCCAD3C5BA90Dull, label.c_str());
	return TrimText(text);
}
static string DefaultHorseName()
{
	static string cached;
	static bool done = false;
	if (done) return cached;
	done = true;
	cached = TrimText(invoke<const char *>(0xCFEDCCAD3C5BA90Dull, "PLAYER_HORSE_NAME_DEFAULT"));
	return cached;
}
static string LocalizedGenderName(const string &genderKey)
{
	if (invoke<BOOL>(0x73C258C68D6F55B6ull, genderKey.c_str()) == FALSE)
		return string();
	const char *text = invoke<const char *>(0xCFEDCCAD3C5BA90Dull, genderKey.c_str());
	return TrimText(text);
}
static string ReadName(int slot)
{
	unsigned char buf[64] = {};
	for (int c = 0; c < 8; c++)
	{
		uint64_t v = 0;
		if (!RdG64(GIdx(slot, c), v)) return string();
		for (int b = 0; b < 8; b++) buf[c * 8 + b] = (unsigned char)((v >> (8 * b)) & 0xFF);
	}
	string s;
	for (int i = 0; i < 64 && buf[i]; i++) s += (char)buf[i];
	while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n')) s.pop_back();
	return s;
}
static bool SameName(const string &a, const string &b)
{
	if (a.size() != b.size()) return false;
	for (size_t i = 0; i < a.size(); i++)
		if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) return false;
	return true;
}
static bool WrG64(int idx, uint64_t v)
{
	UINT64 *p = getGlobalPtr(idx);
	if (!p) return false;
	__try { *(volatile uint64_t *)p = v; } __except (1) { return false; }
	return true;
}
static void WriteNameForce(int slot, const string &name)
{
	for (int c = 0; c < 8; c++) if (!WrG64(GIdx(slot, c), 0)) return;
	unsigned char buf[64] = {};
	size_t n = name.size() > 31 ? 31 : name.size();
	for (size_t i = 0; i < n; i++) buf[i] = (unsigned char)name[i];
	for (int c = 0; c < 8; c++)
	{
		uint64_t v = 0;
		for (int b = 7; b >= 0; b--) v = (v << 8) | buf[c * 8 + b];
		if (!WrG64(GIdx(slot, c), v)) return;
	}
}
static void RenameNewlyAcquired()
{
	if (g_autoRename <= 0) return;
	static SlotInfo prev[kSlots];
	static bool primed = false;
	if (!primed)
	{
		for (int i = 0; i < kSlots; i++) prev[i] = ReadSlot(i);
		primed = true;
		return;
	}
	for (int i = 0; i < kSlots; i++)
	{
		SlotInfo cur = ReadSlot(i);
		bool wasOcc = prev[i].ok && prev[i].state != 0;
		bool isOcc  = cur.ok && cur.state != 0;
		if (isOcc && !wasOcc)
		{
			string curName = ReadName(i);
			string defName = DefaultHorseName();
			bool named = !curName.empty() || (!defName.empty() && SameName(curName, defName));
			if (named) { prev[i] = cur; continue; }

			const OnlineModel *om = FindOnline(cur.model);
			if (!om) { int d = DonorOfPair(cur.breed, cur.model); if (d >= 0 && g_map[d].valid && g_map[d].ownerSlot == i) om = FindOnline(g_map[d].realModel); }
			if (om)
			{
				string nm = LocalizedBreedName(BreedSuffix(om->name));
				if (!nm.empty()) WriteNameForce(i, nm);
			}
		}
		prev[i] = cur;
	}
}

using HorseGuid = std::array<uint32_t, 4>;
struct StallHorse
{
	int donor = -1, ownerSlot = -1;
	uint32_t breed = 0, model = 0, gender = 0, context = 0;
	HorseGuid guid{}, character{};
	string name;
	char status = 'L';
};

using StallRecords = vector<StallHorse>;
static StallRecords g_stall;
static bool g_stallLoaded = false;
static uint64_t g_stallGeneration = 0;
static int g_liveHorse[F_COUNT] = { -1, -1, -1, -1 };
static constexpr int kHorseHistory = 40;
static DWORD g_horseRetrySince = 0;
static constexpr DWORD kStallBytes = 16384;
static constexpr DWORD kBrandOffset = 2 * kStallBytes;
static const string kBrandHeader = "[Dreamaker.Braithwaite.1]\r\n";

static HorseGuid ReadHorseGuid(int slot, SatchelTrimInventory &inventory)
{
	static const uint32_t ids[] = { Joaat("SLOTID_ACTIVE_HORSE"), uint32_t(-832337898),
		1271463052u, 1983140194u, 677262775u };
	if (slot < 0 || slot >= int(sizeof(ids) / sizeof(ids[0]))) return {};
	Satchel_ReadTrimInventory(inventory);
	if (!inventory.ready || ITEMS::_0x033EE4B89F3AC545(1, inventory.characterGuid, ids[slot]) != 1) return {};
	alignas(8) Any item[64] = {};
	item[18] = Joaat("SLOTID_NONE");
	if (!ITEMS::_0xBE012571B25F5ACA(1, inventory.characterGuid, ids[slot], 0, item) ||
		!ITEMS::_0xB881CA836CC4B6D4(item)) return {};
	return { uint32_t(item[0]), uint32_t(item[2]), uint32_t(item[4]), uint32_t(item[6]) };
}

static HorseGuid HorseCharacter(const SatchelTrimInventory &inventory)
{
	if (!inventory.ready) return {};
	const auto &g = inventory.characterGuid;
	return { uint32_t(g[0]), uint32_t(g[2]), uint32_t(g[4]), uint32_t(g[6]) };
}

static uint32_t StallCRC(const string &s)
{
	uint32_t crc = ~0u;
	for (unsigned char c : s)
	{
		crc ^= c;
		for (int bit = 0; bit < 8; ++bit)
			crc = (crc >> 1) ^ ((crc & 1) ? 0xEDB88320u : 0u);
	}
	return ~crc;
}

static string StallPath()
{
	const string path = GetIniPath();
	const size_t slash = path.find_last_of("\\/");
	return path.substr(0, slash == string::npos ? 0 : slash + 1) + "Dreamaker-Mod.dat";
}

static string HorseHex(uint32_t value)
{
	char buf[9];
	snprintf(buf, sizeof(buf), "%08X", value);
	return buf;
}

static string HorseNameToken(const string &name)
{
	string token = "@";
	for (unsigned char c : name)
	{
		if (c > 32 && c < 127 && c != '%') token += char(c);
		else token += "%" + HorseHex(c).substr(6);
	}
	return token;
}

static bool ParseHorseName(const string &token, string &name)
{
	if (token.empty() || token[0] != '@') return false;
	for (size_t i = 1; i < token.size(); ++i)
	{
		if (token[i] != '%') name += token[i];
		else
		{
			if (i + 2 >= token.size() || !isxdigit((unsigned char)token[i+1]) ||
				!isxdigit((unsigned char)token[i+2])) return false;
			name += char(strtoul(token.substr(i + 1, 2).c_str(), nullptr, 16));
			i += 2;
		}
	}
	return name.size() <= 64 && name.find('\0') == string::npos;
}

static string StallBlock(const StallRecords &records, uint64_t generation)
{
	string body = "Generation=" + to_string(generation) + "\r\n";
	body += "; P=pending R=restored L=legacy | donor slot breed model sex context | inventory GUID | character GUID | name | model\r\n";
	for (const auto &h : records)
	{
		const auto *model = FindOnline(h.model);
		if (!model) return {};
		body += string(1, h.status) + " " + to_string(h.donor) + " " + to_string(h.ownerSlot) +
			" " + HorseHex(h.breed) + " " + HorseHex(h.model) + " " + HorseHex(h.gender) + " " + HorseHex(h.context);
		for (auto word : h.guid) body += " " + HorseHex(word);
		for (auto word : h.character) body += " " + HorseHex(word);
		body += " " + HorseNameToken(h.name) + " " + model->name + "\r\n";
	}
	body += "[End]\r\n";
	const string first = "[Dreamaker.OnlineHorses.1]\r\nCRC32=";
	const size_t length = kStallBytes - first.size() - 10;
	if (body.size() > length) return {};
	if (body.size() + 2 <= length)
	{
		body.resize(length - 2, ' ');
		body += "\r\n";
	}
	else body.resize(length, ' ');
	return first + HorseHex(StallCRC(body)) + "\r\n" + body;
}

static bool ParseStallBlock(const string &block, uint64_t &generation, StallRecords &records)
{
	const string first = "[Dreamaker.OnlineHorses.1]\r\nCRC32=";
	if (block.size() != kStallBytes || block.compare(0, first.size(), first) != 0) return false;
	const string body = block.substr(first.size() + 10);
	if (block.substr(first.size(), 10) != HorseHex(StallCRC(body)) + "\r\n") return false;
	istringstream lines(body);
	string line;
	if (!getline(lines, line) || line.compare(0, 11, "Generation=") != 0) return false;
	istringstream gen(line.substr(11));
	if (!(gen >> generation) || !generation || !getline(lines, line)) return false;
	while (getline(lines, line))
	{
		if (line == "[End]\r") return StallBlock(records, generation) == block;
		StallHorse h;
		string token, label;
		istringstream row(line);
		if (!(row >> h.status >> h.donor >> h.ownerSlot >> hex >> h.breed >> h.model >> h.gender >> h.context) ||
			(h.status != 'L' && h.status != 'P' && h.status != 'R') ||
			h.donor < 0 || h.donor >= F_COUNT || h.ownerSlot < 0 || h.ownerSlot >= kSlots ||
			!h.breed || !FindOnline(h.model) || records.size() >= kHorseHistory) return false;
		for (auto &word : h.guid) if (!(row >> word)) return false;
		for (auto &word : h.character) if (!(row >> word)) return false;
		if (!(row >> token >> label) || !ParseHorseName(token, h.name)) return false;
		records.push_back(h);
	}
	return false;
}

struct StallFile
{
	HANDLE handle;
	StallFile(const string &path, DWORD access, DWORD creation) :
		handle(CreateFileA(path.c_str(), access, FILE_SHARE_READ, nullptr, creation, FILE_ATTRIBUTE_NORMAL, nullptr)) {}
	~StallFile() { if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle); }
	StallFile(const StallFile &) = delete;
	StallFile &operator=(const StallFile &) = delete;
	bool seek(DWORD pos) { return SetFilePointer(handle, pos, nullptr, FILE_BEGIN) == pos; }
	bool read(DWORD pos, DWORD count, string &out)
	{
		DWORD n = 0;
		out.resize(count);
		return seek(pos) && (!count || (ReadFile(handle, &out[0], count, &n, nullptr) && n == count));
	}
	bool write(DWORD pos, const string &data)
	{
		DWORD n = 0;
		string check;
		return seek(pos) && WriteFile(handle, data.data(), DWORD(data.size()), &n, nullptr) && n == data.size() &&
			FlushFileBuffers(handle) && read(pos, n, check) && check == data;
	}
};

static bool ReadStallFile(StallFile &file, StallRecords &records, uint64_t &generation)
{
	LARGE_INTEGER size{};
	if (!GetFileSizeEx(file.handle, &size)) return false;
	if (size.QuadPart > kBrandOffset)
	{
		string header;
		const DWORD n = DWORD((std::min)(size.QuadPart - kBrandOffset, LONGLONG(kBrandHeader.size())));
		if (!file.read(kBrandOffset, n, header) || kBrandHeader.compare(0, n, header) != 0) return false;
	}
	generation = 0;
	records.clear();
	if (!size.QuadPart) return true;
	for (int i = 0; i < 2; ++i)
	{
		if (size.QuadPart < (i + 1) * kStallBytes) break;
		string block;
		if (!file.read(i * kStallBytes, kStallBytes, block)) return false;
		StallRecords candidate;
		uint64_t gen = 0;
		if (ParseStallBlock(block, gen, candidate) && ((gen - 1) & 1) == uint64_t(i) && gen > generation)
		{
			generation = gen;
			records.swap(candidate);
		}
	}
	return generation != 0;
}

static bool SaveStallRecords(const StallRecords &records, bool mirror = false)
{
	if (records.size() > kHorseHistory) return false;
	StallFile file(StallPath(), GENERIC_READ | GENERIC_WRITE, OPEN_ALWAYS);
	uint64_t gen = 0;
	StallRecords current;
	if (!ReadStallFile(file, current, gen) || gen != g_stallGeneration || gen >= UINT64_MAX - 2) return false;
	const int copies = (!gen || mirror) ? 2 : 1;
	for (int i = 0; i < copies; ++i)
	{
		const string block = StallBlock(records, gen + 1);
		if (block.empty() || !file.write(DWORD(gen & 1) * kStallBytes, block))
		{
			if (!g_donorMode) g_stallLoaded = false;
			return false;
		}
		++gen;
	}
	g_stallGeneration = gen;
	g_stall = records;
	return true;
}

static bool ReadStallIni(const string &path, string &text)
{
	ifstream in(path, ios::binary);
	if (!in)
	{
		const DWORD attrs = GetFileAttributesA(path.c_str());
		return attrs == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND;
	}
	char buffer[4096];
	while (in.read(buffer, sizeof(buffer)) || in.gcount())
	{
		if (text.size() > 8 * 1024 * 1024) return false;
		text.append(buffer, static_cast<size_t>(in.gcount()));
	}
	return in.eof() && !in.bad() && text.compare(0, 2, "\xFF\xFE") != 0 &&
		text.compare(0, 2, "\xFE\xFF") != 0;
}

static string StallIniHeader(const string &line)
{
	if (line.empty() || line[0] != '[') return {};
	const size_t end = line.find(']');
	if (end == string::npos) return {};
	const string suffix = Trim(line.substr(end + 1));
	if (!suffix.empty() && suffix[0] != ';' && suffix[0] != '#') return {};
	return line.substr(0, end + 1);
}

static bool ReadStallRow(const string &line, StallHorse &h)
{
	istringstream row(line.substr(0, line.find_first_of(";#")));
	uint32_t db, dm;
	if (!(row >> h.donor >> hex >> h.breed >> h.model >> db >> dm >> dec >> h.ownerSlot)) return false;
	row >> ws;
	return row.eof() && h.donor >= 0 && h.donor < F_COUNT && h.breed &&
		h.ownerSlot >= 0 && h.ownerSlot < kSlots && DonorOfPair(db, dm) == h.donor && FindOnline(h.model);
}

static bool RemoveStallSection(const string &original, size_t first, size_t end)
{
	StallFile ini(GetIniPath(), GENERIC_READ | GENERIC_WRITE, OPEN_EXISTING);
	LARGE_INTEGER size{};
	string check;
	if (!GetFileSizeEx(ini.handle, &size) || uint64_t(size.QuadPart) != original.size() ||
		!ini.read(0, DWORD(original.size()), check) || check != original) return false;
	if (end == original.size())
		return ini.seek(DWORD(first)) && SetEndOfFile(ini.handle) && FlushFileBuffers(ini.handle);
	string blank(end - first, ' ');
	if (!blank.empty()) blank.back() = '\n';
	if (blank.size() >= 2 && original[end - 2] == '\r') blank[blank.size() - 2] = '\r';
	return ini.write(DWORD(first), blank);
}

static bool LoadOnlineHorseMap()
{
	if (g_stallLoaded) return true;
	StallRecords records;
	uint64_t gen = 0;
	{
		StallFile file(StallPath(), GENERIC_READ, OPEN_EXISTING);
		if (file.handle == INVALID_HANDLE_VALUE)
		{
			if (GetLastError() != ERROR_FILE_NOT_FOUND) return false;
		}
		else if (!ReadStallFile(file, records, gen)) return false;
	}
	string text;
	if (!ReadStallIni(GetIniPath(), text) || text.size() > MAXDWORD || text.find('\0') != string::npos) return false;
	size_t pos = text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;
	size_t first = string::npos, end = text.size();
	bool inside = false, seen[F_COUNT] = {};
	while (pos < text.size())
	{
		const size_t eol = text.find('\n', pos);
		const size_t next = eol == string::npos ? text.size() : eol + 1;
		const string line = Trim(text.substr(pos, next - pos));
		const string header = StallIniHeader(line);
		if (!header.empty())
		{
			if (inside) end = pos;
			inside = _stricmp(header.c_str(), "[Stall]") == 0;
			if (inside)
			{
				if (first != string::npos) return false;
				first = pos;
			}
		}
		else if (inside && !line.empty() && line[0] != ';' && line[0] != '#')
		{
			StallHorse h;
			if (!ReadStallRow(line, h) || seen[h.donor]) return false;
			seen[h.donor] = true;
			bool imported = false;
			for (const auto &old : records)
				if (old.donor == h.donor && old.ownerSlot == h.ownerSlot && old.model == h.model &&
					old.breed == h.breed) imported = true;
			if (!imported) records.push_back(h);
		}
		pos = next;
	}
	g_stallGeneration = gen;
	if (first != string::npos)
	{
		if (!SaveStallRecords(records, true)) return false;
		if (!RemoveStallSection(text, first, end)) return false;
	}
	else g_stall.swap(records);
	g_stallLoaded = true;
	return true;
}

static bool ReadOnlineSlots(SlotInfo (&slots)[kSlots])
{
	uint32_t count = 0;
	if (!RdG(kArrayHeader, count) || count != kSlots) return false;
	for (int i = 0; i < kSlots; ++i)
	{
		slots[i] = ReadSlot(i);
		if (!slots[i].ok || slots[i].state > 2) return false;
	}
	return true;
}

static void PreserveOnlineHorseNickname(int slot, const OnlineModel &om)
{
	string current = ReadName(slot);
	if (!current.empty()) return;
	string correctName = LocalizedBreedName(BreedSuffix(om.name));
	if (!correctName.empty()) WriteNameForce(slot, correctName);
}

struct HorseView
{
	HorseGuid guid{}, character{};
	string name;
	uint32_t context = 0;
	Ped ped = 0;
	bool duplicate = false;
};

using HorseViews = std::array<HorseView, kSlots>;
static bool g_horseGap[F_COUNT] = {};

static int HorseDonor(uint32_t model)
{
	for (int d = 0; d < F_COUNT; ++d) if (model == kDonors[d].model) return d;
	return -1;
}

static HorseViews InspectHorses(const SlotInfo (&slots)[kSlots])
{
	HorseViews views{};
	SatchelTrimInventory inventory;
	uint32_t key[kSlots] = {};
	for (int i = 0; i < kSlots; ++i)
	{
		if (!slots[i].state) continue;
		auto &v = views[i];
		v.name = ReadName(i);
		v.ped = SlotPed(i);
		v.guid = ReadHorseGuid(i, inventory);
		if (v.guid != HorseGuid{})
		{
			string id;
			for (auto w : v.guid) id += HorseHex(w);
			key[i] = StallCRC(id);
		}
		else if (!FindOnline(slots[i].model) && HorseDonor(slots[i].model) < 0 && !v.name.empty())
			key[i] = StallCRC(HorseHex(slots[i].model) + HorseHex(slots[i].gender) + v.name);
	}
	for (int i = 0; i < kSlots; ++i)
	{
		if (!slots[i].state) continue;
		auto &v = views[i];
		v.character = HorseCharacter(inventory);
		for (int j = 0; j < kSlots; ++j)
		{
			if (j == i || !slots[j].state) continue;
			v.context += key[j];
			if (v.guid != HorseGuid{} && v.guid == views[j].guid) v.duplicate = true;
		}
	}
	return views;
}

static bool SameHorseSlot(const SlotInfo &a, const SlotInfo &b)
{
	return a.ok && b.ok && a.state == b.state && a.gender == b.gender && a.model == b.model && a.breed == b.breed;
}

struct HorseChange
{
	int slot;
	SlotInfo before;
	uint32_t breed, model;
	HorseGuid guid;
	string name;
};

static bool HorseStillThere(const HorseChange &change, const SlotInfo &now)
{
	if (!now.ok || now.state != change.before.state || now.gender != change.before.gender ||
		ReadName(change.slot) != change.name) return false;
	if (change.guid == HorseGuid{}) return true;
	SatchelTrimInventory inventory;
	return ReadHorseGuid(change.slot, inventory) == change.guid;
}

static bool ChangeHorseBatch(const vector<HorseChange> &changes)
{
	if (changes.empty()) return true;
	uint32_t count = 0;
	if (!RdG(kArrayHeader, count) || count != kSlots) return false;
	size_t done = 0;
	for (; done < changes.size(); ++done)
	{
		const auto &c = changes[done];
		const auto now = ReadSlot(c.slot);
		if (!SameHorseSlot(now, c.before) || !HorseStillThere(c, now) ||
			!WritePair(c.slot, c.breed, c.model)) break;
	}
	bool valid = done == changes.size();
	if (valid)
	{
		for (const auto &c : changes)
		{
			const auto now = ReadSlot(c.slot);
			if (!now.ok || now.breed != c.breed || now.model != c.model || !HorseStillThere(c, now))
			{
				valid = false;
				break;
			}
		}
	}
	if (valid) return true;
	while (done)
	{
		const auto &c = changes[--done];
		const auto now = ReadSlot(c.slot);
		if (now.breed == c.breed && now.model == c.model && HorseStillThere(c, now))
			WritePair(c.slot, c.before.breed, c.before.model);
	}
	return false;
}

static void TrackHorse(int d, int slot, const StallHorse &h, const HorseView &v)
{
	auto &entry = g_map[d];
	entry.valid = true;
	entry.realBreed = h.breed;
	entry.realModel = h.model;
	entry.ownerSlot = slot;
	entry.gender = h.gender;
	entry.name = v.name;
	entry.ped = v.ped;
}

static bool HasRealPed(const HorseView &v, uint32_t model)
{
	return v.ped && ENTITY::DOES_ENTITY_EXIST(v.ped) && !ENTITY::IS_ENTITY_DEAD(v.ped) &&
		(uint32_t)ENTITY::GET_ENTITY_MODEL(v.ped) == model;
}

static int MatchHorse(int d, int slot, const SlotInfo &s, const HorseView &v)
{
	int match = -1, best = 0;
	for (int n = 0; n < int(g_stall.size()); ++n)
	{
		const auto &h = g_stall[n];
		if (h.donor != d || (s.breed && s.breed != kDonors[d].breed && s.breed != h.breed)) continue;
		if (g_liveHorse[d] >= 0 && g_liveHorse[d] != n) continue;
		const bool live = g_liveHorse[d] == n && !g_horseGap[d];
		const bool sameSlot = slot == h.ownerSlot;
		const bool named = !h.name.empty() && SameName(h.name, v.name);
		const bool context = h.context && h.context == v.context;
		const bool samePed = live && v.ped && v.ped == g_map[d].ped && ENTITY::DOES_ENTITY_EXIST(v.ped) &&
			!ENTITY::IS_ENTITY_DEAD(v.ped);
		int score = 0;
		if (h.status == 'L')
		{
			if (sameSlot && s.breed == kDonors[d].breed && HasRealPed(v, h.model)) score = 1;
		}
		else
		{
			if (h.gender != s.gender || (v.character != HorseGuid{} && h.character != HorseGuid{} &&
				h.character != v.character)) continue;
			if (h.guid != HorseGuid{} && v.guid != HorseGuid{} && h.guid != v.guid) continue;
			const bool id = !v.duplicate && h.guid != HorseGuid{} && h.guid == v.guid;
			if (g_horseGap[d] && !id) continue;
			if (live && h.guid != HorseGuid{} && !id && slot < 5 && !samePed) continue;
			if (live && (id || samePed || named || (sameSlot && h.guid == HorseGuid{}))) score = 10;
			else if (id && (named || context || (h.status == 'P' && sameSlot && h.name == v.name)))
				score = 4 + int(context) + int(named);
			else if (h.status == 'P' && h.guid == HorseGuid{} && named && context && !v.duplicate)
				score = 2;
			else if (h.status == 'P' && sameSlot && named && HasRealPed(v, h.model)) score = 3;
		}
		if (score > best) { best = score; match = n; }
		else if (score && score == best && match >= 0 &&
			(g_stall[match].model != h.model || g_stall[match].breed != h.breed)) match = -2;
	}
	return match;
}

static int DonorHolder(int d, const SlotInfo (&slots)[kSlots])
{
	int result = -1;
	for (int i = 0; i < kSlots; ++i)
	{
		if (!slots[i].state || slots[i].model != kDonors[d].model) continue;
		if (result >= 0) return -2;
		result = i;
	}
	return result;
}

static void MapOnlineDonors(const SlotInfo (&slots)[kSlots])
{
	if (!LoadOnlineHorseMap()) return;
	const auto views = InspectHorses(slots);
	StallRecords updated = g_stall;
	bool dirty = false;
	for (int d = 0; d < F_COUNT; ++d)
	{
		const int i = DonorHolder(d, slots);
		const int active = g_liveHorse[d];
		if (i < 0)
		{
			if (active >= 0) g_horseGap[d] = true;
			g_map[d] = MapEntry{};
			continue;
		}
		const int n = MatchHorse(d, i, slots[i], views[i]);
		if (n < 0)
		{
			if (active >= 0 && active < int(g_stall.size()) && !g_horseGap[d] &&
				(views[i].guid == HorseGuid{} || g_stall[active].guid == HorseGuid{} ||
					views[i].guid == g_stall[active].guid || SameName(views[i].name, g_stall[active].name)) &&
				slots[i].gender == g_stall[active].gender && slots[i].breed == kDonors[d].breed)
				g_map[d].ownerSlot = i;
			else g_map[d] = MapEntry{};
			continue;
		}
		auto &h = updated[n];
		TrackHorse(d, i, h, views[i]);
		if (active != n) continue;
		if (h.guid == HorseGuid{} && views[i].guid != HorseGuid{} && !views[i].duplicate &&
			!h.name.empty() && SameName(h.name, views[i].name))
		{
			h.guid = views[i].guid;
			h.character = views[i].character;
			dirty = true;
		}
		g_horseGap[d] = false;
		if (h.ownerSlot != i || (!views[i].name.empty() && h.name != views[i].name))
		{
			h.ownerSlot = i;
			if (!views[i].name.empty()) h.name = views[i].name;
			h.context = views[i].context;
			dirty = true;
		}
	}
	if (dirty && !SaveStallRecords(updated)) g_stall.swap(updated);
}

static bool ConvertOnlineSlots()
{
	SlotInfo slots[kSlots];
	if (!ReadOnlineSlots(slots) || !LoadOnlineHorseMap()) return false;
	bool taken[F_COUNT] = {};
	int required = 0;
	for (const auto &s : slots)
	{
		if (!s.state) continue;
		const int d = HorseDonor(s.model);
		if (d >= 0) taken[d] = true;
		if (FindOnline(s.model)) ++required;
	}
	if (!required)
	{
		MapOnlineDonors(slots);
		return true;
	}
	for (bool occupied : taken) if (!occupied) --required;
	if (required > 0) return false;
	const auto views = InspectHorses(slots);
	StallRecords records = g_stall;
	vector<HorseChange> changes;
	int planned[F_COUNT] = { -1, -1, -1, -1 };
	for (int i = 0; i < kSlots; ++i)
	{
		const auto &s = slots[i];
		const auto *online = s.state ? FindOnline(s.model) : nullptr;
		if (!online) continue;
		const auto &v = views[i];
		StallHorse h;
		h.ownerSlot = i;
		h.model = s.model;
		h.breed = s.breed ? s.breed : online->breed;
		for (const auto &donor : kDonors) if (h.breed == donor.breed) h.breed = online->breed;
		h.gender = s.gender;
		h.name = v.name;
		if (h.name.empty()) h.name = LocalizedBreedName(BreedSuffix(online->name)).substr(0, 31);
		h.guid = v.duplicate ? HorseGuid{} : v.guid;
		h.character = v.character;
		h.context = v.context;
		h.status = 'P';
		int best = -1;
		for (int d = 0; d < F_COUNT; ++d)
		{
			if (taken[d]) continue;
			int priority = 0;
			for (const auto &old : records)
			{
				if (old.donor != d || old.model != h.model || old.breed != h.breed) continue;
				int score = (h.guid != HorseGuid{} && old.guid == h.guid) ? 3 : (old.ownerSlot == i ? 2 : 1);
				if (score > priority) priority = score;
			}
			if (priority > best) { h.donor = d; best = priority; }
		}
		const int d = h.donor;
		if (d < 0) return false;
		taken[d] = true;
		for (int n = 0; n < int(records.size()); ++n)
		{
			const auto &old = records[n];
			if (old.donor != d || old.model != h.model || old.breed != h.breed) continue;
			if ((h.guid != HorseGuid{} && old.guid == h.guid && old.character == h.character) ||
				(old.status == 'R' && old.guid == HorseGuid{} && old.ownerSlot == i))
			{
				planned[d] = n;
				break;
			}
		}
		if (planned[d] < 0 && records.size() == kHorseHistory)
		{
			for (int n = 0; n < int(records.size()); ++n)
				if (records[n].status == 'R') { planned[d] = n; break; }
			if (planned[d] < 0) return false;
		}
		if (planned[d] < 0)
		{
			planned[d] = int(records.size());
			records.push_back(h);
		}
		else records[planned[d]] = h;
		changes.push_back({i, s, kDonors[d].breed, kDonors[d].model, h.guid, v.name});
	}
	const auto previous = g_stall;
	if (!SaveStallRecords(records, true)) return false;
	SlotInfo check[kSlots]{};
	bool ready = ReadOnlineSlots(check);
	for (int i = 0; ready && i < kSlots; ++i) ready = SameHorseSlot(slots[i], check[i]);
	if (!ready || !ChangeHorseBatch(changes))
	{
		bool unchanged = ReadOnlineSlots(check);
		for (const auto &c : changes)
			if (unchanged && !SameHorseSlot(c.before, check[c.slot])) unchanged = false;
		if (unchanged) SaveStallRecords(previous);
		else
		{
			for (int d = 0; d < F_COUNT; ++d)
			{
				const int n = planned[d];
				if (n < 0) continue;
				const int i = records[n].ownerSlot;
				if (!check[i].ok || !check[i].state || check[i].model != kDonors[d].model) continue;
				g_liveHorse[d] = n;
				g_horseGap[d] = false;
				TrackHorse(d, i, records[n], views[i]);
			}
		}
		return false;
	}
	for (int d = 0; d < F_COUNT; ++d)
	{
		g_liveHorse[d] = planned[d];
		g_horseGap[d] = false;
		g_map[d] = MapEntry{};
		if (planned[d] < 0) continue;
		const auto &h = g_stall[planned[d]];
		const int i = h.ownerSlot;
		TrackHorse(d, i, h, views[i]);
		PreserveOnlineHorseNickname(i, *FindOnline(h.model));
	}
	return true;
}

static bool ToReal()
{
	SlotInfo slots[kSlots];
	if (!ReadOnlineSlots(slots) || !LoadOnlineHorseMap()) return false;
	bool inspect = g_donorMode;
	for (int n : g_liveHorse) if (n >= 0) inspect = true;
	for (const auto &s : slots)
	{
		if (!s.state) continue;
		if (HorseDonor(s.model) >= 0 && !g_stall.empty()) inspect = true;
		if (!FindOnline(s.model)) continue;
		if (!s.breed) inspect = true;
		for (const auto &donor : kDonors) if (s.breed == donor.breed) inspect = true;
	}
	if (!inspect) return true;
	const auto views = InspectHorses(slots);
	vector<HorseChange> changes;
	StallRecords records = g_stall;
	bool dirty = false;
	int restored[F_COUNT] = { -1, -1, -1, -1 };
	DWORD waitForIdentity = 0;
	for (int d = 0; d < F_COUNT; ++d)
		if (g_liveHorse[d] >= 0 && DonorHolder(d, slots) < 0) waitForIdentity = 300;
	for (int i = 0; i < kSlots; ++i)
	{
		const auto &s = slots[i];
		if (!s.state) continue;
		const auto &v = views[i];
		const auto *online = FindOnline(s.model);
		if (online)
		{
			bool repair = !s.breed;
			for (const auto &donor : kDonors) if (s.breed == donor.breed) repair = true;
			if (repair && online->breed)
				changes.push_back({ i, s, online->breed, s.model, v.guid, v.name });
			continue;
		}
		const int d = HorseDonor(s.model);
		if (d < 0 || DonorHolder(d, slots) != i) continue;
		const int n = MatchHorse(d, i, s, v);
		if (n < 0)
		{
			if (g_liveHorse[d] >= 0) waitForIdentity = 1800;
			continue;
		}
		auto &h = records[n];
		changes.push_back({ i, s, h.breed, h.model, v.guid, v.name });
		h.ownerSlot = i;
		h.gender = s.gender;
		h.name = v.name;
		if (!v.duplicate && v.guid != HorseGuid{}) h.guid = v.guid;
		if (v.character != HorseGuid{}) h.character = v.character;
		h.context = v.context;
		h.status = 'R';
		dirty = true;
		restored[d] = n;
	}
	if (waitForIdentity && g_donorMode)
	{
		const DWORD now = GetTickCount();
		if (!g_horseRetrySince) g_horseRetrySince = now;
		if (now - g_horseRetrySince < waitForIdentity) return false;
	}
	g_horseRetrySince = 0;
	if (!ChangeHorseBatch(changes)) return false;
	for (int d = 0; d < F_COUNT; ++d)
	{
		const int n = restored[d];
		const int active = g_liveHorse[d];
		if (n >= 0)
		{
			const auto &h = records[n];
			TrackHorse(d, h.ownerSlot, h, views[h.ownerSlot]);
		}
		else if (active >= 0 && active < int(records.size()))
		{
			const int holder = DonorHolder(d, slots);
			const auto &saved = records[active];
			const bool replaced = holder >= 0 && saved.guid != HorseGuid{} && views[holder].guid != HorseGuid{} &&
				views[holder].guid != saved.guid && !views[holder].duplicate;
			if (holder == -1 || replaced || (g_horseGap[d] && saved.guid == HorseGuid{}))
			{
				records[active].status = 'X';
				dirty = true;
			}
			g_map[d] = MapEntry{};
		}
		g_liveHorse[d] = -1;
		g_horseGap[d] = false;
	}
	if (dirty)
	{
		const auto last = remove_if(records.begin(), records.end(), [](const StallHorse &h) { return h.status == 'X'; });
		const bool removed = last != records.end();
		records.erase(last, records.end());
		if (!SaveStallRecords(records, removed))
		{
			g_stall.swap(records);
			g_stallLoaded = false;
		}
	}
	return true;
}

static int DonorOfPair(uint32_t breed, uint32_t model)
{
	for (int d = 0; d < F_COUNT; d++) if (kDonors[d].breed == breed && kDonors[d].model == model) return d;
	return -1;
}

static void MapPrune(bool allow)
{
	if (!allow || g_donorMode) return;
	for (int d = 0; d < F_COUNT; ++d)
	{
		auto &entry = g_map[d];
		if (!entry.valid) continue;
		const int i = entry.ownerSlot;
		if (i < 0 || i >= kSlots) { entry = MapEntry{}; continue; }
		const auto s = ReadSlot(i);
		if (!s.ok || !s.state || s.gender != entry.gender || s.model != entry.realModel ||
			s.breed != entry.realBreed || (!entry.name.empty() && !SameName(entry.name, ReadName(i))))
			entry = MapEntry{};
	}
}

static bool IsRetiredHorse(int d, int slot, Ped ped)
{
	if (d < 0 || d >= F_COUNT || !ped || !g_map[d].valid || g_map[d].ownerSlot != slot ||
		SlotPed(slot) != ped) return false;
	const auto &entry = g_map[d];
	if (entry.ped && entry.ped != ped) return false;
	for (int i = 0; i < kSlots; ++i)
	{
		const auto s = ReadSlot(i);
		if (!s.ok || s.state > 2 || (s.state && s.model == kDonors[d].model)) return false;
		if (i == slot && (!s.state || s.model != entry.realModel || s.breed != entry.realBreed ||
			s.gender != entry.gender || (!entry.name.empty() && !SameName(entry.name, ReadName(i))))) return false;
		if (i != slot && SlotPed(i) == ped) return false;
	}
	return true;
}

static void RetireDonorActiveHorseImpl()
{
	static DWORD nextCheck = 0;
	static int attempts = 0;
	DWORD now = GetTickCount();
	if (now < nextCheck) return;
	nextCheck = now + 500;
	if (g_donorMode) return;

	SlotInfo s0 = ReadSlot(0);
	if (!s0.ok || s0.state == 0) return;
	const OnlineModel *om = FindOnline(s0.model);
	if (!om) return;

	Player pl = PLAYER::PLAYER_ID();
	Ped me = PLAYER::PLAYER_PED_ID();
	Ped horse = invoke<Ped>(0xB48050D326E9A2F3ull, pl);
	if (!horse || !ENTITY::DOES_ENTITY_EXIST(horse) || ENTITY::IS_ENTITY_DEAD(horse)) { attempts = 0; return; }

	const int d = HorseDonor(ENTITY::GET_ENTITY_MODEL(horse));
	if (!IsRetiredHorse(d, 0, horse)) { attempts = 0; return; }

	if (PED::IS_PED_ON_MOUNT(me) && PED::GET_MOUNT(me) == horse)
	{
		return;
	}
	if (attempts >= 6) return;
	attempts++;
	ENTITY::SET_ENTITY_AS_MISSION_ENTITY(horse, TRUE, TRUE);
	PED::DELETE_PED(&horse);
}
static void RetireDonorActiveHorse()
{
	__try { RetireDonorActiveHorseImpl(); }
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
	}
}


static void RetireMappedDonorPedsImpl()
{
	static DWORD nextCheck = 0;
	DWORD now = GetTickCount();
	if (now < nextCheck || g_donorMode) return;
	nextCheck = now + 250;

	Ped player = PLAYER::PLAYER_PED_ID();
	for (int slot = 0; slot < kSlots; slot++)
	{
		SlotInfo si = ReadSlot(slot);
		if (!si.ok || si.state == 0) continue;
		const OnlineModel *om = FindOnline(si.model);
		if (!om) continue;
		Ped ped = SlotPed(slot);
		if (!ped || !ENTITY::DOES_ENTITY_EXIST(ped) || ENTITY::IS_ENTITY_DEAD(ped)) continue;
		const int donor = HorseDonor(ENTITY::GET_ENTITY_MODEL(ped));
		if (donor < 0) continue;
		const auto &entry = g_map[donor];
		if (!entry.valid || entry.realModel != si.model) continue;
		if (entry.realBreed && si.breed && entry.realBreed != si.breed) continue;
		if (!IsRetiredHorse(donor, slot, ped)) continue;
		if (PED::IS_PED_ON_MOUNT(player) && PED::GET_MOUNT(player) == ped) continue;

		ENTITY::SET_ENTITY_AS_MISSION_ENTITY(ped, TRUE, TRUE);
		PED::DELETE_PED(&ped);
	}
}
static void RetireMappedDonorPeds()
{
	__try { RetireMappedDonorPedsImpl(); }
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
	}
}

static bool g_hud = true;
struct HudCoat { const char *model; const char *coat; };
static const HudCoat kCoats[] = {
	{ "A_C_HORSE_AMERICANSTANDARDBRED_LIGHTBUCKSKIN", "COAT_LIGHTBUCKSKIN" },
	{ "A_C_HORSE_APPALOOSA_BLACKSNOWFLAKE", "COAT_BLACKSNO" },
	{ "A_C_HORSE_ARABIAN_GREY", "COAT_GREY" },
	{ "A_C_HORSE_BRETON_GRULLODUN", "COAT_GRULDUN" },
	{ "A_C_HORSE_BRETON_MEALYDAPPLEBAY", "COAT_MEALYDAPBAY" },
	{ "A_C_HORSE_BRETON_REDROAN", "COAT_REDR" },
	{ "A_C_HORSE_BRETON_SEALBROWN", "COAT_SEALBR" },
	{ "A_C_HORSE_BRETON_SORREL", "COAT_SORREL" },
	{ "A_C_HORSE_BRETON_STEELGREY", "COAT_STEELGREY" },
	{ "A_C_HORSE_CRIOLLO_BAYBRINDLE", "COAT_BAYBRINDLE" },
	{ "A_C_HORSE_CRIOLLO_BAYFRAMEOVERO", "COAT_BAYFRAMEOVERO" },
	{ "A_C_HORSE_CRIOLLO_BLUEROANOVERO", "COAT_BLUEROANOVERO" },
	{ "A_C_HORSE_CRIOLLO_DUN", "COAT_DUN" },
	{ "A_C_HORSE_CRIOLLO_MARBLESABINO", "COAT_MARBLESABINO" },
	{ "A_C_HORSE_CRIOLLO_SORRELOVERO", "COAT_SORRELOVERO" },
	{ "A_C_HORSE_GYPSYCOB_PALOMINOBLAGDON", "COAT_PALBLAGDON" },
	{ "A_C_HORSE_GYPSYCOB_PIEBALD", "COAT_PIE" },
	{ "A_C_HORSE_GYPSYCOB_SKEWBALD", "COAT_SKEWBALD" },
	{ "A_C_HORSE_GYPSYCOB_SPLASHEDBAY", "COAT_SPLASHBAY" },
	{ "A_C_HORSE_GYPSYCOB_SPLASHEDPIEBALD", "COAT_SPLASHPIE" },
	{ "A_C_HORSE_GYPSYCOB_WHITEBLAGDON", "COAT_WHITEBLAGDON" },
	{ "A_C_HORSE_HUNGARIANHALFBRED_LIVERCHESTNUT", "COAT_LIVERCH" },
	{ "A_C_HORSE_KLADRUBER_BLACK", "COAT_BLACK" },
	{ "A_C_HORSE_KLADRUBER_CREMELLO", "COAT_CREM" },
	{ "A_C_HORSE_KLADRUBER_DAPPLEROSEGREY", "COAT_DAPROSEGREY" },
	{ "A_C_HORSE_KLADRUBER_GREY", "COAT_GREY" },
	{ "A_C_HORSE_KLADRUBER_SILVER", "COAT_SILVER" },
	{ "A_C_HORSE_KLADRUBER_WHITE", "COAT_WHITE" },
	{ "A_C_HORSE_MISSOURIFOXTROTTER_BLACKTOVERO", "COAT_BLACKTOVERO" },
	{ "A_C_HORSE_MISSOURIFOXTROTTER_BLUEROAN", "COAT_BLUER" },
	{ "A_C_HORSE_MISSOURIFOXTROTTER_BUCKSKINBRINDLE", "COAT_BUCKSKINBRINDLE" },
	{ "A_C_HORSE_MISSOURIFOXTROTTER_DAPPLEGREY", "COAT_DAPGREY" },
	{ "A_C_HORSE_MISSOURIFOXTROTTER_SABLECHAMPAGNE", "COAT_SABLECHAMP" },
	{ "A_C_HORSE_MUSTANG_BLACKOVERO", "COAT_BLACKOVERO" },
	{ "A_C_HORSE_MUSTANG_BUCKSKIN", "COAT_BUCKSKIN" },
	{ "A_C_HORSE_MUSTANG_CHESTNUTTOVERO", "COAT_CHTOVERO" },
	{ "A_C_HORSE_MUSTANG_GOLDENDUN", "COAT_GOLDENDUN" },
	{ "A_C_HORSE_MUSTANG_REDDUNOVERO", "COAT_REDDUNOVERO" },
	{ "A_C_HORSE_NORFOLKROADSTER_BLACK", "COAT_BLACK" },
	{ "A_C_HORSE_NORFOLKROADSTER_DAPPLEDBUCKSKIN", "COAT_DAPBUCKSKIN" },
	{ "A_C_HORSE_NORFOLKROADSTER_PIEBALDROAN", "COAT_PIEROAN" },
	{ "A_C_HORSE_NORFOLKROADSTER_ROSEGREY", "COAT_ROSEGREY" },
	{ "A_C_HORSE_NORFOLKROADSTER_SPECKLEDGREY", "COAT_SPECKLEDGREY" },
	{ "A_C_HORSE_NORFOLKROADSTER_SPOTTEDTRICOLOR", "COAT_SPOTTEDTRICOLOR" },
	{ "A_C_HORSE_THOROUGHBRED_BLACKCHESTNUT", "COAT_BLACKCH" },
	{ "A_C_HORSE_TURKOMAN_BLACK", "COAT_BLACK" },
	{ "A_C_HORSE_TURKOMAN_CHESTNUT", "COAT_CH" },
	{ "A_C_HORSE_TURKOMAN_GREY", "COAT_GREY" },
	{ "A_C_HORSE_TURKOMAN_PERLINO", "COAT_PERLINO" },
};
static const char *CoatLabelFor(const string &modelName)
{
	for (size_t i = 0; i < sizeof(kCoats) / sizeof(kCoats[0]); i++) if (modelName == kCoats[i].model) return kCoats[i].coat;
	return nullptr;
}

struct HorseStat { const char *model; int health, stamina, speed, acc; const char *type; };
static const HorseStat kStats[] = {
	{ "A_C_HORSE_AMERICANSTANDARDBRED_LIGHTBUCKSKIN", 4, 4, 5, 4, "HORSE_CLASS_RACE" },
	{ "A_C_HORSE_APPALOOSA_BLACKSNOWFLAKE", 4, 5, 4, 4, "HORSE_CLASS_WORK" },
	{ "A_C_HORSE_ARABIAN_GREY", 5, 5, 6, 6, "HORSE_CLASS_SUPERIOR" },
	{ "A_C_HORSE_BRETON_GRULLODUN", 5, 6, 5, 3, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_BRETON_MEALYDAPPLEBAY", 6, 7, 6, 4, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_BRETON_REDROAN", 4, 5, 4, 2, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_BRETON_SEALBROWN", 5, 6, 5, 3, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_BRETON_SORREL", 4, 5, 4, 2, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_BRETON_STEELGREY", 6, 7, 6, 4, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_CRIOLLO_BAYBRINDLE", 4, 5, 6, 4, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_CRIOLLO_BAYFRAMEOVERO", 5, 6, 7, 5, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_CRIOLLO_BLUEROANOVERO", 3, 4, 5, 3, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_CRIOLLO_DUN", 3, 4, 5, 3, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_CRIOLLO_MARBLESABINO", 5, 6, 7, 5, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_CRIOLLO_SORRELOVERO", 4, 5, 6, 4, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_GYPSYCOB_PALOMINOBLAGDON", 7, 6, 3, 3, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_GYPSYCOB_PIEBALD", 6, 5, 2, 2, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_GYPSYCOB_SKEWBALD", 7, 6, 3, 3, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_GYPSYCOB_SPLASHEDBAY", 7, 7, 5, 4, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_GYPSYCOB_SPLASHEDPIEBALD", 7, 7, 5, 4, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_GYPSYCOB_WHITEBLAGDON", 6, 5, 2, 2, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_HUNGARIANHALFBRED_LIVERCHESTNUT", 7, 6, 4, 4, "HORSE_CLASS_WAR" },
	{ "A_C_HORSE_KLADRUBER_BLACK", 5, 5, 2, 3, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_KLADRUBER_CREMELLO", 6, 6, 3, 4, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_KLADRUBER_DAPPLEROSEGREY", 7, 7, 4, 5, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_KLADRUBER_GREY", 6, 6, 3, 4, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_KLADRUBER_SILVER", 7, 7, 4, 5, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_KLADRUBER_WHITE", 5, 5, 2, 3, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_MISSOURIFOXTROTTER_BLACKTOVERO", 5, 6, 7, 5, "HORSE_CLASS_RACEWORK" },
	{ "A_C_HORSE_MISSOURIFOXTROTTER_BLUEROAN", 5, 6, 7, 5, "HORSE_CLASS_RACEWORK" },
	{ "A_C_HORSE_MISSOURIFOXTROTTER_BUCKSKINBRINDLE", 5, 6, 7, 5, "HORSE_CLASS_RACEWORK" },
	{ "A_C_HORSE_MISSOURIFOXTROTTER_DAPPLEGREY", 5, 6, 7, 5, "HORSE_CLASS_RACEWORK" },
	{ "A_C_HORSE_MISSOURIFOXTROTTER_SABLECHAMPAGNE", 5, 6, 7, 5, "HORSE_CLASS_RACEWORK" },
	{ "A_C_HORSE_MUSTANG_BLACKOVERO", 7, 7, 6, 4, "HORSE_CLASS_WARWORK" },
	{ "A_C_HORSE_MUSTANG_BUCKSKIN", 7, 7, 6, 4, "HORSE_CLASS_WARWORK" },
	{ "A_C_HORSE_MUSTANG_CHESTNUTTOVERO", 7, 7, 6, 4, "HORSE_CLASS_WARWORK" },
	{ "A_C_HORSE_MUSTANG_GOLDENDUN", 7, 7, 6, 4, "HORSE_CLASS_WARWORK" },
	{ "A_C_HORSE_MUSTANG_REDDUNOVERO", 7, 7, 6, 4, "HORSE_CLASS_WARWORK" },
	{ "A_C_HORSE_NORFOLKROADSTER_BLACK", 2, 4, 5, 4, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_NORFOLKROADSTER_DAPPLEDBUCKSKIN", 4, 6, 7, 6, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_NORFOLKROADSTER_PIEBALDROAN", 3, 5, 6, 5, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_NORFOLKROADSTER_ROSEGREY", 3, 5, 6, 5, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_NORFOLKROADSTER_SPECKLEDGREY", 2, 4, 5, 4, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_NORFOLKROADSTER_SPOTTEDTRICOLOR", 4, 6, 7, 6, "HORSE_CLASS_MULTI" },
	{ "A_C_HORSE_THOROUGHBRED_BLACKCHESTNUT", 3, 3, 7, 5, "HORSE_CLASS_RACE" },
	{ "A_C_HORSE_TURKOMAN_BLACK", 7, 5, 6, 5, "HORSE_CLASS_RACEWAR" },
	{ "A_C_HORSE_TURKOMAN_CHESTNUT", 7, 5, 6, 5, "HORSE_CLASS_RACEWAR" },
	{ "A_C_HORSE_TURKOMAN_GREY", 7, 5, 6, 5, "HORSE_CLASS_RACEWAR" },
	{ "A_C_HORSE_TURKOMAN_PERLINO", 7, 5, 6, 5, "HORSE_CLASS_RACEWAR" },
};
static const HorseStat *StatsFor(const string &modelName)
{
	for (size_t i = 0; i < sizeof(kStats) / sizeof(kStats[0]); i++) if (modelName == kStats[i].model) return &kStats[i];
	return nullptr;
}
static const char *TypeLabelFor(const OnlineModel &om)
{
	const HorseStat *st = StatsFor(om.name);
	return st ? st->type : "HORSE_CLASS_MULTI";
}

static BOOL DbValid(Any e) { return e ? invoke<BOOL>(0x1E7130793AAAAB8Dull, e) : FALSE; }
static int DbReadInt(Any c, const char *key) { return invoke<int>(0xFFC566A4801F6B40ull, c, key); }
static uint32_t DbReadHash(Any c, const char *key) { return (uint32_t)invoke<Any>(0x9B535990B01B62DEull, c, key); }

static Any FindSceneContainer()
{
	static const char *paths[] = { "GenericShop.Scene", "GenericShop/Scene" };
	for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); i++)
	{
		Any c = invoke<Any>(0x0C827D175F1292F2ull, paths[i]);
		if (DbValid(c)) return c;
	}
	Any parent = invoke<Any>(0x0C827D175F1292F2ull, "GenericShop");
	BOOL pv = DbValid(parent);
	if (!pv) return 0;

	Any guess = 0;
	for (int idx = 0; idx < 16; idx++)
	{
		Any c = invoke<Any>(0x0C827D175F1292F3ull, (Hash)parent, idx);
		if (!DbValid(c)) continue;
		uint32_t t = DbReadHash(c, "HorseType"), b = DbReadHash(c, "HorseBreed"), co = DbReadHash(c, "HorseCoat");
		if (t || b || co) return c;
		if (idx == 2) guess = c;
	}
	return guess;
}

static Ped SlotPed(int slot)
{
	if (slot < 0 || slot >= kSlots) return 0;
	uint32_t count = 0;
	uint32_t ped = 0;
	if (!RdG(kHorsePedArray, count) || count != kSlots ||
		!RdG(kHorsePedArray + 1 + slot * kHorsePedStride, ped) || ped > 0x7FFFFFFFu) return 0;
	return (Ped)ped;
}

static bool ShopMountRegistered(const ShopHorse &horse)
{
	for (int i = 0; i < kSlots; ++i)
		if (SlotPed(i) == horse.ped) return true;
	static const bool supported = NoAutosaveAlert::Supported(GetModuleHandleW(nullptr));
	if (!supported || NETWORK::NETWORK_IS_SESSION_ACTIVE() || NETWORK::NETWORK_IS_GAME_IN_PROGRESS()) return false;
	constexpr int candidate = kHorsePedArray + 404;
	uint32_t count = 0, ped = 0, ready = 0, started = 0;
	if (!RdG(kHorsePedArray, count) || count != kSlots || !RdG(candidate, ped) || ped != uint32_t(horse.ped) ||
		!RdG(candidate + 5, ready) || ready || !RdG(candidate + 6, started) || !started) return false;
	const uint32_t now = GAMEPLAY::GET_GAME_TIMER();
	if (now - started < 2000u && now > 2000u) WrG(candidate + 6, now - 2000u);
	WrG(candidate + 5, 1);
	return false;
}

static string TrimNickname(const string &s)
{
	size_t b = s.find_first_not_of(" \t\r\n");
	if (b == string::npos) return string();
	size_t e = s.find_last_not_of(" \t\r\n");
	return s.substr(b, e - b + 1);
}
static Ped g_saddleHorse = 0;
static vector<Ped> g_ownedHorsePeds;
static void NoteOwnedHorse(Ped ped)
{
	if (ped == 0) return;
	bool tracked = false;
	for (size_t i = 0; i < g_ownedHorsePeds.size();)
	{
		Ped owned = g_ownedHorsePeds[i];
		if (!ENTITY::DOES_ENTITY_EXIST(owned) || ENTITY::IS_ENTITY_DEAD(owned))
			g_ownedHorsePeds.erase(g_ownedHorsePeds.begin() + i);
		else
		{
			if (owned == ped) tracked = true;
			i++;
		}
	}
	if (!tracked && ENTITY::DOES_ENTITY_EXIST(ped)) g_ownedHorsePeds.push_back(ped);
}

struct CoatTag
{
	DWORD drawable, albedo, normal, material, palette;
	int tint0, tint1, tint2;
};

enum class CoatStyle { Pale, Black, White, Red };
static constexpr char kRedEyeTexture[] = "p_c_horse_01_teef_000_c0_002_ab";
static constexpr DWORD kRedHorseEyes = joaat_hash(kRedEyeTexture);

struct CoatSet
{
	DWORD model, iris;
	CoatStyle style;
	float lean, scaleFactor;

	bool Matches(const CoatSet &other) const
	{
		return model == other.model && iris == other.iris && style == other.style &&
			lean == other.lean && scaleFactor == other.scaleFactor;
	}
};

struct ApocalypseHorseEntry
{
	ApocalypseLook look;
	vector<CoatSet> models;
	vector<string> requiredNames;

	const CoatSet *FindModel(DWORD hash) const
	{
		for (const auto &set : models)
			if (set.model == hash) return &set;
		return nullptr;
	}
};

static vector<ApocalypseHorseEntry> g_apocalypseHorses;

static constexpr struct { DWORD model; float size; } kHorseSizes[] = {
	{0xC132BAD0, 0.89060000f}, {0x05C70C99, 0.90470000f}, {0x4955CBE3, 0.90470000f}, {0x790B9F4B, 0.90470000f}, {0xC0A1CE3D, 0.90470000f},
	{0xC21AB789, 0.90470000f}, {0x05052866, 0.91875000f}, {0x5933FD24, 0.91875000f}, {0x5DFCD1F9, 0.91875000f}, {0x88D6A59E, 0.91875000f},
	{0xA52D4FC0, 0.91875000f}, {0xAD14C46D, 0.91875000f}, {0xC8DA3400, 0.91875000f}, {0xE7F3880C, 0.91875000f}, {0x6ADB82FE, 0.93281000f},
	{0x8AF8EE20, 0.93281000f}, {0x9BE270D3, 0.93281000f}, {0xAF2695EE, 0.93281000f}, {0xB998E803, 0.93281000f}, {0xE52CB9B2, 0.93281000f},
	{0x029CBA4A, 0.93750000f}, {0x0471D5D2, 0.93750000f}, {0x1C8CC068, 0.93750000f}, {0x44D40E4A, 0.93750000f}, {0x62121AEC, 0.93750000f},
	{0x707C8EBE, 0.93750000f}, {0x7E4DF66E, 0.93750000f}, {0xB9A41AA7, 0.93750000f}, {0x1E367ED2, 0.94375000f}, {0x2DACB4A3, 0.94375000f},
	{0x43DB06BB, 0.94375000f}, {0x6CCCC38E, 0.94375000f}, {0x7FF9E2AE, 0.94375000f}, {0x99770A35, 0.94375000f}, {0x0660E640, 0.94687490f},
	{0x6B54E5D1, 0.94687490f}, {0x7FE4BEC5, 0.94687490f}, {0xA762AEDD, 0.94687490f}, {0xB4CA3CB2, 0.94687490f}, {0xC97A99C6, 0.94687490f},
	{0xF31B7859, 0.96090000f}, {0x2405C422, 0.97500000f}, {0x36AE742C, 0.97500000f}, {0x3A5BC787, 0.97500000f}, {0x7EF6A7DC, 0.97500000f},
	{0xA353367A, 0.97500000f}, {0xBC030D85, 0.97500000f}, {0xC2A67972, 0.97500000f}, {0xC2B8CE6B, 0.97500000f}, {0xDF55F5E6, 0.97500000f},
	{0xE71EBBF9, 0.97810000f}, {0x1A9FA880, 0.97812500f}, {0x30331B80, 0.97812500f}, {0x3E85EE41, 0.97812500f}, {0x3FE5B95B, 0.97812500f},
	{0x400B3937, 0.97812500f}, {0x41D65902, 0.97812500f}, {0x43F0DC62, 0.97812500f}, {0x57FA17A0, 0.97812500f}, {0x9C978CB3, 0.97812500f},
	{0xA8EE5C74, 0.97812500f}, {0xBBE15017, 0.97812500f}, {0xD4A3E715, 0.97812500f}, {0xDC4D3F6B, 0.97812500f}, {0xE8BEFB8D, 0.97812500f},
	{0xFAE16B63, 0.97812500f}, {0x1417E305, 0.98125000f}, {0x5C0D2B7A, 0.98125000f}, {0x999E5DCF, 0.98125000f}, {0xAA19E1E1, 0.98125000f},
	{0xD74136AD, 0.98125000f}, {0xDB18CA2B, 0.98125000f}, {0x1E31107B, 0.98900000f}, {0x52AC7C75, 0.98900000f}, {0x5F5BC124, 0.98900000f},
	{0x797EDE19, 0.98900000f}, {0xB0004639, 0.98900000f}, {0xBB31267C, 0.98900000f}, {0xC7DE4819, 0.98900000f}, {0xE6EE2A0B, 0.98900000f},
	{0x2A100154, 1.00310000f}, {0x2C80A080, 1.00310000f}, {0xE57FC660, 1.00310000f}, {0x3C0E4E87, 1.01700000f}, {0x3D5A780F, 1.01700000f},
	{0x501BFB75, 1.01700000f}, {0x651B47C7, 1.01700000f}, {0x68F5058D, 1.01700000f}, {0x78B24176, 1.01700000f}, {0xA5A0532E, 1.01700000f},
	{0xAB13C4C9, 1.01700000f}, {0xB49928F8, 1.01700000f}, {0xF1430568, 1.01700000f}, {0xF30EC4B4, 1.01700000f}, {0xF6ACED8C, 1.01700000f},
	{0x1165B6EB, 1.01875000f}, {0x9B099788, 1.01875000f}, {0xA0A6C640, 1.01875000f}, {0x0348B323, 1.03125000f}, {0x703EBD85, 1.03125000f},
	{0x9997DF40, 1.03125000f}, {0xB57D0193, 1.03125000f}, {0xE4AD6760, 1.03125000f}, {0xED07737A, 1.03125000f}, {0x8FDFD716, 1.03750000f},
	{0x91F36592, 1.03750000f}, {0x9FA968B5, 1.03750000f}, {0xC7103AB0, 1.03750000f}, {0xD96F40C6, 1.03750000f}, {0xF867D7E4, 1.03750000f},
	{0x29AD5E2F, 1.04500000f}, {0x2A0483C6, 1.04500000f}, {0x4394FBA4, 1.04500000f}, {0x5A4153F2, 1.04500000f}, {0x6572D46D, 1.04500000f},
	{0x88828382, 1.04500000f}, {0xA06225BC, 1.04500000f}, {0xBF5D6994, 1.04500000f}, {0xD977CC20, 1.04500000f}, {0xDDAE9AEA, 1.04500000f},
	{0x8739A629, 1.05930000f}, {0x970E1781, 1.05930000f}, {0xA3C3F4C6, 1.05930000f}, {0xDA23037A, 1.05930000f}, {0x20C6D093, 1.07340000f},
	{0x28F9976A, 1.07340000f}, {0x33598622, 1.07340000f}, {0x5EF3CBDA, 1.07340000f}, {0x35A71C98, 1.08125000f}, {0x6EF6C345, 1.08125000f},
	{0x7E67718B, 1.08125000f}, {0x8504B2AA, 1.08125000f}, {0x8D4BE5DE, 1.08125000f}, {0xE0A34BD3, 1.08125000f}, {0x65A30467, 1.08750000f},
	{0x8EF089E3, 1.08750000f}, {0x9E19AA66, 1.08750000f}, {0xCF246898, 1.08750000f}, {0xFB55A30A, 1.08750000f}, {0x37DD4055, 1.10150000f},
	{0xDD04A33F, 1.10150000f}, {0x0225752B, 1.14370000f}, {0x2FD9844A, 1.14370000f}, {0x3F8A66B8, 1.14370000f},
};


static bool HasCoatTexture(const string &iniPath, const string &name)
{
	const string dir = iniPath.substr(0, iniPath.find_last_of("\\/") + 1) + "lml\\Dreamaker-Mod\\";
	wchar_t root[MAX_PATH];
	if (!MultiByteToWideChar(CP_ACP, 0, dir.c_str(), -1, root, MAX_PATH)) return false;
	const wstring guid(name.begin(), name.end()), hd = guid + L"+hi";
	vector<wstring> assets;
	bool lowFound = false, highFound = false;
	const HMODULE xml = LoadLibraryExW(L"xmllite.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
	const HMODULE shell = LoadLibraryExW(L"shlwapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
	using OpenStream = HRESULT (WINAPI *)(LPCWSTR, DWORD, IStream **);
	const auto open = shell ? reinterpret_cast<OpenStream>(GetProcAddress(shell, "SHCreateStreamOnFileW")) : nullptr;
	const auto create = xml ? reinterpret_cast<decltype(&CreateXmlReader)>(GetProcAddress(xml, "CreateXmlReader")) : nullptr;

	auto read = [&](const wstring &file, bool manifest) {
		IStream *stream = nullptr;
		IXmlReader *reader = nullptr;
		if (!open || !create || FAILED(open(file.c_str(), STGM_READ | STGM_SHARE_DENY_NONE, &stream))) return false;
		const HRESULT made = create(__uuidof(IXmlReader), reinterpret_cast<void **>(&reader), nullptr);
		if (FAILED(made)) { stream->Release(); return false; }
		reader->SetProperty(XmlReaderProperty_DtdProcessing, DtdProcessing_Prohibit);
		HRESULT hr = reader->SetInput(stream);
		XmlNodeType type;
		wstring tag;
		bool animal = false, low = false, high = false, match = false;
		UINT animalDepth = 0;
		while (SUCCEEDED(hr) && (hr = reader->Read(&type)) == S_OK)
		{
			const wchar_t *text = nullptr;
			if (type == XmlNodeType_Element || type == XmlNodeType_EndElement)
			{
				if (FAILED(reader->GetLocalName(&text, nullptr))) break;
				tag = text;
				const bool start = type == XmlNodeType_Element && !reader->IsEmptyElement();
				if (manifest && start && tag == L"DataFile")
				{
					const bool typed = reader->MoveToAttributeByName(L"type", nullptr) == S_OK;
					if (!typed || FAILED(reader->GetValue(&text, nullptr)) || _wcsicmp(text, L"METAPED_ASSETS")) tag.clear();
					if (typed) reader->MoveToElement();
				}
				if (!manifest && tag == L"albedoAnimal")
				{
					animal = start;
					reader->GetDepth(&animalDepth);
				}
				else if (animal && tag == L"Item")
				{
					UINT depth = 0;
					reader->GetDepth(&depth);
					if (depth == animalDepth + 1) low = high = false;
				}
				if (!start) tag.clear();
				continue;
			}
			if ((type != XmlNodeType_Text && type != XmlNodeType_CDATA) || tag.empty() ||
				FAILED(reader->GetValue(&text, nullptr))) continue;
			wstring value(text);
			const size_t first = value.find_first_not_of(L" \r\n\t");
			if (first == wstring::npos) continue;
			value = value.substr(first, value.find_last_not_of(L" \r\n\t") - first + 1);
			if (!manifest)
			{
				if (animal && tag == L"guid") low = !_wcsicmp(value.c_str(), guid.c_str());
				if (animal && tag == L"guidHd") high = !_wcsicmp(value.c_str(), hd.c_str());
				if (low && high) match = true;
				continue;
			}
			if (tag != L"StreamingFiles" && tag != L"DataFile") continue;
			replace(value.begin(), value.end(), L'/', L'\\');
			if (value.front() == L'\\' || value.find(L':') != wstring::npos ||
				(L"\\" + value + L"\\").find(L"\\..\\") != wstring::npos) continue;
			if (tag == L"DataFile") assets.push_back(root + value);
			else
			{
				const wstring prefix = root + value + L"\\";
				auto exists = [&](const wstring &id) {
					const DWORD attr = GetFileAttributesW((prefix + id + L".ytd").c_str());
					return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
				};
				lowFound |= exists(guid);
				highFound |= exists(hd);
			}
		}
		reader->Release();
		stream->Release();
		return hr == S_FALSE && (manifest || match);
	};

	bool found = false;
	if (read(wstring(root) + L"install.xml", true) && lowFound && highFound)
		for (const auto &file : assets)
			if (read(file, false)) { found = true; break; }
	if (shell) FreeLibrary(shell);
	if (xml) FreeLibrary(xml);
	return found;
}

static void LoadApocalypseHorses(const string &iniPath)
{
	static constexpr float minimum = 0.94666666f;
	const bool hasRedEyes = HasCoatTexture(iniPath, kRedEyeTexture);
	g_apocalypseHorses.clear();

	auto loadGroup = [&](ApocalypseLook look, const char *key, CoatStyle style, DWORD iris, initializer_list<string> names) {
		char buf[4096];
		DWORD length = GetPrivateProfileStringA("Apocalypse_Horses", key, "", buf, sizeof(buf), iniPath.c_str());
		if (!length || length >= sizeof(buf) - 1) return;
		ApocalypseHorseEntry entry = { look, {}, names };
		CoatSet set = {};
		set.style = style;
		set.iris = iris == kRedHorseEyes && !hasRedEyes ? 0 : iris;
		if (style == CoatStyle::Black || style == CoatStyle::White) set.lean = 0.50f;

		stringstream models(buf);
		string token;
		char *end = nullptr;
		while (getline(models, token, '|'))
		{
			const size_t colon = token.find(':');
			if (colon == string::npos || Trim(token.substr(colon + 1)) != "1") continue;
			const string id = Trim(token.substr(0, colon));
			set.model = strtoul(id.c_str(), &end, 0);
			if (!set.model || *end || entry.FindModel(set.model)) continue;
			for (const auto &horse : kHorseSizes)
			{
				if (horse.model != set.model) continue;
				set.scaleFactor = minimum > horse.size ? minimum / horse.size : 1.0f;
				entry.models.push_back(set);
				break;
			}
		}
		if (!entry.models.empty()) g_apocalypseHorses.push_back(std::move(entry));
	};
	// Brown Eyes - 0x25D15B14
	// Blue Eyes - 0x74791D3A
	// Red Eyes	- 0xBC0833FC
	loadGroup(ApocalypseLook::Death, "DeathHorse", CoatStyle::Pale, 0xBC0833FC, { "Death", "Death Horse", "Morte" });
	loadGroup(ApocalypseLook::Famine, "FamineHorse", CoatStyle::Black, 0xBC0833FC, { "Famine", "Famine Horse", "Fome" });
	loadGroup(ApocalypseLook::Pestilence, "PestilenceHorse", CoatStyle::White, 0xBC0833FC, { "Pestilence", "Pestilence Horse", "Peste" });
	loadGroup(ApocalypseLook::War, "WarHorse", CoatStyle::Red, 0xBC0833FC, { "War", "War Horse", "Guerra" });

	g_apocalypseHorses.push_back({ ApocalypseLook::Shadowfax,
		{ { joaat_hash("A_C_HORSE_SHIRE_LIGHTGREY"), 0, CoatStyle::Pale, 0.0f, 1.0f } },
		{ "Shadowfax", "Scadufax" } });
	g_apocalypseHorses.push_back({ ApocalypseLook::Nightmare,
		{ { joaat_hash("A_C_HORSE_SHIRE_RAVENBLACK"), hasRedEyes ? kRedHorseEyes : 0u, CoatStyle::Black, 0.0f, 1.0f } },
		{ "Nightmare", "Pesadelo" } });
}

static const CoatSet *FindApocalypseHorse(Ped horse, DWORD *resolvedModel, DWORD *visibleModelOut, ApocalypseLook *look)
{
	if (g_apocalypseHorses.empty() || horse == 0 ||
		!ENTITY::DOES_ENTITY_EXIST(horse) || ENTITY::IS_ENTITY_DEAD(horse)) return nullptr;

	int slot = -1;
	SlotInfo horseSlot = {};
	for (int i = 0; i < kSlots; i++)
	{
		if (SlotPed(i) != horse) continue;
		SlotInfo info = ReadSlot(i);
		if (!info.ok || info.state == 0 || info.breed == 0 || info.model == 0) continue;
		if (slot >= 0) return nullptr;
		slot = i;
		horseSlot = info;
	}

	if (slot < 0) return nullptr;

	const DWORD visibleModel = ENTITY::GET_ENTITY_MODEL(horse);
	DWORD realModel = horseSlot.model;
	const int donor = DonorOfPair(horseSlot.breed, horseSlot.model);
	if (donor >= 0 && g_map[donor].valid && g_map[donor].ownerSlot == slot)
		realModel = g_map[donor].realModel;
	if (visibleModel != horseSlot.model && visibleModel != realModel) return nullptr;
	if (resolvedModel) *resolvedModel = realModel;

	string nickname;
	for (const ApocalypseHorseEntry &entry : g_apocalypseHorses)
	{
		if (horseSlot.gender != 1 && entry.look != ApocalypseLook::Nightmare) continue;
		const CoatSet *selected = entry.FindModel(realModel);
		if (!selected) continue;
		if (nickname.empty())
		{
			nickname = TrimNickname(ReadName(slot));
			if (nickname.empty()) return nullptr;
		}
		for (const string &requiredName : entry.requiredNames)
		{
			if (!SameName(nickname, requiredName)) continue;
			if (visibleModelOut) *visibleModelOut = visibleModel;
			if (look) *look = entry.look;
			return selected;
		}
	}
	return nullptr;
}
static uint32_t SelectedShopEntry()
{
	static constexpr int index = 1914319 + 16855 + 3 + 10;
	uint32_t entry = 0;
	return RdG(index, entry) && DbValid(entry) ? entry : 0;
}

static int GetSelectedStableSlot()
{
	const uint32_t entry = SelectedShopEntry();
	if (!entry) return -1;

	static const uint32_t stableSlot = Joaat("GSUI_STABLE_SLOT");
	if ((uint32_t)DbReadInt(entry, "uiItemType") != stableSlot) return -1;

	int slot = DbReadInt(entry, "uiItemID");
	return slot >= 0 && slot < kSlots ? slot : -1;
}

static bool EquippedHorseHair(Any *horse, Hash slot, Hash &item)
{
	alignas(8) Any guid[8] = {};
	if (!ITEMS::_0x22E590F108289A9D(kSatchelStoryInventory, horse, slot, guid))
	{
		item = 0;
		return ITEMS::_0x033EE4B89F3AC545(kSatchelStoryInventory, horse, slot) == 0;
	}
	alignas(8) Any data[64] = {};
	data[18] = joaat_hash("SLOTID_NONE");
	if (!ITEMS::_0xB881CA836CC4B6D4(guid) ||
		!ITEMS::_0x9700E8EFC4AB9089(kSatchelStoryInventory, guid, data, TRUE)) return false;
	item = data[8];
	return item != 0;
}

static bool EquipNaturalHorseHair(Any *horse, Hash slot, Hash natural)
{
	alignas(8) Any guid[8] = {};
	const bool found = ITEMS::_0x886DFD3E185C8A89(kSatchelStoryInventory, horse, natural, slot, guid) &&
		ITEMS::_0xB881CA836CC4B6D4(guid);
	const int owned = found ? invoke<int>(0xC97E0D2302382211ull, kSatchelStoryInventory, guid, FALSE) : 0;
	if (owned < 0) return false;
	if (owned == 0 && !ITEMS::_0xCB5D11F9508A928D(kSatchelStoryInventory, guid, horse, natural,
		slot, 1, joaat_hash("ADD_REASON_DEFAULT"))) return false;
	if (!ITEMS::_0xB881CA836CC4B6D4(guid)) return false;
	ITEMS::_0x734311E2852760D0(kSatchelStoryInventory, guid, TRUE);
	Hash equipped = 0;
	return EquippedHorseHair(horse, slot, equipped) && equipped == natural;
}

static bool ResetStableHorseHair(Ped ped, DWORD now)
{
	static Ped previous = 0;
	static DWORD lastCheck = 0;
	static bool confirmed = false;
	if (ped == previous && (!ped || now - lastCheck < (confirmed ? 500u : 100u))) return confirmed;
	previous = ped;
	lastCheck = now;
	confirmed = false;
	if (!ped || SCRIPT::_GET_NUMBER_OF_INSTANCES_OF_SCRIPT_WITH_NAME_HASH(joaat_hash("shop_horse_shop_sp")) != 1)
		return false;

	uint32_t active = 0;
	if (!RdG(kArrayHeader - 1, active) || active != 0 || SlotPed(0) != ped) return false;
	SatchelTrimInventory inventory;
	const HorseGuid id = ReadHorseGuid(0, inventory);
	if (id == HorseGuid{}) return false;
	alignas(8) Any horse[8] = {id[0], 0, id[1], 0, id[2], 0, id[3], 0};
	static constexpr Hash maneSlot = joaat_hash("SLOTID_HORSE_MANE");
	static constexpr Hash tailSlot = joaat_hash("SLOTID_HORSE_TAIL");
	static constexpr Hash maneDefault = joaat_hash("HORSE_EQUIPMENT_MANE_DEFAULT");
	static constexpr Hash tailDefault = joaat_hash("HORSE_EQUIPMENT_TAIL_DEFAULT");
	Hash mane = 0, tail = 0;
	if (!EquippedHorseHair(horse, maneSlot, mane) || !EquippedHorseHair(horse, tailSlot, tail)) return false;
	if (mane != maneDefault && !EquipNaturalHorseHair(horse, maneSlot, maneDefault)) return false;
	if (tail != tailDefault && !EquipNaturalHorseHair(horse, tailSlot, tailDefault)) return false;
	confirmed = true;
	return true;
}

static void UpdateStableAppearanceLock(bool block)
{
	static constexpr uint32_t targets[] = {
		joaat_hash("HORSE_SHOP_UPG_APP"),
		joaat_hash("HORSE_SHOP_UPG_APP_MANE"),
		joaat_hash("HORSE_SHOP_UPG_APP_TAIL")
	};
	static uint32_t locked[_countof(targets)] = {};

	auto update = [&](uint32_t entry)
	{
		if (!DbValid(entry) || (uint32_t)DbReadInt(entry, "uiItemType") != joaat_hash("GSUI_MENU_OPTION")) return false;
		const uint32_t id = (uint32_t)DbReadInt(entry, "uiItemID");
		for (size_t i = 0; i < _countof(targets); ++i)
		{
			if (id != targets[i]) continue;
			if (block)
			{
				if (invoke<BOOL>(0xA8EDE09FE07BD77Full, entry, "itemEnabled"))
				{
					invoke<Void>(0xBDFE546E4C2D0E21ull, entry, "itemEnabled", false);
					locked[i] = entry;
				}
			}
			else if (locked[i] == entry)
				invoke<Void>(0xBDFE546E4C2D0E21ull, entry, "itemEnabled", true);
			return true;
		}
		return false;
	};

	if (!block)
	{
		for (uint32_t &entry : locked)
		{
			if (entry) update(entry);
			entry = 0;
		}
		return;
	}

	const uint32_t selected = SelectedShopEntry();
	if (selected && update(selected))
	{
		CONTROLS::DISABLE_CONTROL_ACTION(0, joaat_hash("INPUT_FRONTEND_ACCEPT"), true);
		CONTROLS::DISABLE_CONTROL_ACTION(0, joaat_hash("INPUT_CURSOR_ACCEPT"), true);
	}

	uint32_t list = 0;
	if (!RdG(1914319 + 16855 + 31, list) || !DbValid(list)) return;
	const int count = invoke<int>(0xD23F5DE04FE717E2ull, list);
	if (count <= 0 || count > 8) return;
	for (int i = 0; i < count; ++i)
	{
		const uint32_t entry = invoke<uint32_t>(0xE96D7F9FEFCC105Full, list, i);
		if (entry != selected) update(entry);
	}
}

static bool DonorHeld(int d)
{
	if (d < 0 || d >= F_COUNT) return false;
	for (int i = 0; i < kSlots; i++)
	{
		SlotInfo s = ReadSlot(i);
		if (s.ok && s.state != 0 && s.breed == kDonors[d].breed && s.model == kDonors[d].model) return true;
	}
	return false;
}

static bool g_worldPedsBroken = false;
static int SafeWorldGetAllPeds(int *arr, int n)
{
	if (g_worldPedsBroken) return 0;
	__try { return worldGetAllPeds(arr, n); }
	__except (EXCEPTION_EXECUTE_HANDLER) { g_worldPedsBroken = true; return 0; }
}

static void FillOnlineHorseCoat(Any panel, const char *field, Entity horse)
{
	if (!horse || !ENTITY::DOES_ENTITY_EXIST(horse) || !ENTITY::IS_ENTITY_A_PED(horse)) return;
	const auto *online = FindOnline(ENTITY::GET_ENTITY_MODEL(horse));
	if (!online) return;
	const char *key = CoatLabelFor(online->name);
	if (!key || !*key) return;

	const uintptr_t text = invoke<uintptr_t>(0x6323AD277C4A2AFBull, panel, field);
	char first = 0;
	if (text && (!Satchel_Read(text, first) || first)) return;
	invoke<Void>(0x4FF713B2F17A391Eull, panel, field, key);
}

static Entity HorseInfoTarget(Any panel)
{
	constexpr int info = 1935496 + 40;
	uint32_t bound = 0, shown = 0, horse = 0;
	if (RdG(info, bound) && bound == panel && RdG(info + 13, shown) && shown == 1)
	{
		if (!RdG(info + 11, horse) || !horse || horse > 0x7FFFFFFFu) return 0;
		return Entity(horse);
	}

	const Player player = PLAYER::GET_PLAYER_INDEX();
	Entity target = 0;
	if (invoke<BOOL>(0x3EE1F7A8C32F24E1ull, player, &target, TRUE, FALSE) ||
		PLAYER::GET_PLAYER_TARGET_ENTITY(player, &target) ||
		PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(player, &target)) return target;
	return 0;
}

static void UpdateOnlineHorseCoats(DWORD now)
{
	static DWORD last = 0;
	if (now - last < 50) return;
	last = now;

	static const Hash browsing = Joaat("SHOP_BROWSING");
	if (invoke<BOOL>(0x25B7A0206BDFAC76ull, browsing))
	{
		const Any box = invoke<Any>(0x0C827D175F1292F2ull, "InfoBox");
		if (DbValid(box) && invoke<BOOL>(0xA8EDE09FE07BD77Full, box, "isVisible") &&
			invoke<BOOL>(0xA8EDE09FE07BD77Full, box, "showHorseStats"))
			FillOnlineHorseCoat(box, "HorseCoat", HorseInfoTarget(box));
	}

	constexpr int wheel = 1935496;
	uint32_t active = 0;
	if (!(RdG(wheel + 10, active) && active == 1) && !(RdG(wheel + 11, active) && active == 1) &&
		!(RdG(wheel + 12, active) && active == 1)) return;
	uint32_t panel = 0;
	if (!RdG(wheel + 40 + 9 + 1, panel) || !DbValid(panel) ||
		!invoke<BOOL>(0xA8EDE09FE07BD77Full, panel, "visible") ||
		DbReadInt(panel, "horseSpeedMaxValue") != 10) return;
	FillOnlineHorseCoat(panel, "horseCoat", invoke<Ped>(0x0501D52D24EA8934ull, TRUE));
}

static void ApplyStableHud(bool inMenu)
{
	if (!inMenu) return;

	const int slot = GetSelectedStableSlot();
	if (slot < 0) return;

	const SlotInfo horse = ReadSlot(slot);
	if (!horse.ok || horse.state == 0) return;

	uint32_t model = horse.model;
	const int donor = DonorOfPair(horse.breed, horse.model);
	if (donor >= 0 && g_map[donor].valid && g_map[donor].ownerSlot == slot)
		model = g_map[donor].realModel;

	const OnlineModel *online = FindOnline(model);
	if (!online) return;

	const Any scene = FindSceneContainer();
	if (!scene) return;

	const char *coatLabel = CoatLabelFor(online->name);
	const char *const fields[] = { "HorseType", "HorseBreed", "HorseCoat" };
	const Hash values[] = {
		Joaat(TypeLabelFor(*online)),
		Joaat(BreedKey(online->name).c_str()),
		coatLabel ? Joaat(coatLabel) : 0,
	};

	for (int i = 0; i < 3; i++)
		if (values[i] != 0 && DbReadHash(scene, fields[i]) != values[i])
			invoke<Void>(0x0971F04E1EAA7AE8ull, scene, fields[i], values[i]);
}

static void ApplyStableHudSafe(bool inMenu)
{
	if (!g_hud) return;
	__try { ApplyStableHud(inMenu); }
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		g_hud = false;
	}
}

struct HorseShapeValue { int id; float value; };
static constexpr HorseShapeValue kLeanHorse[] = {
	{ 60649, -0.92f }, { 26839, -1.24f }, { 15833, -1.58f }
};

struct CoatState
{
	Ped ped;
	DWORD model;
	CoatSet coatSet;
	ApocalypseLook look;
	DWORD lastApplied;
	DWORD hoovesPausedAt;
	int hoofFx[4], hoofBones[4];
	bool shapeSaved;
	float originalShape[_countof(kLeanHorse)];
	DWORD textureCheck;
	vector<CoatTag> fallbackTags;
	bool wasVisible;
	bool refreshPending;
	bool triedDirectTint;
	vector<CoatTag> originalTags, moddedTags;
};
static vector<CoatState> g_coatStates;

static int CollectHorseCandidates(Ped candidates[64]);
static Ped g_stableApocalypsePreview = 0;

static Ped FindStableApocalypsePreview(bool inStable)
{
	static Ped sourceHorse = 0;
	static DWORD sourceModel = 0;
	static Ped preview = 0;
	static Ped previousPreview = 0;

	if (!inStable)
	{
		sourceHorse = 0;
		preview = 0;
		previousPreview = 0;
		return 0;
	}

	const Ped horse = SlotPed(0);
	DWORD realModel = 0;
	static const DWORD stableHash = Joaat("shop_horse_shop_sp");
	if (horse != sourceHorse)
	{
		if (preview) previousPreview = preview;
		sourceHorse = horse;
		sourceModel = 0;
		preview = 0;
	}

	const bool eligible = FindApocalypseHorse(horse, &realModel) != nullptr;
	if (realModel == 0 || SCRIPT::_GET_NUMBER_OF_INSTANCES_OF_SCRIPT_WITH_NAME_HASH(stableHash) != 1) return 0;

	if (sourceModel != realModel)
	{
		if (preview) previousPreview = preview;
		sourceModel = realModel;
		preview = 0;
	}

	Ped slotPeds[kSlots];
	for (int slot = 0; slot < kSlots; slot++) slotPeds[slot] = SlotPed(slot);

	const DWORD visibleModel = ENTITY::GET_ENTITY_MODEL(horse);
	auto matchesPreview = [&](Ped ped)
	{
		if (!ped || !ENTITY::DOES_ENTITY_EXIST(ped) || ENTITY::IS_ENTITY_DEAD(ped) ||
			!ENTITY::IS_ENTITY_A_MISSION_ENTITY(ped)) return false;
		const DWORD model = ENTITY::GET_ENTITY_MODEL(ped);
		if (model != visibleModel && model != realModel) return false;
		for (Ped slotPed : slotPeds)
			if (slotPed == ped) return false;
		return true;
	};

	if (preview && matchesPreview(preview)) return eligible ? preview : 0;
	preview = 0;

	if (previousPreview && !ENTITY::DOES_ENTITY_EXIST(previousPreview)) previousPreview = 0;

	Ped candidates[64];
	const int count = CollectHorseCandidates(candidates);
	Ped taggedPreview = 0;
	for (int i = 0; i < count; i++)
	{
		const Ped ped = candidates[i];
		if (ped == previousPreview || !matchesPreview(ped) ||
			!PED::GET_PED_RESET_FLAG(ped, 291)) continue;
		if (taggedPreview != 0)
		{
			preview = 0;
			return 0;
		}
		taggedPreview = ped;
	}

	preview = taggedPreview;
	return eligible ? preview : 0;
}

static const CoatSet *FindApocalypseVisualHorse(Ped ped, ApocalypseLook *look = nullptr)
{
	if (ped != 0 && ped == g_stableApocalypsePreview) ped = SlotPed(0);
	return FindApocalypseHorse(ped, nullptr, nullptr, look);
}

namespace WarHooves
{
	static constexpr Hash core = joaat_hash("core");
	static bool requested = false;
	static DWORD requestedAt = 0;

	static void Stop(CoatState &state)
	{
		for (int &fx : state.hoofFx)
		{
			if (fx && GRAPHICS::DOES_PARTICLE_FX_LOOPED_EXIST(fx)) GRAPHICS::STOP_PARTICLE_FX_LOOPED(fx, FALSE);
			fx = 0;
		}
	}

	static void Release()
	{
		if (!requested) return;
		invoke<Void>(0xF20866829E1C81A2ull, core);
		requested = false;
	}

	static bool Ready(DWORD now)
	{
		if (requested && invoke<BOOL>(0x65BB72F29138F5D6ull, core)) return true;
		if (!requested || now - requestedAt >= 5000u)
		{
			Release();
			invoke<Void>(0xF2B2353BBC0D4E8Full, core);
			requested = true;
			requestedAt = now;
		}
		return false;
	}

	static bool Attach(CoatState &state)
	{
		static constexpr int hoofIds[] = { 41404, 16828, 53082, 41274 };
		static_assert(_countof(hoofIds) == _countof(state.hoofFx), "Hooves");
		int bones[4];
		for (int i = 0; i < 4; ++i)
		{
			bones[i] = PED::GET_PED_BONE_INDEX(state.ped, hoofIds[i]);
			if (bones[i] <= 0) return false;
			for (int j = 0; j < i; ++j)
				if (bones[i] == bones[j]) return false;
		}
		for (int i = 0; i < 4; ++i)
		{
			int &fx = state.hoofFx[i];
			if (fx && GRAPHICS::DOES_PARTICLE_FX_LOOPED_EXIST(fx))
			{
				if (state.hoofBones[i] == bones[i]) continue;
				GRAPHICS::STOP_PARTICLE_FX_LOOPED(fx, FALSE);
			}
			state.hoofBones[i] = bones[i];
			GRAPHICS::USE_PARTICLE_FX_ASSET(const_cast<char *>("core"));
			fx = GRAPHICS::_START_PARTICLE_FX_LOOPED_ON_ENTITY_BONE(const_cast<char *>("ped_horse_flaming_hoof"),
				state.ped, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, bones[i], 1.0f, FALSE, FALSE, FALSE);
			if (!fx) return false;
		}
		return true;
	}

	static void Update(DWORD now)
	{
		bool needed = false;
		for (auto &state : g_coatStates)
		{
			if (state.look != ApocalypseLook::War) continue;
			if (PED::GET_PED_CONFIG_FLAG(state.ped, 207, TRUE))
				PED::SET_PED_CONFIG_FLAG(state.ped, 207, FALSE);
			if (ENTITY::IS_ENTITY_DEAD(state.ped) || !PED::_0xA0BC8FAED8CFEB3C(state.ped))
			{
				Stop(state);
				if (now - state.lastApplied >= 1000u) state.refreshPending = true;
				state.hoovesPausedAt = now;
				continue;
			}
			if (!ENTITY::IS_ENTITY_VISIBLE(state.ped))
			{
				Stop(state);
				continue;
			}
			needed = true;
			if (!Ready(now) || state.refreshPending || now - state.hoovesPausedAt < 200u) continue;
			if (!Attach(state))
			{
				Stop(state);
				state.hoovesPausedAt = now;
			}
		}
		if (!needed) Release();
	}

	static void Reset()
	{
		for (auto &state : g_coatStates) Stop(state);
		Release();
	}
}

static void ApplyCoatTags(CoatState &state, bool restore)
{
	const auto &tags = restore ? state.originalTags : state.moddedTags;
	if (state.coatSet.scaleFactor > 1.0f)
		invoke<Void>(0x25ACFC650B65C538, state.ped, restore ? 1.0f : state.coatSet.scaleFactor);
	for (const auto &t : tags)
		invoke<Void>(0xBC6DF00D7A4A6819, state.ped, t.drawable, t.albedo,
			t.normal, t.material, t.palette, t.tint0, t.tint1, t.tint2);
	invoke<Void>(0xCC8CA3E88256E58F, state.ped, false, true, true, false, false);
}


static bool CouldBeOwnedSlot(uint32_t model, const SlotInfo *snap)
{
	for (int s = 0; s < kSlots; s++)
	{
		if (!snap[s].ok || snap[s].state == 0) continue;
		if (snap[s].model == model) return true;
		int d = DonorOfPair(snap[s].breed, snap[s].model);
		if (d >= 0 && g_map[d].valid && g_map[d].realModel == model) return true;
	}
	return false;
}
static Ped TrackOwnedHorses(Ped playerPed)
{
	const Ped saddle = invoke<Ped>(0xB48050D326E9A2F3ull, PLAYER::PLAYER_ID());
	g_saddleHorse = (saddle && ENTITY::DOES_ENTITY_EXIST(saddle) && !ENTITY::IS_ENTITY_DEAD(saddle)) ? saddle : 0;
	if (g_saddleHorse) NoteOwnedHorse(g_saddleHorse);
	const Ped mount = PED::GET_MOUNT(playerPed);
	if (!mount || !ENTITY::DOES_ENTITY_EXIST(mount)) return 0;
	if (mount != g_saddleHorse) NoteOwnedHorse(mount);
	return mount;
}

static int CollectHorseCandidates(Ped candidates[64])
{
	constexpr int maxCandidates = 64;
	static DWORD lastCollect = 0;
	static Ped cachedCandidates[maxCandidates];
	static int cachedCount = 0;
	DWORD collectNow = GetTickCount();
	if (collectNow == lastCollect)
	{
		for (int i = 0; i < cachedCount; i++) candidates[i] = cachedCandidates[i];
		return cachedCount;
	}
	lastCollect = collectNow;

	int candidateCount = 0;
	Ped playerPed = PLAYER::PLAYER_PED_ID();
	if (!ENTITY::DOES_ENTITY_EXIST(playerPed)) return 0;

	const Ped mount = TrackOwnedHorses(playerPed);
	SlotInfo snap[kSlots];
	for (int s = 0; s < kSlots; s++) snap[s] = ReadSlot(s);

	if (mount) candidates[candidateCount++] = mount;

	if (g_saddleHorse != 0)
	{
		bool duplicate = false;
		for (int j = 0; j < candidateCount; j++)
			if (candidates[j] == g_saddleHorse) { duplicate = true; break; }
		if (!duplicate) candidates[candidateCount++] = g_saddleHorse;
	}

	Ped nearbyList[64]; int nearbyCount = 0;
	{
		int buf[64 + 1] = {}; buf[0] = 64;
		int count = PED::GET_PED_NEARBY_PEDS(playerPed, buf, -1, -1);
		if (count > 64) count = 64;
		for (int i = 0; i < count && nearbyCount < 64; i++)
		{
			Ped p = (Ped)buf[i + 1];
			if (p != 0 && ENTITY::DOES_ENTITY_EXIST(p) && !ENTITY::IS_ENTITY_DEAD(p)) nearbyList[nearbyCount++] = p;
		}
	}

	int world[128];
	int nw = SafeWorldGetAllPeds(world, 128);

	auto addOne = [&](Ped p) -> bool
	{
		for (int j = 0; j < candidateCount; j++)
			if (candidates[j] == p) return false;
		if (candidateCount >= maxCandidates) return false;
		candidates[candidateCount++] = p;
		return true;
	};
	for (int slot = 0; slot < kSlots; slot++)
	{
		if (!snap[slot].ok || snap[slot].state == 0) continue;
		Ped ped = SlotPed(slot);
		if (ped != 0 && ENTITY::DOES_ENTITY_EXIST(ped) && !ENTITY::IS_ENTITY_DEAD(ped)) addOne(ped);
	}
	auto isRelevantModel = [&](Ped p) -> bool
	{
		const uint32_t model = (uint32_t)ENTITY::GET_ENTITY_MODEL(p);
		for (size_t e = 0; e < g_apocalypseHorses.size(); e++)
			if (g_apocalypseHorses[e].FindModel(model)) return true;
		return CouldBeOwnedSlot(model, snap);
	};

	for (int i = 0; i < nearbyCount && candidateCount < maxCandidates; i++)
	{
		if (isRelevantModel(nearbyList[i])) addOne(nearbyList[i]);
	}
	for (int i = 0; i < nw && candidateCount < maxCandidates; i++)
	{
		Ped p = (Ped)world[i];
		if (p == 0 || !ENTITY::DOES_ENTITY_EXIST(p) || ENTITY::IS_ENTITY_DEAD(p)) continue;
		if (isRelevantModel(p)) addOne(p);
	}
	for (int i = 0; i < nearbyCount && candidateCount < maxCandidates; i++) addOne(nearbyList[i]);
	for (int i = 0; i < nw && candidateCount < maxCandidates; i++)
	{
		Ped p = (Ped)world[i];
		if (p == 0 || !ENTITY::DOES_ENTITY_EXIST(p) || ENTITY::IS_ENTITY_DEAD(p)) continue;
		addOne(p);
	}

	cachedCount = candidateCount;
	for (int i = 0; i < candidateCount; i++) cachedCandidates[i] = candidates[i];
	return candidateCount;
}

static bool ReadCoatTag(Ped ped, int index, CoatTag &tag)
{
	if (!invoke<BOOL>(0xA9C28516A6DC9D56ull, ped, index, &tag.drawable,
		&tag.albedo, &tag.normal, &tag.material) || !tag.drawable) return false;
	invoke<BOOL>(0xE7998FEC53A33BBEull, ped, index, &tag.palette, &tag.tint0, &tag.tint1, &tag.tint2);
	return true;
}

enum CoatTintResult { CoatTagsMatch, CoatTintsChanged, CoatRebuildRequired };

static CoatTintResult ApplyLoadedCoatTints(Ped ped, const CoatTag *tags, int count, bool tryDirectTint)
{
	const int components = PED::_GET_NUM_COMPONENT_CATEGORIES_IN_PED(ped);
	if (components <= 0 || components >= 256) return CoatRebuildRequired;

	vector<bool> found(count, false);
	vector<DWORD> categories(count, 0);
	int remaining = count;

	for (int i = 0; i < components && remaining > 0; i++)
	{
		CoatTag current = {};
		if (!ReadCoatTag(ped, i, current)) continue;

		for (int j = 0; j < count; j++)
		{
			const CoatTag &expected = tags[j];
			if (found[j] || current.drawable != expected.drawable ||
				current.albedo != expected.albedo || current.normal != expected.normal ||
				current.material != expected.material) continue;

			if (expected.palette != 0 && (current.palette != expected.palette ||
				current.tint0 != expected.tint0 || current.tint1 != expected.tint1 ||
				current.tint2 != expected.tint2))
			{
				if (!tryDirectTint) return CoatRebuildRequired;
				categories[j] = (DWORD)PED::_GET_PED_COMPONENT_CATEGORY_BY_INDEX(ped, i);
				if (categories[j] == 0) return CoatRebuildRequired;
			}
			found[j] = true;
			remaining--;
			break;
		}
	}

	if (remaining != 0) return CoatRebuildRequired;

	bool changed = false;
	for (int j = 0; j < count; j++)
	{
		if (categories[j] == 0) continue;
		const CoatTag &tag = tags[j];
		PED::_0x4EFC1F8FF1AD94DE(ped, categories[j], tag.palette, tag.tint0, tag.tint1, tag.tint2);
		changed = true;
	}
	return changed ? CoatTintsChanged : CoatTagsMatch;
}

static bool UpdateLeanHorse(CoatState &state, bool restore)
{
	if (state.coatSet.lean <= 0.0f) return false;
	if (restore && !state.shapeSaved) return false;

	float current[_countof(kLeanHorse)];
	for (size_t i = 0; i < _countof(kLeanHorse); ++i)
	{
		current[i] = PED::_0xFD1BA1EEF7985BB8(state.ped, kLeanHorse[i].id);
		if (!std::isfinite(current[i]) || fabsf(current[i]) > 10.0f) return false;
	}

	bool changed = false;
	for (size_t i = 0; i < _countof(kLeanHorse); ++i)
	{
		if (!state.shapeSaved) state.originalShape[i] = current[i];
		const float base = state.originalShape[i];
		const float value = restore ? base : base + (kLeanHorse[i].value - base) * state.coatSet.lean;
		if (fabsf(current[i] - value) < 0.001f) continue;
		PED::_0x5653AB26C82938CF(state.ped, kLeanHorse[i].id, value);
		changed = true;
	}
	state.shapeSaved = !restore;
	return changed;
}

static bool PrepareCoatTags(CoatState &state, DWORD now)
{
	const CoatSet &set = state.coatSet;
	if (state.model != set.model) return false;
	const int count = PED::_GET_NUM_COMPONENT_CATEGORIES_IN_PED(state.ped);
	if (count <= 0 || count >= 256) return false;

	const bool pale = set.style == CoatStyle::Pale;
	const bool black = set.style == CoatStyle::Black;
	const bool white = set.style == CoatStyle::White;
	bool hasHead = false, hasBody = false, hasEyes = false;
	state.originalTags.reserve(6);
	state.moddedTags.reserve(6);
	for (int i = 0; i < count; ++i)
	{
		CoatTag tag = {};
		if (!ReadCoatTag(state.ped, i, tag)) continue;
		const CoatTag original = tag;
		const bool head = tag.drawable == 0x3E83CEA8 || tag.drawable == 0x8591E73A || tag.drawable == 0x2C372A0F;
		const bool body = tag.drawable == 0x4A4A3A1A || tag.drawable == 0x53A5483F || tag.drawable == 0x5D586036;
		auto tint = [&](int a, int b, int c) {
			tag.palette = 0xA4041CEF;
			tag.tint0 = a; tag.tint1 = b; tag.tint2 = c;
		};
		if (head || body)
		{
			hasHead |= head;
			hasBody |= body;
			if (pale) continue;
			if (black || white)
			{
				if (set.lean > 0.0f)
				{
					tag.drawable = head ? 0x2C372A0F : 0x5D586036;
					tag.normal = head ? 0xFD40F592 : 0x50F43B95;
					tag.material = head ? 0xDCCE9465 : 0x409566E9;
				}
				if (black)
				{
					tag.albedo = head ? 0x2B5C884B : 0xA1AC42C9;
					tint(138, 138, 138);
				}
				else
				{
					tag.albedo = head ? 0x06D1BFB5 : 0x1597BB51;
					tint(99, 195, 99);
				}
			}
			else if (set.style == CoatStyle::Red)
			{
				tag.albedo = head ? 0x686891C5 : 0xA1AC42C9;
				if (head) tint(88, 88, 138); else tint(88, 187, 171);
			}
		}
		else if (tag.drawable == 0xB45BC8BF)
		{
			hasEyes = true;
			if (!set.iris) continue;
			if (set.iris != kRedHorseEyes) tag = { tag.drawable, set.iris, tag.normal, tag.material };
		}
		else if (tag.drawable == 0x1E1A542F)
		{
			if (pale) continue;
			const int lashes = white ? 63 : 138;
			tint(lashes, lashes, lashes);
		}
		else
		{
			if (pale) continue;
			const DWORD slot = (DWORD)PED::_GET_PED_COMPONENT_CATEGORY_BY_INDEX(state.ped, i);
			const bool mane = slot == joaat_hash("HORSE_MANES") || tag.drawable == 0xBC8A646E ||
				tag.drawable == 0x287A3C54 || tag.drawable == 0xA90EBD77 || tag.drawable == 0xF2C450E1 || tag.drawable == 0x850C7577;
			if (!mane && slot != joaat_hash("HORSE_TAILS") && tag.drawable != 0x434D6D13 && tag.drawable != 0x3378CD6E) continue;
			if (black) tint(138, 138, 138);
			else
			{
				tag.drawable = mane ? (set.style == CoatStyle::Red ? 0xA90EBD77 : 0x287A3C54) : 0x434D6D13;
				tag.albedo = 0x3474D1F0;
				tag.normal = 0xE205E86E;
				tag.material = 0x74C75769;
				if (white) tint(99, 99, 18);
				else tint(176, 176, 31);
			}
		}
		state.originalTags.push_back(original);
		state.moddedTags.push_back(tag);
	}
	if (!hasHead || !hasBody || !hasEyes) return false;
	if (set.iris == kRedHorseEyes)
	{
		state.fallbackTags = state.moddedTags;
		for (auto &tag : state.moddedTags)
			if (tag.drawable == 0xB45BC8BF) tag = { tag.drawable, set.iris, tag.normal, tag.material };
		state.textureCheck = now;
	}
	return true;
}


static void CleanApocalypseHorse(Ped horse, bool clearDirt)
{
	if (clearDirt)
	{
		invoke<Void>(0x6585D955A68452A5ull, horse);
		invoke<Void>(0xE3144B932DFDFF65ull, horse, 0.0f, -1, TRUE, TRUE);
	}
	PED::SET_PED_SWEAT(horse, 0.0f);
}

static void ApplyApocalypseVisuals(bool inStable)
{
	static DWORD lastUpdate = 0;
	static int previousSlot = -1;
	static bool wasInStable = false;
	static DWORD lastStableHorse = 0;
	const DWORD now = GetTickCount();
	const bool leaving = wasInStable && !inStable;
	const bool exiting = !inStable && lastStableHorse && now - lastStableHorse < 1500;
	if (!inStable && !leaving && now - lastUpdate < (exiting ? 16u : 200u)) return;
	lastUpdate = now;
	wasInStable = inStable;
	if (inStable || !exiting) lastStableHorse = 0;

	const int selectedSlot = inStable ? GetSelectedStableSlot() : -1;
	const bool selectionChanged = selectedSlot != previousSlot;
	previousSlot = selectedSlot;

	g_stableApocalypsePreview = FindStableApocalypsePreview(inStable && !g_apocalypseHorses.empty());

	Ped horses[kSlots + 1];
	for (int slot = 0; slot < kSlots; slot++) horses[slot] = SlotPed(slot);
	horses[kSlots] = g_stableApocalypsePreview;
	for (size_t i = 0; i < g_coatStates.size();)
	{
		CoatState &state = g_coatStates[i];
		if (ENTITY::DOES_ENTITY_EXIST(state.ped) && ENTITY::GET_ENTITY_MODEL(state.ped) == state.model)
		{
			ApocalypseLook look = ApocalypseLook::Death;
			const auto *active = FindApocalypseVisualHorse(state.ped, &look);
			if (active && state.look == look && state.coatSet.Matches(*active))
			{
				i++;
				continue;
			}

			WarHooves::Stop(state);
			UpdateLeanHorse(state, true);
			ApplyCoatTags(state, true);
			for (Ped &horse : horses) if (horse == state.ped) horse = 0;
		}
		else WarHooves::Stop(state);
		g_coatStates.erase(g_coatStates.begin() + i);
	}

	if (g_apocalypseHorses.empty())
	{
		WarHooves::Release();
		ResetStableHorseHair(0, now);
		UpdateStableAppearanceLock(false);
		return;
	}

	Ped stableHorse = 0;
	for (int i = 0; i <= kSlots; i++)
	{
		const Ped ped = horses[i];
		const bool selectedHorse = i == selectedSlot || (i == kSlots && selectedSlot == 0);
		ApocalypseLook look = ApocalypseLook::Death;
		const CoatSet *cs = FindApocalypseVisualHorse(ped, &look);
		if (!cs || look == ApocalypseLook::Shadowfax) continue;
		const bool war = look == ApocalypseLook::War;
		const bool shire = IsShireBonus(look);
		if (i == 0 && inStable && !shire && cs->style != CoatStyle::Pale)
		{
			stableHorse = ped;
			lastStableHorse = now;
		}

		CoatState *state = nullptr;
		for (CoatState &tracked : g_coatStates)
			if (tracked.ped == ped) { state = &tracked; break; }

		const bool visible = inStable && ENTITY::IS_ENTITY_VISIBLE(ped);
		if (inStable && !shire) CleanApocalypseHorse(ped, visible || selectedHorse || i == kSlots || !state);
		const bool checkCoat = inStable || (exiting && i == 0);
		const DWORD reapplyMs = checkCoat ? (selectedHorse ? 16 : 32) : 1000;
		if (state)
		{
			if ((leaving && i == 0) || (inStable && selectionChanged && selectedHorse) ||
				(visible && !state->wasVisible))
				state->refreshPending = true;
			state->wasVisible = visible;
			if (war && !checkCoat && !state->refreshPending && state->fallbackTags.empty()) continue;
			if (!state->refreshPending && now - state->lastApplied < reapplyMs) continue;
		}
		CoatState pending = {};
		if (!state)
		{
			const DWORD model = ENTITY::GET_ENTITY_MODEL(ped);
			if (!PED::_0xA0BC8FAED8CFEB3C(ped)) continue;

			pending.ped = ped;
			pending.model = model;
			pending.coatSet = *cs;
			pending.look = look;
			pending.wasVisible = visible;
			if (!PrepareCoatTags(pending, now)) continue;
			state = &pending;
		}

		if (state != &pending && !PED::_0xA0BC8FAED8CFEB3C(ped)) continue;
		if (state != &pending && !state->fallbackTags.empty() && now - state->textureCheck >= 2200u)
		{
			const auto eye = find_if(state->moddedTags.begin(), state->moddedTags.end(),
				[](const CoatTag &tag) { return tag.drawable == 0xB45BC8BF; });
			if (eye != state->moddedTags.end() && ApplyLoadedCoatTints(ped, &*eye, 1, false) == CoatRebuildRequired)
			{
				state->moddedTags.swap(state->fallbackTags);
				state->refreshPending = true;
			}
			state->fallbackTags.clear();
		}
		const CoatTag *moddedTags = state->moddedTags.data();
		const int moddedCount = (int)state->moddedTags.size();
		const CoatTintResult tint = !moddedCount ? CoatTagsMatch : (checkCoat || state != &pending) ?
			ApplyLoadedCoatTints(ped, moddedTags, moddedCount, !state->triedDirectTint) :
			CoatRebuildRequired;
		if (war && (state == &pending || state->refreshPending || tint == CoatRebuildRequired))
		{
			WarHooves::Stop(*state);
			state->hoovesPausedAt = now;
		}
		const bool shapeChanged = (state == &pending || state->refreshPending || tint == CoatRebuildRequired) &&
			UpdateLeanHorse(*state, false);
		if (tint == CoatRebuildRequired || shapeChanged)
			ApplyCoatTags(*state, false);
		else
		{
			if (cs->scaleFactor > 1.0f && (state == &pending || state->refreshPending || checkCoat))
				invoke<Void>(0x25ACFC650B65C538, ped, cs->scaleFactor);
			state->triedDirectTint = tint == CoatTintsChanged;
		}
		state->lastApplied = now;
		state->refreshPending = false;
		if (state == &pending) g_coatStates.push_back(std::move(pending));
	}

	UpdateStableAppearanceLock(ResetStableHorseHair(stableHorse, now));
	WarHooves::Update(now);
}

static void UpdateApocalypseMountProtection(Ped mount)
{
	constexpr int disableShockingEvents = 113;
	static Ped previous = 0;
	static DWORD model = 0;
	static bool restoreShockingEvents = false;
	if (previous != mount)
	{
		if (previous && ENTITY::DOES_ENTITY_EXIST(previous) && !ENTITY::IS_ENTITY_DEAD(previous) &&
			ENTITY::GET_ENTITY_MODEL(previous) == model)
		{
			PLAYER::_0x506CE71FB6E8CF5E(previous, 0);
			PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(previous, FALSE);
			if (restoreShockingEvents) PED::SET_PED_CONFIG_FLAG(previous, disableShockingEvents, FALSE);
		}
		previous = mount;
		if (mount)
		{
			model = ENTITY::GET_ENTITY_MODEL(mount);
			restoreShockingEvents = !PED::GET_PED_CONFIG_FLAG(mount, disableShockingEvents, TRUE);
		}
	}
	if (!mount) return;
	PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(mount, TRUE);
	PED::SET_PED_CONFIG_FLAG(mount, disableShockingEvents, TRUE);
	PLAYER::_0x506CE71FB6E8CF5E(mount, 0x7FFFFFFF);
}

static void ApplyApocalypseAlwaysCleanCalm(bool refresh, bool inStable)
{
	constexpr int fear = 1, agitation = 3;
	constexpr int disableTriggers = 49, disableAgitation = 53, disableHorseEvasion = 317, suppressHorseFlee = 360;
	static Ped active[kSlots] = {};
	const Ped player = refresh && !inStable ? PLAYER::PLAYER_PED_ID() : 0;
	const Ped mount = player && PED::IS_PED_ON_MOUNT(player) ? PED::GET_MOUNT(player) : 0;
	Ped protectedMount = 0;
	for (int slot = 0; slot < kSlots; ++slot)
	{
		const Ped horse = SlotPed(slot);
		if (refresh)
		{
			ApocalypseLook look = ApocalypseLook::Death;
			active[slot] = horse && FindApocalypseHorse(horse, nullptr, nullptr, &look) && !IsShireBonus(look) ? horse : 0;
		}
		if (!horse || active[slot] != horse || !ENTITY::DOES_ENTITY_EXIST(horse) || ENTITY::IS_ENTITY_DEAD(horse)) continue;
		if (horse == mount) protectedMount = horse;
		if (refresh) AUDIO::SET_ANIMAL_MOOD(horse, 0);
		if (!inStable) CleanApocalypseHorse(horse, refresh);
		PED::SET_PED_RESET_FLAG(horse, disableTriggers, TRUE);
		PED::SET_PED_RESET_FLAG(horse, disableAgitation, TRUE);
		PED::SET_PED_RESET_FLAG(horse, disableHorseEvasion, TRUE);
		PED::SET_PED_RESET_FLAG(horse, suppressHorseFlee, TRUE);
		PED::_0x06D26A96CA1BCA75(horse, fear, 0.0f, 0);
		PED::_0x06D26A96CA1BCA75(horse, agitation, 0.0f, 0);
	}
	if (refresh) UpdateApocalypseMountProtection(protectedMount);
}

static const char *const kBreedVariants[] = {
	"AMERICANPAINT_GREYOVERO",
	"AMERICANPAINT_OVERO",
	"AMERICANPAINT_SPLASHEDWHITE",
	"AMERICANPAINT_TOBIANO",
	"AMERICANSTANDARDBRED_BLACK",
	"AMERICANSTANDARDBRED_BUCKSKIN",
	"AMERICANSTANDARDBRED_LIGHTBUCKSKIN",
	"AMERICANSTANDARDBRED_PALOMINODAPPLE",
	"AMERICANSTANDARDBRED_SILVERTAILBUCKSKIN",
	"ANDALUSIAN_DARKBAY",
	"ANDALUSIAN_PERLINO",
	"ANDALUSIAN_ROSEGRAY",
	"APPALOOSA_BLACKSNOWFLAKE",
	"APPALOOSA_BLANKET",
	"APPALOOSA_BROWNLEOPARD",
	"APPALOOSA_FEWSPOTTED_PC",
	"APPALOOSA_LEOPARD",
	"APPALOOSA_LEOPARDBLANKET",
	"ARABIAN_BLACK",
	"ARABIAN_GREY",
	"ARABIAN_REDCHESTNUT",
	"ARABIAN_REDCHESTNUT_PC",
	"ARABIAN_ROSEGREYBAY",
	"ARABIAN_WARPEDBRINDLE_PC",
	"ARABIAN_WHITE",
	"ARDENNES_BAYROAN",
	"ARDENNES_IRONGREYROAN",
	"ARDENNES_STRAWBERRYROAN",
	"BELGIAN_BLONDCHESTNUT",
	"BELGIAN_MEALYCHESTNUT",
	"BRETON_GRULLODUN",
	"BRETON_MEALYDAPPLEBAY",
	"BRETON_REDROAN",
	"BRETON_SEALBROWN",
	"BRETON_SORREL",
	"BRETON_STEELGREY",
	"BUELL_WARVETS",
	"CRIOLLO_BAYBRINDLE",
	"CRIOLLO_BAYFRAMEOVERO",
	"CRIOLLO_BLUEROANOVERO",
	"CRIOLLO_DUN",
	"CRIOLLO_MARBLESABINO",
	"CRIOLLO_SORRELOVERO",
	"DUTCHWARMBLOOD_CHOCOLATEROAN",
	"DUTCHWARMBLOOD_SEALBROWN",
	"DUTCHWARMBLOOD_SOOTYBUCKSKIN",
	"EAGLEFLIES",
	"GANG_BILL",
	"GANG_CHARLES",
	"GANG_CHARLES_ENDLESSSUMMER",
	"GANG_DUTCH",
	"GANG_HOSEA",
	"GANG_JAVIER",
	"GANG_JOHN",
	"GANG_KAREN",
	"GANG_KIERAN",
	"GANG_LENNY",
	"GANG_MICAH",
	"GANG_SADIE",
	"GANG_SADIE_ENDLESSSUMMER",
	"GANG_SEAN",
	"GANG_TRELAWNEY",
	"GANG_UNCLE",
	"GANG_UNCLE_ENDLESSSUMMER",
	"GYPSYCOB_PALOMINOBLAGDON",
	"GYPSYCOB_PIEBALD",
	"GYPSYCOB_SKEWBALD",
	"GYPSYCOB_SPLASHEDBAY",
	"GYPSYCOB_SPLASHEDPIEBALD",
	"GYPSYCOB_WHITEBLAGDON",
	"HUNGARIANHALFBRED_DARKDAPPLEGREY",
	"HUNGARIANHALFBRED_FLAXENCHESTNUT",
	"HUNGARIANHALFBRED_LIVERCHESTNUT",
	"HUNGARIANHALFBRED_PIEBALDTOBIANO",
	"JOHN_ENDLESSSUMMER",
	"KENTUCKYSADDLE_BLACK1",
	"KENTUCKYSADDLE_BUTTERMILKBUCKSKIN_PC",
	"KENTUCKYSADDLE_CHESTNUTPINTO",
	"KENTUCKYSADDLE_GREY",
	"KENTUCKYSADDLE_SILVERBAY",
	"KLADRUBER_BLACK",
	"KLADRUBER_CREMELLO",
	"KLADRUBER_DAPPLEROSEGREY",
	"KLADRUBER_GREY",
	"KLADRUBER_SILVER",
	"KLADRUBER_WHITE",
	"MANGY_BACKUP",
	"MISSOURIFOXTROTTER_AMBERCHAMPAGNE",
	"MISSOURIFOXTROTTER_BLACKTOVERO",
	"MISSOURIFOXTROTTER_BLUEROAN",
	"MISSOURIFOXTROTTER_BUCKSKINBRINDLE",
	"MISSOURIFOXTROTTER_DAPPLEGREY",
	"MISSOURIFOXTROTTER_SABLECHAMPAGNE",
	"MISSOURIFOXTROTTER_SILVERDAPPLEPINTO",
	"MORGAN_BAY",
	"MORGAN_BAYROAN",
	"MORGAN_FLAXENCHESTNUT",
	"MORGAN_LIVERCHESTNUT_PC",
	"MORGAN_PALOMINO",
	"MURFREEBROOD_MANGE_01",
	"MURFREEBROOD_MANGE_02",
	"MURFREEBROOD_MANGE_03",
	"MUSTANG_BLACKOVERO",
	"MUSTANG_BUCKSKIN",
	"MUSTANG_CHESTNUTTOVERO",
	"MUSTANG_GOLDENDUN",
	"MUSTANG_GRULLODUN",
	"MUSTANG_REDDUNOVERO",
	"MUSTANG_TIGERSTRIPEDBAY",
	"MUSTANG_WILDBAY",
	"NOKOTA_BLUEROAN",
	"NOKOTA_REVERSEDAPPLEROAN",
	"NOKOTA_WHITEROAN",
	"NORFOLKROADSTER_BLACK",
	"NORFOLKROADSTER_DAPPLEDBUCKSKIN",
	"NORFOLKROADSTER_PIEBALDROAN",
	"NORFOLKROADSTER_ROSEGREY",
	"NORFOLKROADSTER_SPECKLEDGREY",
	"NORFOLKROADSTER_SPOTTEDTRICOLOR",
	"SHIRE_DARKBAY",
	"SHIRE_LIGHTGREY",
	"SHIRE_RAVENBLACK",
	"SUFFOLKPUNCH_REDCHESTNUT",
	"SUFFOLKPUNCH_SORREL",
	"TENNESSEEWALKER_BLACKRABICANO",
	"TENNESSEEWALKER_CHESTNUT",
	"TENNESSEEWALKER_DAPPLEBAY",
	"TENNESSEEWALKER_FLAXENROAN",
	"TENNESSEEWALKER_GOLDPALOMINO_PC",
	"TENNESSEEWALKER_MAHOGANYBAY",
	"TENNESSEEWALKER_REDROAN",
	"THOROUGHBRED_BLACKCHESTNUT",
	"THOROUGHBRED_BLOODBAY",
	"THOROUGHBRED_BRINDLE",
	"THOROUGHBRED_DAPPLEGREY",
	"THOROUGHBRED_REVERSEDAPPLEBLACK",
	"TURKOMAN_BLACK",
	"TURKOMAN_CHESTNUT",
	"TURKOMAN_DARKBAY",
	"TURKOMAN_GOLD",
	"TURKOMAN_GREY",
	"TURKOMAN_PERLINO",
	"TURKOMAN_SILVER",
	"WINTER02_01",
};

static const char *const kModelOverride[][2] = {
	{ "KENTUCKYSADDLE_BLACK1", "A_C_HORSE_KENTUCKYSADDLE_BLACK" },
	{ "MANGY_BACKUP", "A_C_HORSE_MP_MANGY_BACKUP" },
};

struct HorseName { uint32_t hash; string name; string alt; };
static vector<HorseName> g_horseNames;

static void AddHorseName(const string &name, const string &key)
{
	uint32_t h = Joaat(name.c_str());
	for (size_t i = 0; i < g_horseNames.size(); i++) if (g_horseNames[i].hash == h) return;
	const string suffix = name.compare(0, 10, "A_C_HORSE_") == 0 ? name.substr(10) : name;
	HorseName hn = { h, name, key == suffix ? string() : key };
	g_horseNames.push_back(hn);
}

static const HorseName *HorseNameOf(uint32_t model)
{
	if (g_horseNamesDirty)
	{
		g_horseNames.clear();
		for (size_t i = 0; i < sizeof(kBreedVariants) / sizeof(kBreedVariants[0]); i++)
		{
			string model = string("A_C_HORSE_") + kBreedVariants[i];
			for (size_t k = 0; k < sizeof(kModelOverride) / sizeof(kModelOverride[0]); k++)
				if (!strcmp(kBreedVariants[i], kModelOverride[k][0])) model = kModelOverride[k][1];
			AddHorseName(model, kBreedVariants[i]);
		}
		for (const auto &horse : kOnlineModels) AddHorseName(horse.name, "");
		for (size_t i = 0; i < g_customStats.size(); i++) AddHorseName("A_C_HORSE_" + g_customStats[i].breed, g_customStats[i].breed);
		g_horseNamesDirty = false;
	}
	for (size_t i = 0; i < g_horseNames.size(); i++) if (g_horseNames[i].hash == model) return &g_horseNames[i];
	return nullptr;
}

static string MountedHorseCoat(const HorseName &horse, const string &variant)
{
	if (const char *key = CoatLabelFor(horse.name)) return key;
	if (variant == "MANGY_BACKUP") return string();

	static const char *const exceptions[][2] = {
		{ "BUELL_WARVETS", "CHEMGOLD" },
		{ "EAGLEFLIES", "SPLASHWHITE" },
		{ "GANG_BILL", "BROWNR" },
		{ "GANG_CHARLES", "GREYSNOWCAPSPOTTED" },
		{ "GANG_CHARLES_ENDLESSSUMMER", "GREYROANSABINO" },
		{ "GANG_DUTCH", "ALBINO" },
		{ "GANG_HOSEA", "SILVER" },
		{ "GANG_JAVIER", "GREYOVERO" },
		{ "GANG_JOHN", "SILVERDARKBAY" },
		{ "GANG_KAREN", "SMOKYBLACK" },
		{ "GANG_KIERAN", "FLAXR" },
		{ "GANG_LENNY", "LIGHTPALOMINO" },
		{ "GANG_MICAH", "BLACK" },
		{ "GANG_SADIE", "GOLDDAP" },
		{ "GANG_SADIE_ENDLESSSUMMER", "DARKBAYROAN" },
		{ "GANG_SEAN", "SILVERTAILBUCKSKIN" },
		{ "GANG_TRELAWNEY", "BRLEOP" },
		{ "GANG_UNCLE", "SABINO" },
		{ "GANG_UNCLE_ENDLESSSUMMER", "FEWSPOTBUCKSKIN" },
		{ "JOHN_ENDLESSSUMMER", "SEALBR" },
		{ "MURFREEBROOD_MANGE_01", "BLANKET" },
		{ "MURFREEBROOD_MANGE_02", "BLUER" },
		{ "MURFREEBROOD_MANGE_03", "BLACKRAB" },
		{ "WINTER02_01", "SILVERBAY" },
	};
	for (const auto &item : exceptions)
		if (variant == item[0]) return string("COAT_") + item[1];

	const size_t separator = variant.find('_');
	if (separator == string::npos) return string();
	string coat = variant.substr(separator + 1);
	if (coat.size() > 3 && coat.compare(coat.size() - 3, 3, "_PC") == 0) coat.resize(coat.size() - 3);
	static const char *const abbreviations[][2] = {
		{ "AMBERCHAMPAGNE", "AMBCHA" }, { "BAYROAN", "BAYR" },
		{ "BLACK1", "BLACK" }, { "BLACKRABICANO", "BLACKRAB" },
		{ "BLONDCHESTNUT", "BLONDCH" }, { "BLOODBAY", "BLBAY" },
		{ "BLUEROAN", "BLUER" }, { "BROWNLEOPARD", "BRLEOP" },
		{ "CHESTNUT", "CH" }, { "CHESTNUTPINTO", "CHPIN" },
		{ "CHOCOLATEROAN", "CHOCR" }, { "DAPPLEBAY", "DAPBAY" },
		{ "DAPPLEGREY", "DAPGREY" }, { "DARKDAPPLEGREY", "DAPDARKGREY" },
		{ "FLAXENCHESTNUT", "FLAXCH" }, { "FLAXENROAN", "FLAXR" },
		{ "GRULLODUN", "GRULDUN" }, { "IRONGREYROAN", "IRONGREYR" },
		{ "LEOPARD", "LEOP" }, { "LEOPARDBLANKET", "LEOPBLANKET" },
		{ "LIGHTGREY", "LGREY" }, { "LIVERCHESTNUT", "LIVERCH" },
		{ "MAHOGANYBAY", "MAHBAY" }, { "MEALYCHESTNUT", "MEALYCH" },
		{ "PALOMINO", "PAL" }, { "PALOMINODAPPLE", "PALDAP" },
		{ "PIEBALDTOBIANO", "PIETOB" }, { "RAVENBLACK", "RAVBLACK" },
		{ "REDCHESTNUT", "REDCH" }, { "REDROAN", "REDR" },
		{ "REVERSEDAPPLEBLACK", "REVDAPBLACK" }, { "REVERSEDAPPLEROAN", "REVDAPR" },
		{ "ROSEGRAY", "ROSEGREY" }, { "SEALBROWN", "SEALBR" },
		{ "SILVERDAPPLEPINTO", "SILVERDAPPINT" }, { "SPLASHEDWHITE", "SPLASHWHITE" },
		{ "STRAWBERRYROAN", "STRAWR" }, { "TIGERSTRIPEDBAY", "TIGSTRBAY" },
		{ "TOBIANO", "TOB" }, { "WHITEROAN", "WHITER" },
	};
	for (const auto &item : abbreviations)
		if (coat == item[0]) return string("COAT_") + item[1];
	return "COAT_" + coat;
}

F2Menu::Preview F2Menu::ReadPreview(string model)
{
	for (auto &ch : model) ch = char(toupper(static_cast<unsigned char>(ch)));
	const auto hash = Joaat(model.c_str());
	const auto *horse = HorseNameOf(hash);
	Preview result;
	if (!CustomStatsFor(model, horse ? horse->alt : string(), result.values))
	{
		if (const auto *st = StatsFor(model))
		{
			result.values[0] = st->health;
			result.values[1] = st->stamina;
			result.values[2] = st->speed;
			result.values[3] = st->acc;
		}
		else
		{
			constexpr int attrs[] = {0, 1, 5, 6};
			for (int i = 0; i < 4; ++i)
				result.values[i] = (std::max)(1, (std::min)(10, 1 + int(ATTRIBUTE::_0x958DD43D41F89A47(hash, attrs[i]))));
		}
	}
	const int agility = int(ATTRIBUTE::_0x958DD43D41F89A47(hash, 4));
	if (agility == 7) result.handling = LocalizedMenuTitle("HORSE_HANDLING_ELITE", "Elite");
	else if (agility == 5) result.handling = LocalizedMenuTitle("HORSE_HANDLING_RACE", "Race");
	else if (agility == 1) result.handling = LocalizedMenuTitle("HORSE_HANDLING_HEAVY", "Heavy");
	else result.handling = LocalizedMenuTitle("HORSE_HANDLING_STANDARD", "Standard");
	if (horse && model.size() > 10)
	{
		const string variant = horse->alt.empty() ? model.substr(10) : horse->alt;
		const string label = MountedHorseCoat(*horse, variant);
		if (!label.empty()) result.coat = LocalizedMenuTitle(label.c_str(), "");
	}
	return result;
}

static void ShowMountedHorseOnReveal(DWORD now)
{
	static const Hash reveal = Joaat("INPUT_REVEAL_HUD");
	static constexpr DWORD durationMs = 4000;
	static DWORD lastShown = 0;
	if (!CONTROLS::IS_CONTROL_JUST_PRESSED(0, (int)reveal) ||
		(lastShown && now - lastShown < durationMs) || !PLAYER::IS_PLAYER_CONTROL_ON(PLAYER::PLAYER_ID())) return;
	const Ped rider = PLAYER::PLAYER_PED_ID();
	if (!ENTITY::DOES_ENTITY_EXIST(rider) || !PED::IS_PED_ON_MOUNT(rider)) return;
	const Ped mount = PED::GET_MOUNT(rider);
	if (!ENTITY::DOES_ENTITY_EXIST(mount) || ENTITY::IS_ENTITY_DEAD(mount)) return;
	const HorseName *horse = HorseNameOf(ENTITY::GET_ENTITY_MODEL(mount));
	if (!horse || horse->name.size() <= 10) return;
	const string variant = horse->alt.empty() ? horse->name.substr(10) : horse->alt;
	static string breed, coat;
	coat = MountedHorseCoat(*horse, variant);
	if (coat.empty() || !invoke<BOOL>(0x73C258C68D6F55B6ull, coat.c_str())) return;
	breed = BreedKey(variant);
	if (!invoke<BOOL>(0x73C258C68D6F55B6ull, breed.c_str()))
	{
		breed = "BREED_" + BreedSuffix(variant);
		if (!invoke<BOOL>(0x73C258C68D6F55B6ull, breed.c_str())) return;
	}

	uint64_t options[13] = {};
	uint64_t message[8] = {};
	options[0] = durationMs;
	message[1] = reinterpret_cast<uintptr_t>(breed.c_str());
	message[2] = reinterpret_cast<uintptr_t>(coat.c_str());
	message[4] = Joaat("HUD_TOASTS");
	message[5] = Joaat("TOAST_HORSE_BOND");
	message[7] = 1;
	invoke<int>(0x26E87218390E6729ull, options, message, TRUE, TRUE);
	lastShown = now;
}

static void ApplyOnlineStats(bool shop)
{
	static DWORD last = 0;
	DWORD now = GetTickCount();
	if (now - last < (shop ? 150u : 500u))
	{
		const Ped player = PLAYER::PLAYER_PED_ID();
		if (ENTITY::DOES_ENTITY_EXIST(player)) TrackOwnedHorses(player);
		return;
	}
	last = now;

	for (size_t i = 0; i < g_perfectHorseOriginalStats.size();)
	{
		const PerfectHorseOriginalStats &stats = g_perfectHorseOriginalStats[i];
		if (g_perfectHorses == 0 || !ENTITY::DOES_ENTITY_EXIST(stats.horse) ||
			ENTITY::GET_ENTITY_MODEL(stats.horse) != stats.model || !FindApocalypseHorse(stats.horse))
			RestorePerfectHorseStats(stats.horse);
		else
			i++;
	}

	Ped candidates[64];
	const int count = CollectHorseCandidates(candidates);
	for (int i = 0; i < count; i++)
	{
		Ped ped = candidates[i];
		if (!ENTITY::DOES_ENTITY_EXIST(ped) || ENTITY::IS_ENTITY_DEAD(ped)) continue;
		if (ApplyPerfectHorseStats(ped)) continue;
		const uint32_t model = (uint32_t)ENTITY::GET_ENTITY_MODEL(ped);
		const int d = HorseDonor(model);
		const bool disguised = d >= 0 && g_map[d].valid && DonorHeld(d);
		if (disguised && !shop) continue;
		const uint32_t statModel = disguised ? g_map[d].realModel : model;

		const HorseName *hn = HorseNameOf(statModel);
		if (!hn) continue;

		const OnlineModel *om = FindOnline(statModel);
		int stat[4];
		if (!CustomStatsFor(hn->name, hn->alt, stat))
		{
			const HorseStat *st = om ? StatsFor(hn->name) : nullptr;
			if (!st) continue;
			stat[0] = st->health; stat[1] = st->stamina; stat[2] = st->speed; stat[3] = st->acc;
		}
		static const int attr[4] = { 0, 1, 5, 6 };
		const int want[4] = { stat[0] - 1, stat[1] - 1, stat[2] - 1, stat[3] - 1 };
		int cur[4]; bool diff = false;
		for (int k = 0; k < 4; k++)
		{
			cur[k] = invoke<int>(0x147149F2E909323Cull, ped, attr[k]);
			if (cur[k] != want[k]) diff = true;
		}
		if (!diff) continue;
		for (int k = 0; k < 4; k++)
			if (cur[k] != want[k]) invoke<Void>(0x5DA12E025D47D4E5ull, ped, attr[k], want[k]);
	}
}

static void UpdateApocalypseStableStats(bool inStable)
{
	static const char *const keys[2][3] = {
		{ "HorseSpeedValue", "HorseSpeedCapacityValue", "HorseSpeedEquipmentValue" },
		{ "HorseAccValue", "HorseAccCapacityValue", "HorseAccEquipmentValue" },
	};
	static Any previousScene = 0;
	static Ped previousHorse = 0;
	static int original[2][3] = {};
	static int applied[2][3] = {};
	static bool showingBonus[2] = {};

	const Any scene = inStable ? FindSceneContainer() : 0;
	const int slot = scene ? GetSelectedStableSlot() : -1;
	const Ped horse = SlotPed(slot);
	if (scene != previousScene || horse != previousHorse)
	{
		previousScene = scene;
		previousHorse = horse;
		showingBonus[0] = showingBonus[1] = false;
	}

	if (horse == 0 || !scene) return;
	const bool eligible = g_perfectHorses != 0 && FindApocalypseHorse(horse);

	for (int stat = 0; stat < 2; stat++)
	{
		if (!eligible && !showingBonus[stat]) continue;
		int current[3];
		for (int field = 0; field < 3; field++)
			current[field] = DbReadInt(scene, keys[stat][field]);

		if (current[0] < 1 || current[0] > 10 || current[1] < current[0] || current[1] > 10 ||
			current[2] < 0 || current[2] > 1000) continue;

		int values[3];
		if (eligible)
		{
			for (int field = 0; field < 3; field++)
				if (!showingBonus[stat] || current[field] != applied[stat][field])
					original[stat][field] = current[field];

			const int base = (int)ATTRIBUTE::_0x147149F2E909323C(horse, 5 + stat) + 1;
			values[0] = base < 1 ? 1 : (base > 10 ? 10 : base);
			const int capacity = values[0] + (stat == 0 ? 3 : 2);
			values[1] = capacity > 10 ? 10 : capacity;
			const int equipment = original[stat][2] + (values[0] - original[stat][0]) * 100;
			values[2] = original[stat][2] == 0 || equipment < 0 ? 0 : (equipment > 1000 ? 1000 : equipment);
		}
		else
		{
			for (int field = 0; field < 3; field++)
				values[field] = current[field] == applied[stat][field] ? original[stat][field] : current[field];
		}

		for (int field = 0; field < 3; field++)
		{
			if (current[field] != values[field])
				invoke<Void>(0x9EFA98238BA08FC4ull, scene, keys[stat][field], values[field]);
			applied[stat][field] = values[field];
		}
		showingBonus[stat] = eligible;
	}
}

namespace FunctionalBandana
{
	constexpr Hash item = joaat_hash("KIT_BANDANA");
	constexpr Hash raised = joaat_hash("MASK_UP");
	constexpr Hash lowered = joaat_hash("BASE");

	enum class Hand { None, Right, Left, Both, Context };

	static Hand ConsumptionHand(Hash action)
	{
		switch (action)
		{
		case joaat_hash("DRINK_BOTTLE_CYLINDER_D1-55_H18_NECK_A8_B1-8_QUICK_LEFT_HAND"):
		case joaat_hash("DRINK_BOTTLE_OVAL_L5-5W9-5H10_NECK_A6_B2-5_QUICK_LEFT_HAND"):
		case joaat_hash("DRINK_BOTTLE_OVAL_L6-5W12H9-5_NECK_A12-5_B4_QUICK_LEFT_HAND"):
		case joaat_hash("DRINK_BOTTLE_RECTANGLE_L4-8_W9-5_H13_NECK_A12-5_B2-8_QUICK_LEFT_HAND"):
		case joaat_hash("EAT_CANNED_FOOD_CYLINDER@D8-2_H10-5_QUICK_LEFT"):
		case joaat_hash("EAT_MULTI_BITE_FOOD_PINCH_ROD_D2-5_H19_CARROT_QUICK_BITES_LEFT_HAND"):
		case joaat_hash("EAT_MULTI_BITE_FOOD_SPHERE_D8-2_FRUIT_QUICK_BITES_LEFT_HAND"):
		case joaat_hash("EAT_MULTI_BITE_FOOD_SPHERE_D8-2_SANDWICH_QUICK_LEFT_HAND"):
		case joaat_hash("EAT_MULTI_BITE_FOOD_WEDGE_A4-2_B0-75_W8_H9-4_CHEESE_QUICK_BITES_LEFT_HAND"):
		case joaat_hash("QUICK_SMOKE_CIGARETTE_LEFT_HAND"):
		case joaat_hash("QUICK_SMOKE_CIGAR_LEFT_HAND"):
		case joaat_hash("USE_HANDFULL_SATCHEL_LEFT_HAND_QUICK"):
		case joaat_hash("USE_LARGE_BOTTLE_COMBAT_BOTTLE_OVAL_L5-5W9-5H10_NECK_A6_B2-5_LEFT_HAND"):
		case joaat_hash("USE_LARGE_BOTTLE_COMBAT_BOTTLE_OVAL_L6-5W12H9-5_NECK_A12-5_B4_LEFT_HAND"):
		case joaat_hash("USE_LARGE_BOTTLE_COMBAT_LEFT_HAND"):
		case joaat_hash("USE_LARGE_BOTTLE_QUICK_LEFT_HAND"):
		case joaat_hash("USE_TONIC_POTENT_SATCHEL_LEFT_HAND_QUICK"):
		case joaat_hash("USE_TONIC_SATCHEL_LEFT_HAND_QUICK"):
			return Hand::Left;
		case joaat_hash("DRINK_BOTTLE_CYLINDER_D1-55_H18_NECK_A8_B1-8_QUICK_RIFLE"):
		case joaat_hash("DRINK_BOTTLE_OVAL_L5-5W9-5H10_NECK_A6_B2-5_QUICK_RIFLE"):
		case joaat_hash("DRINK_BOTTLE_OVAL_L6-5W12H9-5_NECK_A12-5_B4_QUICK_RIFLE"):
		case joaat_hash("DRINK_BOTTLE_RECTANGLE_L4-8_W9-5_H13_NECK_A12-5_B2-8_QUICK_RIFLE"):
		case joaat_hash("EAT_CANNED_FOOD_CYLINDER@D8-2_H10-5_QUICK_LEFT_RIFLE"):
		case joaat_hash("EAT_MULTI_BITE_FOOD_PINCH_ROD_D2-5_H19_CARROT_QUICK_BITES_LEFT_HAND_RIFLE"):
		case joaat_hash("EAT_MULTI_BITE_FOOD_SPHERE_D8-2_FRUIT_QUICK_BITES_LEFT_HAND_RIFLE"):
		case joaat_hash("EAT_MULTI_BITE_FOOD_SPHERE_D8-2_SANDWICH_QUICK_LEFT_HAND_RIFLE"):
		case joaat_hash("EAT_MULTI_BITE_FOOD_WEDGE_A4-2_B0-75_W8_H9-4_CHEESE_QUICK_BITES_LEFT_HAND_RIFLE"):
		case joaat_hash("QUICK_SMOKE_CIGARETTE_RIFLE"):
		case joaat_hash("QUICK_SMOKE_CIGAR_RIFLE"):
		case joaat_hash("USE_HANDFULL_SATCHEL_RIFLE_QUICK"):
		case joaat_hash("USE_LARGE_BOTTLE_COMBAT_BOTTLE_OVAL_L5-5W9-5H10_NECK_A6_B2-5_RIFLE"):
		case joaat_hash("USE_LARGE_BOTTLE_COMBAT_BOTTLE_OVAL_L6-5W12H9-5_NECK_A12-5_B4_RIFLE"):
		case joaat_hash("USE_LARGE_BOTTLE_COMBAT_RIFLE"):
		case joaat_hash("USE_LARGE_BOTTLE_QUICK_RIFLE"):
		case joaat_hash("USE_TONIC_POTENT_SATCHEL_RIFLE_QUICK"):
		case joaat_hash("USE_TONIC_SATCHEL_RIFLE_QUICK"):
			return Hand::Both;
		case joaat_hash("DRINK_BOTTLE_CYLINDER_D1-55_H18_NECK_A8_B1-8_QUICK_RIGHT_HAND"):
		case joaat_hash("DRINK_BOTTLE_OVAL_L5-5W9-5H10_NECK_A6_B2-5_QUICK_RIGHT_HAND"):
		case joaat_hash("DRINK_BOTTLE_OVAL_L6-5W12H9-5_NECK_A12-5_B4_QUICK_RIGHT_HAND"):
		case joaat_hash("DRINK_BOTTLE_RECTANGLE_L4-8_W9-5_H13_NECK_A12-5_B2-8_QUICK_RIGHT_HAND"):
		case joaat_hash("EAT_CANNED_FOOD_CYLINDER@D8-2_H10-5_QUICK_RIGHT"):
		case joaat_hash("EAT_MULTI_BITE_FOOD_PINCH_ROD_D2-5_H19_CARROT_QUICK_BITES_RIGHT_HAND"):
		case joaat_hash("EAT_MULTI_BITE_FOOD_SPHERE_D8-2_FRUIT_QUICK_BITES_RIGHT_HAND"):
		case joaat_hash("EAT_MULTI_BITE_FOOD_SPHERE_D8-2_SANDWICH_QUICK_RIGHT_HAND"):
		case joaat_hash("EAT_MULTI_BITE_FOOD_WEDGE_A4-2_B0-75_W8_H9-4_CHEESE_QUICK_BITES_RIGHT_HAND"):
		case joaat_hash("QUICK_SMOKE_CIGARETTE_RIGHT_HAND"):
		case joaat_hash("QUICK_SMOKE_CIGAR_RIGHT_HAND"):
		case joaat_hash("USE_HANDFULL_SATCHEL_UNARMED_QUICK"):
		case joaat_hash("USE_LARGE_BOTTLE_COMBAT_BOTTLE_OVAL_L5-5W9-5H10_NECK_A6_B2-5_RIGHT_HAND"):
		case joaat_hash("USE_LARGE_BOTTLE_COMBAT_BOTTLE_OVAL_L6-5W12H9-5_NECK_A12-5_B4_RIGHT_HAND"):
		case joaat_hash("USE_LARGE_BOTTLE_COMBAT_RIGHT_HAND"):
		case joaat_hash("USE_LARGE_BOTTLE_QUICK_RIGHT_HAND"):
		case joaat_hash("USE_TONIC_POTENT_SATCHEL_UNARMED_QUICK"):
		case joaat_hash("USE_TONIC_SATCHEL_UNARMED_QUICK"):
			return Hand::Right;
		case joaat_hash("DRINK_BOTTLE@BOTTLE_CYLINDER_D1-3_H30-5_NECK_A13_B2-5_CHUG_A"):
		case joaat_hash("DRINK_BOTTLE@BOTTLE_CYLINDER_D1-3_H30-5_NECK_A13_B2-5_CHUG_B"):
		case joaat_hash("DRINK_BOTTLE@BOTTLE_CYLINDER_D1-3_H30-5_NECK_A13_B2-5_CHUG_C"):
		case joaat_hash("DRINK_BOTTLE@BOTTLE_CYLINDER_D1-3_H30-5_NECK_A13_B2-5_CHUG_TRANS"):
		case joaat_hash("DRINK_BOTTLE@BOTTLE_CYLINDER_D1-3_H30-5_NECK_A13_B2-5_TABLE_CHUG_A"):
		case joaat_hash("DRINK_BOTTLE@BOTTLE_CYLINDER_D1-3_H30-5_NECK_A13_B2-5_TABLE_CHUG_TRANS"):
		case joaat_hash("DRINK_BOTTLE@BOTTLE_CYLINDER_D1-55_H18_NECK_A8_B1-8_CHUG_A"):
		case joaat_hash("DRINK_BOTTLE@BOTTLE_CYLINDER_D1-55_H18_NECK_A8_B1-8_CHUG_B"):
		case joaat_hash("DRINK_BOTTLE@BOTTLE_CYLINDER_D1-55_H18_NECK_A8_B1-8_CHUG_C"):
		case joaat_hash("DRINK_BOTTLE@BOTTLE_CYLINDER_D1-55_H18_NECK_A8_B1-8_CHUG_TRANS"):
		case joaat_hash("DRINK_BOTTLE@BOTTLE_CYLINDER_D1-55_H18_NECK_A8_B1-8_TABLE_CHUG_A"):
		case joaat_hash("DRINK_BOTTLE@BOTTLE_CYLINDER_D1-55_H18_NECK_A8_B1-8_TABLE_CHUG_TRANS"):
		case joaat_hash("DRINK_CHAMPAGNE_DRINK"):
		case joaat_hash("DRINK_COFFEE_DRINK"):
		case joaat_hash("EAT_STEW_BOWL_CHAIR_EAT_FINISH_DISCARD"):
		case joaat_hash("EAT_STEW_BOWL_CHAIR_EAT_FINISH_DISCARD_AUTO"):
		case joaat_hash("EAT_STEW_BOWL_CHAIR_EAT_TRANS"):
		case joaat_hash("EAT_STEW_BOWL_EAT_FINISH_DISCARD"):
		case joaat_hash("EAT_STEW_BOWL_EAT_FINISH_DISCARD_AUTO"):
		case joaat_hash("EAT_STEW_BOWL_EAT_TRANS"):
		case joaat_hash("EAT_STEW_BOWL_TABLE_EAT_FINISH_HOLD"):
		case joaat_hash("EAT_STEW_BOWL_TABLE_EAT_TRANS"):
			return Hand::Context;
		default:
			return Hand::None;
		}
	}

	static Hash Gesture(Hand hand, bool up)
	{
		switch (hand)
		{
		case Hand::Right:
			return up ? joaat_hash("BANDANA_ON_RIGHT_HAND") : joaat_hash("BANDANA_OFF_RIGHT_HAND");
		case Hand::Left:
			return up ? joaat_hash("BANDANA_ON_LEFT_HAND") : joaat_hash("BANDANA_OFF_LEFT_HAND");
		case Hand::Both:
			return up ? joaat_hash("BANDANA_ON_LEFT_HAND_RIFLE") : joaat_hash("BANDANA_OFF_LEFT_HAND_RIFLE");
		default:
			return 0;
		}
	}

	enum class Phase { Skip, Identifying, Lowering, Releasing, Consuming, Raising, Checking };

	static struct
	{
		Ped owner;
		Hash model;
		int bandanaIndex;
		Hash held;
		Hash original;
		Hash gesture;
		Entity prop;
		Hash propModel;
		bool hidden;
		Phase phase;
		DWORD lastUse;
		DWORD started;
		DWORD liftAt;
		bool consumed;
		bool retried;
	} use = {};

	static Hash PositionAt(Ped ped, int index)
	{
		Any status[2] = {}, state[2] = {};
		if (PED::_0x77BA37622E22023B(ped, index, FALSE, status, state) != item) return 0;
		return state[0] ? state[0] : lowered;
	}

	static Hash Position(Ped ped)
	{
		const int count = (int)PED::_0x90403E8107B60E81(ped);
		if (count <= 0 || count >= 100) return 0;
		if (use.bandanaIndex >= count) use.bandanaIndex = 0;
		if (Hash position = PositionAt(ped, use.bandanaIndex)) return position;
		for (int i = 0; i < count; ++i)
		{
			if (i == use.bandanaIndex) continue;
			if (Hash position = PositionAt(ped, i))
			{
				use.bandanaIndex = i;
				return position;
			}
		}
		return 0;
	}

	static void RememberProp(Ped ped)
	{
		Entity prop = (Entity)AI::_0x05A0100EA714DB68(ped, joaat_hash("PRIMARYITEM"));
		if (!prop) prop = (Entity)AI::_0x05A0100EA714DB68(ped, 0);
		if (!prop || !ENTITY::DOES_ENTITY_EXIST(prop) || ENTITY::GET_ENTITY_TYPE(prop) != 3 ||
			!ENTITY::IS_ENTITY_ATTACHED_TO_ENTITY(prop, ped)) return;
		use.prop = prop;
		use.propModel = ENTITY::GET_ENTITY_MODEL(prop);
	}

	static bool SameProp()
	{
		return use.prop && ENTITY::DOES_ENTITY_EXIST(use.prop) && ENTITY::GET_ENTITY_MODEL(use.prop) == use.propModel;
	}

	static void ReleaseProp()
	{
		if (use.hidden && SameProp() && !ENTITY::IS_ENTITY_VISIBLE(use.prop))
			ENTITY::SET_ENTITY_VISIBLE(use.prop, TRUE);
		use.prop = 0;
		use.hidden = false;
	}

	static void Reset()
	{
		ReleaseProp();
		use = {};
	}

	static bool StillWorn(Hash position)
	{
		if (position) return true;
		constexpr int neckwear = 1946054 + 1497 + 2 + 12 * 3;
		uint32_t equipped = 0, state = 0;
		return RdG(neckwear, equipped) && equipped == item &&
			RdG(neckwear + 1, state) && state == raised;
	}

	static void SetPosition(Ped ped, Hash position, bool animate = false)
	{
		if (position == raised && !animate)
			PED::_0xD3A7B003ED343FD9(ped, item, FALSE, FALSE, FALSE);
		PED::_0x66B957AAC2EAAEAB(ped, item, position, 0, FALSE, 1);
		PED::_0xAAB86462966168CE(ped, FALSE);
		PED::_0xCC8CA3E88256E58F(ped, FALSE, TRUE, TRUE, TRUE, FALSE);
		if (animate) PED::_0x2208438012482A1A(ped, FALSE, FALSE);
	}

	static bool Ready(Ped ped)
	{
		return PED::_0xA0BC8FAED8CFEB3C(ped) && !PED::IS_PED_RAGDOLL(ped) && !PED::IS_PED_FALLING(ped);
	}

	static void Restore(Ped ped, DWORD now, bool animate = false)
	{
		const Hash position = Position(ped);
		if (!StillWorn(position)) { Reset(); return; }
		if (position != raised) SetPosition(ped, raised, animate && position == lowered);
		use.phase = Phase::Checking;
		use.started = now;
	}

	static void ChangeState(Ped ped, Hash state, Phase phase, DWORD now)
	{
		use.phase = phase;
		use.started = now;
		use.gesture = state;
		AI::_0xB35370D5353995CB(ped, state, 0.25f);
	}

	static void BeginUse(Ped ped, Hash action, Hash held, Hand hand, DWORD now)
	{
		const Hash down = Gesture(hand, false);
		if (down && !held && use.phase != Phase::Identifying)
		{
			use.phase = Phase::Identifying;
			use.started = now;
			return;
		}
		use.original = action;
		use.held = held;
		use.lastUse = now;
		use.retried = false;
		use.consumed = false;
		use.gesture = 0;
		if (down && held && !PED::IS_PED_USING_ANY_SCENARIO(ped) &&
			!PED::IS_PED_SWIMMING(ped) && !PED::IS_PED_CLIMBING(ped) &&
			!ENTITY::HAS_ANIM_EVENT_FIRED(ped, 0x1A602839u))
			ChangeState(ped, down, Phase::Lowering, now);
		else
		{
			SetPosition(ped, lowered);
			use.phase = Phase::Consuming;
		}
	}

	static void Tick(Ped ped)
	{
		if (!g_functionalBandana && !use.owner) return;
		if (!ped || (use.owner && use.owner != ped))
		{
			Reset();
			return;
		}

		const bool interacting = AI::_0xEC7E480FF8BD0BED(ped);
		if (!interacting && !use.owner) return;
		const Hash action = interacting ? AI::_0x6AA3DCA2C6F5EB6D(ped) : 0;
		const Hand hand = action ? ConsumptionHand(action) : Hand::None;
		const bool consuming = hand != Hand::None;
		if (!consuming && (!use.owner || use.phase == Phase::Skip))
		{
			if (use.owner) Reset();
			return;
		}
		if (ENTITY::IS_ENTITY_DEAD(ped) || DLC2::GET_IS_LOADING_SCREEN_ACTIVE() ||
			NETWORK::NETWORK_IS_SESSION_ACTIVE() ||
			(use.owner && ENTITY::GET_ENTITY_MODEL(ped) != use.model))
		{
			Reset();
			return;
		}

		const Hash held = interacting ? AI::_0x804425C4BBD00883(ped) : 0;
		if (held == item) { Reset(); return; }
		if (use.owner && use.phase == Phase::Skip) return;
		if (!use.owner)
		{
			if (!Ready(ped)) return;
			use.owner = ped;
			use.model = ENTITY::GET_ENTITY_MODEL(ped);
			if (Position(ped) == raised) BeginUse(ped, action, held, hand, GAMEPLAY::GET_GAME_TIMER());
			return;
		}

		const DWORD now = GAMEPLAY::GET_GAME_TIMER();
		const DWORD elapsed = now - use.started;
		if (use.phase == Phase::Identifying)
		{
			if (!consuming || !g_functionalBandana || !Ready(ped)) { Reset(); return; }
			if (!held && elapsed < 100) return;
			if (Position(ped) != raised) { Reset(); return; }
			BeginUse(ped, action, held, hand, now);
			return;
		}

		const bool same = interacting && held == use.held;
		const bool inGesture = same && use.gesture && action == use.gesture;
		if (use.prop && inGesture && g_functionalBandana)
		{
			if (!use.hidden && SameProp() && ENTITY::IS_ENTITY_ATTACHED_TO_ENTITY(use.prop, ped) &&
				ENTITY::IS_ENTITY_VISIBLE(use.prop))
			{
				ENTITY::SET_ENTITY_VISIBLE(use.prop, FALSE);
				use.hidden = true;
			}
		}
		else if (use.prop && use.phase == Phase::Checking)
			ReleaseProp();
		if (use.phase == Phase::Lowering || use.phase == Phase::Releasing)
		{
			if (inGesture)
			{
				if (g_functionalBandana && use.phase == Phase::Lowering)
				{
					if (elapsed < 970 && !ENTITY::HAS_ANIM_EVENT_FIRED(ped, 0x31016A90u)) return;
					if (Ready(ped) && Position(ped) == raised)
					{
						SetPosition(ped, lowered, true);
						use.phase = Phase::Releasing;
						use.started = now;
						return;
					}
				}
				if (g_functionalBandana && use.phase == Phase::Releasing && elapsed < 170) return;
				AI::_0xB35370D5353995CB(ped, use.original, 0.25f);
				if (use.phase == Phase::Lowering) { use.phase = Phase::Skip; return; }
				use.phase = Phase::Consuming;
				use.lastUse = now;
				return;
			}
			if (use.phase == Phase::Lowering)
			{
				if (same && !action && elapsed < 350) return;
				if (!consuming || !Ready(ped) || !g_functionalBandana) { Reset(); return; }
				if (same && action == use.original && elapsed < 350 &&
					!ENTITY::HAS_ANIM_EVENT_FIRED(ped, 0x1A602839u)) return;
				if (Position(ped) != raised) { Reset(); return; }
				SetPosition(ped, lowered);
			}
			use.phase = Phase::Consuming;
			use.lastUse = now;
		}
		if (use.phase == Phase::Raising)
		{
			if (inGesture && g_functionalBandana)
			{
				if (elapsed < 850)
				{
					if (!use.liftAt)
					{
						if (!ENTITY::HAS_ANIM_EVENT_FIRED(ped, 0x31016A90u)) return;
						use.liftAt = elapsed + 90;
					}
					if (elapsed < use.liftAt) return;
				}
				if (Ready(ped)) { Restore(ped, now, true); return; }
			}
			if (same && (action == use.original || !action) && elapsed < 350 && g_functionalBandana) return;
			ReleaseProp();
			use.gesture = 0;
			use.phase = Phase::Consuming;
		}
		if (use.phase == Phase::Checking)
		{
			if (consuming && g_functionalBandana)
			{
				if (!Ready(ped)) return;
				if (Position(ped) == raised) BeginUse(ped, action, held, hand, now);
				else use.phase = Phase::Consuming;
				return;
			}
			if (elapsed < 350 || (inGesture && elapsed < 1600)) return;
			const Hash position = !use.retried && Ready(ped) ? Position(ped) : raised;
			if (position != raised && StillWorn(position))
			{
				SetPosition(ped, raised);
				use.retried = true;
				use.started = now;
				return;
			}
			Reset();
			return;
		}
		if (consuming && g_functionalBandana)
		{
			use.lastUse = now;
			if (!same || action != use.original)
			{
				use.original = action;
				use.held = held;
				use.consumed = false;
				use.gesture = 0;
			}
			if (use.gesture)
			{
				if (!use.consumed && ENTITY::HAS_ANIM_EVENT_FIRED(ped, 0x1A602839u)) use.consumed = true;
				if (use.consumed && ENTITY::HAS_ANIM_EVENT_FIRED(ped, 0x067196C6u) && Ready(ped) && StillWorn(Position(ped)))
				{
					RememberProp(ped);
					use.liftAt = 0;
					ChangeState(ped, Gesture(hand, true), Phase::Raising, now);
				}
			}
			return;
		}
		const DWORD idle = now - use.lastUse;
		if (idle >= 3500) { Reset(); return; }
		if (g_functionalBandana && (idle < 180 || (inGesture && idle < 1200))) return;
		if (Ready(ped)) Restore(ped, now);
	}
}

namespace LockdownReturn
{
	constexpr int origin = 40 + 9 + 7;
	constexpr int districtFlags = 40 + 431 + 1;
	constexpr int townFlags = 23118 + 1;
	constexpr uint32_t locked = 1u << 25;

	struct Change
	{
		int index;
		uint32_t mask, before, after;
	};
	static Change changes[5] = {};
	static int count = 0;
	static uint32_t owner = 0;

	static void Restore()
	{
		uint32_t thread = 0;
		if (!count) return;
		if (!RdG(24, thread)) return;
		while (count)
		{
			const auto &c = changes[--count];
			uint32_t value = 0;
			if (thread == owner && RdG(c.index, value) && (value & c.mask) == c.after)
				WrG(c.index, (value & ~c.mask) | c.before);
		}
	}

	static bool ChangeField(int index, uint32_t mask, uint32_t bits)
	{
		uint32_t value = 0;
		if (!RdG(index, value)) return false;
		if ((value & mask) == bits) return true;
		if (count >= int(sizeof(changes) / sizeof(changes[0])) || !WrG(index, (value & ~mask) | bits)) return false;
		changes[count++] = { index, mask, value & mask, bits };
		return true;
	}

	struct ReturnState
	{
		uint32_t thread, phase, model;
		Vector3 target;
		bool captured, selecting, restricted, pending, death;
	};
	static ReturnState load = {};

	static bool ReadCoord(int index, float &value)
	{
		uint32_t bits = 0;
		if (!RdG(index, bits)) return false;
		memcpy(&value, &bits, sizeof(value));
		return std::isfinite(value);
	}

	static bool Valid(const Vector3 &p)
	{
		return (p.x || p.y) && fabsf(p.x) <= 9000.0f && fabsf(p.y) <= 10000.0f && p.z >= -250.0f && p.z <= 2000.0f;
	}

	static int District(const Vector3 &p)
	{
		switch (ZONE::_0x43AD8FC02B429D33(p.x, p.y, p.z, 10))
		{
		case joaat_hash("GREATPLAINS"): return 4;
		case joaat_hash("GUARMAD"): return 8;
		case joaat_hash("TALLTREES"): return 12;
		case joaat_hash("GAPTOOTHRIDGE"): return 13;
		case joaat_hash("RIOBRAVO"): return 14;
		case joaat_hash("CHOLLASPRINGS"): return 15;
		case joaat_hash("HENNIGANSSTEAD"): return 16;
		default: return -1;
		}
	}

	static bool TownLocked(int town)
	{
		uint32_t flags = 0;
		return town >= 0 && town <= 150 && RdG(townFlags + town * 11, flags) && (flags & locked);
	}

	static int TownAt(const Vector3 &p)
	{
		for (int i = 0; i <= 150; ++i)
		{
			uint32_t volume = 0;
			if (TownLocked(i) && RdG(1888801 + 1 + i * 35 + 3, volume) && volume &&
				invoke<BOOL>(0x92A78D0BEDB332A3ull, volume) &&
				invoke<BOOL>(0xF256A75210C5C0EBull, volume, p.x, p.y, p.z)) return i;
		}
		return -1;
	}

	static bool Blocked(int district)
	{
		uint32_t flags = 0;
		return district >= 0 && district < 17 && RdG(districtFlags + district, flags) && (flags & 9u) == 1;
	}

	static bool Restricted(const Vector3 &p, Hash model)
	{
		const int district = District(p);
		return (model == joaat_hash("PLAYER_ZERO") && district >= 0) || Blocked(district) || TownAt(p) >= 0;
	}

	static int LoadDistrict(uint32_t area, uint32_t current)
	{
		if (area >= 37 && area <= 39) return 4;
		if (area >= 57 && area <= 61) return 8;
		if (area >= 107 && area <= 113) return 12;
		if ((area >= 114 && area <= 116) || area == 129) return 13;
		if (area >= 117 && area <= 119) return 14;
		if (area >= 120 && area <= 125) return 15;
		if (area == 126 || area == 127) return 16;
		return current < 17 ? int(current) : -1;
	}

	static void Select(bool early)
	{
		uint32_t preset = 0, region = UINT32_MAX, area = UINT32_MAX, verify = 0;
		if (!load.captured || load.selecting || count || !RdG(origin + 3, preset) || preset != UINT32_MAX) return;
		if (!early && !SCRIPT::IS_THREAD_ACTIVE(int(load.thread), FALSE)) return;
		if (load.death || early) RdG(load.death ? 1310720 + 22 : 1897952 + 41, region);
		if (!load.death) RdG(40 + 9 + 15, area);
		int district = early ? LoadDistrict(area, region) : District(load.target);
		if (district < 0 && load.death && region < 17) district = int(region);
		const int town = TownLocked(int(area)) ? int(area) : early ? -1 : TownAt(load.target);
		const bool blocked = Blocked(district);
		const bool west = district == 4 || district == 8 || (district >= 12 && district <= 16);
		if (!blocked && town < 0 && !(west && load.model == joaat_hash("PLAYER_ZERO"))) return;
		if (!RdG(24, verify) || verify != load.thread || !RdG(1572864 + 21, verify) || verify != 14) return;
		owner = load.thread;
		if (load.death)
		{
			const float xyz[] = { load.target.x, load.target.y, load.target.z };
			for (int i = 0; i < 3; ++i)
			{
				uint32_t bits;
				memcpy(&bits, xyz + i, sizeof(bits));
				if (!ChangeField(origin + i, UINT32_MAX, bits)) return Restore();
			}
		}
		if (blocked && !ChangeField(districtFlags + district, 8, 8)) return Restore();
		if (town >= 0 && !ChangeField(townFlags + town * 11, locked, 0)) return Restore();
		if (!load.death && west && district != 8 && RdG(1310720 + 22, region) && region == UINT32_MAX)
			ChangeField(1310720 + 22, UINT32_MAX, uint32_t(district));
		load.restricted = load.selecting = true;
	}

	struct LastAlive
	{
		Vector3 position;
		Hash model;
		DWORD time;
	};
	static LastAlive last = {};

	static bool Capture(bool early = true)
	{
		uint32_t thread = 0, mode = 0, phase = 0, active = 0, arrest = 0, death = 0;
		if (!RdG(24, thread) || !thread || thread == UINT32_MAX ||
			!RdG(1572887 + 12, mode) || mode != UINT32_MAX || !RdG(1572864 + 21, phase))
		{
			Restore();
			return false;
		}
		if (thread != load.thread)
		{
			Restore();
			load = {};
			load.thread = thread;
			load.pending = true;
			last = {};
		}
		if (phase != 14 || !RdG(1935630 + 4, active) || active != 1)
		{
			Restore();
			load.selecting = false;
		}
		const uint32_t previous = load.phase;
		load.phase = phase;
		if (phase > 0 && phase <= 14)
		{
			if (!RdG(1934266 + 59, arrest) || arrest || phase == 13 || phase == 10 || phase == 11)
			{
				Restore();
				load.pending = load.restricted = load.captured = false;
				return true;
			}
			if (!previous && !load.pending && phase >= 6 && phase != 12)
			{
				load.pending = true;
				load.death = false;
			}
			if (!load.death && RdG(1310720 + 7, death) && death == 1)
			{
				load = {};
				load.thread = thread;
				load.phase = phase;
				load.death = load.pending = true;
				if (!early && last.model && GetTickCount() - last.time <= 15000u)
				{
					load.model = last.model;
					load.target = last.position;
					load.captured = true;
					load.restricted = Restricted(load.target, load.model);
				}
				last = {};
			}
		}
		if (!load.pending) return true;
		if (!load.death && (!load.captured || (phase == 14 && !load.selecting && previous != 14)))
		{
			uint32_t kind = 0, model = 0, init = 0, verify = 0;
			Vector3 p = {};
			if (RdG(40, init) && init == 1 && RdG(40 + 9, kind) && (kind == 6 || kind == 0) &&
				RdG(40 + 39, model) && (model == joaat_hash("PLAYER_ZERO") || model == joaat_hash("PLAYER_THREE")) &&
				ReadCoord(origin, p.x) && ReadCoord(origin + 1, p.y) && ReadCoord(origin + 2, p.z) &&
				Valid(p) && RdG(24, verify) && verify == thread)
			{
				load.target = p;
				load.model = model;
				load.captured = true;
				if (!early) load.restricted = load.restricted || Restricted(p, model);
			}
		}
		if (phase == 14 && active == 1) Select(early);
		return true;
	}

	static SRWLOCK gate = SRWLOCK_INIT;
	struct Guard
	{
		Guard() { AcquireSRWLockExclusive(&gate); }
		~Guard() { ReleaseSRWLockExclusive(&gate); }
	};

	static bool watching = false, enabled = false;
	static DWORD lastFrame = 0;

	static DWORD Poll()
	{
		uint32_t phase = 0, death = 0;
		if (!RdG(1572864 + 21, phase)) return 10;
		if (load.selecting && !load.death && phase != 14)
		{
			Restore();
			load.selecting = false;
		}
		if (phase < 6 || phase > 14 || !RdG(1310720 + 7, death) || death) return 10;
		Capture(true);
		return 1;
	}

	static DWORD WINAPI WatchReload(void *module)
	{
		for (;;)
		{
			DWORD delay = 100;
			{
				Guard guard;
				const DWORD gap = GetTickCount() - lastFrame;
				if (!enabled || gap >= 180000u)
				{
					if (load.selecting && !load.death)
					{
						Restore();
						load.selecting = false;
					}
					watching = false;
					break;
				}
				if (gap >= 150u)
				{
					delay = 10;
#if defined(__clang__) && defined(__MINGW32__)
					(void)DreamakerSehRun([&] { delay = Poll(); });
#else
					delay = Poll();
#endif
				}
			}
			Sleep(delay);
		}
		FreeLibraryAndExitThread(static_cast<HMODULE>(module), 0);
	}

	static void Watch()
	{
		lastFrame = GetTickCount();
		if (!enabled || watching) return;
		HMODULE hold = nullptr;
		if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(g_hModule), &hold)) return;
		const HANDLE worker = CreateThread(nullptr, 0, WatchReload, hold, 0, nullptr);
		if (!worker)
		{
			FreeLibrary(hold);
			return;
		}
		watching = true;
		CloseHandle(worker);
	}

	static bool opening = false;
	static char bandanaScript[] = "bandana";
	static struct
	{
		DWORD checking, started, attempt, mismatch, synced, exitAt, leavePose;
		unsigned attempts;
		bool protecting, requested, autoLower;
	} equip = {};

	static void ResetEquip()
	{
		if (equip.requested) SCRIPT::SET_SCRIPT_AS_NO_LONGER_NEEDED(bandanaScript);
		equip = {};
	}

	static void Begin()
	{
		Guard guard;
		ResetEquip();
		opening = g_clear_All_Bounties_and_Lockdown_Areas == 1;
	}

	static bool Finish()
	{
		ResetEquip();
		opening = false;
		load.pending = load.restricted = load.death = load.captured = false;
		return false;
	}

	static Hash RaiseAction(Ped ped)
	{
		using namespace FunctionalBandana;
		constexpr Hash unarmed = joaat_hash("WEAPON_UNARMED");
		Hash weapon = unarmed;
		if (!WEAPON::GET_CURRENT_PED_WEAPON(ped, &weapon, TRUE, 0, FALSE) ||
			!weapon || weapon == unarmed || weapon == joaat_hash("WEAPON_KIT_BINOCULARS") ||
			weapon == joaat_hash("WEAPON_LASSO") || WEAPON::_0xC4DEC3CA8C365A5D(weapon))
			return Gesture(Hand::Right, true);
		if (!PED::IS_PED_ON_MOUNT(ped) && !PED::IS_PED_IN_ANY_VEHICLE(ped, FALSE) &&
			WEAPON::_0x0556E9D2ECF39D01(weapon)) return Gesture(Hand::Both, true);
		return Gesture(Hand::Left, true);
	}

	static bool Equip(Ped ped, DWORD now)
	{
		using namespace FunctionalBandana;
		const bool interacting = AI::_0xEC7E480FF8BD0BED(ped);
		const Hash action = interacting ? AI::_0x6AA3DCA2C6F5EB6D(ped) : 0;
		const bool arriving = opening && !load.death && !equip.attempts && load.phase == 15;
		const bool lowering = action && (action == Gesture(Hand::Right, false) ||
			action == Gesture(Hand::Left, false) || action == Gesture(Hand::Both, false));
		if (lowering)
		{
			if (!arriving && !equip.autoLower) return Finish();
			equip.autoLower = true;
			equip.synced = equip.mismatch = 0;
		}
		const bool changing = SCRIPT::_GET_NUMBER_OF_INSTANCES_OF_SCRIPT_WITH_NAME_HASH(joaat_hash("bandana")) != 0;
		if (!equip.started) equip.started = now;
		if (now - equip.started >= 15000u && !changing && (!interacting || AI::_0x804425C4BBD00883(ped) != item))
			return Finish();
		if (interacting || changing)
		{
			if (equip.attempts) equip.attempt = now;
			return true;
		}
		if (!Ready(ped)) return true;

		uint32_t busy = 0;
		if (arriving || equip.autoLower)
		{
			if (RdG(1946054 + 2793, busy) && busy) return true;
			equip.autoLower = false;
		}
		const bool worn = StillWorn(0);
		const Hash face = Position(ped);
		if (arriving && !worn && !PED::IS_PED_ON_MOUNT(ped) && !PED::IS_PED_IN_ANY_VEHICLE(ped, FALSE) &&
			SCRIPT::_GET_NUMBER_OF_INSTANCES_OF_SCRIPT_WITH_NAME_HASH(joaat_hash("respawn_dump_body")) > 0)
		{
			if (!equip.leavePose)
			{
				equip.leavePose = now;
				if (PLAYER::IS_PLAYER_CONTROL_ON(PLAYER::PLAYER_ID()) &&
					!CONTROLS::GET_CONTROL_NORMAL(0, joaat_hash("INPUT_MOVE_LR")) &&
					!CONTROLS::GET_CONTROL_NORMAL(0, joaat_hash("INPUT_MOVE_UD")))
					CONTROLS::_SET_CONTROL_NORMAL(0, joaat_hash("INPUT_MOVE_UD"), -0.25f);
			}
			if (now - equip.leavePose < 5000u) return true;
		}
		if (face == raised && worn)
		{
			equip.mismatch = 0;
			if (arriving && now - equip.started < 2000u) return true;
			if (!equip.synced) equip.synced = now;
			return now - equip.synced < 900u ? true : Finish();
		}
		if (equip.synced && !worn && !arriving) return Finish();
		equip.synced = 0;
		if (worn)
		{
			if (!equip.mismatch) equip.mismatch = now;
			if (now - equip.mismatch >= 600u)
			{
				SetPosition(ped, raised, face == lowered);
				equip.mismatch = now;
			}
			return true;
		}
		equip.mismatch = 0;
		if (equip.attempts && now - equip.attempt < 2200u) return true;
		if (equip.attempts >= 2 || (equip.attempts && face == raised))
		{
			if (!RdG(1946054 + 2793, busy) || busy) return true;
			if (!equip.requested)
			{
				SCRIPT::REQUEST_SCRIPT(bandanaScript);
				equip.requested = true;
			}
			if (SCRIPT::HAS_SCRIPT_LOADED(bandanaScript))
			{
				uint64_t args[5] = { uint32_t(ped), 0, item, 1, 0 };
				SYSTEM::START_NEW_SCRIPT_WITH_ARGS(bandanaScript, reinterpret_cast<Any *>(args), 5, 1024);
				equip.attempt = now;
				SCRIPT::SET_SCRIPT_AS_NO_LONGER_NEEDED(bandanaScript);
				equip.requested = false;
			}
			return true;
		}
		if (PED::IS_PED_USING_ANY_SCENARIO(ped) && !equip.exitAt && !equip.attempts)
		{
			equip.exitAt = now;
			AI::CLEAR_PED_TASKS(ped, FALSE, FALSE);
			return true;
		}
		if (equip.exitAt && (now - equip.exitAt < 350u ||
			(PED::IS_PED_USING_ANY_SCENARIO(ped) && now - equip.exitAt < 3000u))) return true;
		equip.attempt = now;
		++equip.attempts;
		AI::_0xAE72E7DF013AAA61(ped, item, RaiseAction(ped), 1, 0, -1.0f);
		return true;
	}

	static bool Tick(Ped ped, bool ready, bool &newStory)
	{
		static const bool supported = NoAutosaveAlert::Supported(GetModuleHandleW(nullptr));
		static uint32_t current = 0;
		if (!supported) return false;
		Guard guard;
		enabled = g_clear_All_Bounties_and_Lockdown_Areas == 1 &&
			!NETWORK::NETWORK_IS_SESSION_ACTIVE() && !NETWORK::NETWORK_IS_GAME_IN_PROGRESS();
		Watch();
		if (!enabled)
		{
			Restore();
			last = {};
			if (opening && g_clear_All_Bounties_and_Lockdown_Areas == 1) return false;
			return Finish();
		}
		const bool captured = Capture(false);
		const bool live = captured && SCRIPT::IS_THREAD_ACTIVE(int(load.thread), FALSE);
		if (live && current != load.thread)
		{
			current = load.thread;
			newStory = true;
			if (!opening) ResetEquip();
		}
		if (!live && !opening && !equip.protecting) return false;
		const Player player = PLAYER::PLAYER_ID();
		const bool exists = ped && ENTITY::DOES_ENTITY_EXIST(ped);
		const bool dead = PLAYER::IS_PLAYER_DEAD(player) || (exists && ENTITY::IS_ENTITY_DEAD(ped));
		const bool pending = opening || load.pending || equip.protecting;
		if (pending && captured && load.pending && load.captured && !load.restricted)
			load.restricted = Restricted(load.target, load.model);
		const bool saved = captured && load.pending && load.restricted;
		if (!exists || dead) return saved || equip.protecting;
		const Hash model = ENTITY::GET_ENTITY_MODEL(ped);
		const bool protagonist = model == joaat_hash("PLAYER_ZERO") || model == joaat_hash("PLAYER_THREE");
		const Vector3 here = ENTITY::GET_ENTITY_COORDS(ped, TRUE, FALSE);
		const bool valid = protagonist && Valid(here);
		if (pending && valid && !equip.protecting && Restricted(here, model)) equip.protecting = true;
		const bool protectedNow = saved || equip.protecting;
		uint32_t state = 0;
		const bool spawning = captured && load.phase && (load.phase != 15 || !RdG(1935630, state) || (state & (1u << 12)));
		if ((!opening && spawning) || DLC2::GET_IS_LOADING_SCREEN_ACTIVE() || UI::IS_PAUSE_MENU_ACTIVE() ||
			PLAYER::IS_PLAYER_TELEPORT_ACTIVE() || !ready) return protectedNow;
		if (pending && !CAM::IS_SCREEN_FADED_IN()) return protectedNow;
		if (pending && !PLAYER::IS_PLAYER_CONTROL_ON(player))
		{
			if (!opening || !valid || !protectedNow || spawning || !PED::IS_PED_USING_ANY_SCENARIO(ped)) return protectedNow;
		}
		if (opening && !valid) return protectedNow;
		const bool mission = GAMEPLAY::GET_MISSION_FLAG();
		const DWORD now = GetTickCount();
		if (opening && mission && !equip.started)
		{
			if (!equip.checking) equip.checking = now;
			if (now - equip.checking < 5000u) return spawning && protectedNow;
		}
		if (!valid || mission || PLAYER::IS_PLAYER_BEING_ARRESTED(player, TRUE))
		{
			last = {};
			return Finish();
		}
		if (!spawning && (!last.model || now - last.time >= 100u)) last = { here, model, now };
		if (!pending) return false;
		if (!opening && load.captured && model != load.model) return Finish();
		if (opening && !equip.started)
		{
			uint32_t arrest = 0;
			if (RdG(1934266 + 59, arrest) && arrest) return Finish();
			if (!Restricted(here, model) && !(saved && load.model == model))
			{
				equip.protecting = false;
				if (!equip.checking) equip.checking = now;
				return now - equip.checking < 2500u ? false : Finish();
			}
		}
		if (!protectedNow) return Finish();
		equip.protecting = true;
		return Equip(ped, DWORD(GAMEPLAY::GET_GAME_TIMER()));
	}
}

static const DWORD kMaskItemHashes[] = {
	0x4a9da893u, 0xe563cbf2u, 0x656a8ed4u, 0x446654cbu, 0xdc928ffcu,
	0xe33f3da1u, 0x29f2d782u, 0xf0ac3045u, 0xa9257e62u, 0x3ecf4b14u,
	0xc12284ecu, 0x1c52051du, 0x1c80cc56u, 0xbcef2642u, 0xe01556d6u,
	0xb8727069u, 0x2731e1b8u, 0x3d0844dau, 0x198a9b01u, 0x10fe3fe5u,
	0xbafccdefu,
};
static const DWORD kMaskCategories[] = { 0x4A9DA893u, 0x733849E4u, 0x9C5D9C90u };
static bool IsFaceCovered(Ped ped)
{
	int numCategories = PED::_GET_NUM_COMPONENT_CATEGORIES_IN_PED(ped);
	if (numCategories > 0 && numCategories < 100)
	{
		for (int i = 0; i < numCategories; i++)
		{
			Any cat = PED::_GET_PED_COMPONENT_CATEGORY_BY_INDEX(ped, i);
			for (size_t j = 0; j < sizeof(kMaskCategories) / sizeof(kMaskCategories[0]); j++)
				if ((DWORD)cat == kMaskCategories[j]) return true;
		}
	}
	int numComponents = PED::_0x90403E8107B60E81(ped);
	if (numComponents > 0 && numComponents < 100)
	{
		for (int i = 0; i < numComponents; i++)
		{
			Any out1[16] = {}, out2[16] = {};
			Any shopItemHash = PED::_0x77BA37622E22023B(ped, i, FALSE, out1, out2);
			if (shopItemHash == 0) continue;
			if (shopItemHash == FunctionalBandana::item && out2[0] == FunctionalBandana::raised) return true;
			for (size_t j = 0; j < sizeof(kMaskItemHashes) / sizeof(kMaskItemHashes[0]); j++)
				if ((DWORD)shopItemHash == kMaskItemHashes[j]) return true;
		}
	}
	return false;
}

// ------------------------------------------------------------
// Blanket Remover
// ------------------------------------------------------------
struct SaddleBlanket
{
	DWORD saddle;
	DWORD blanket;
};

static constexpr SaddleBlanket kSaddleBlankets[] = {
	{ 0xD225CCA0, 0xFDF4250B }, // Boar Mother Hubbard Saddle
	{ 0xB5802A5F, 0x0FAE487F }, // Alligator Ranch Cutter Saddle
	{ 0xDE5A2905, 0 }, // Bear Dakota Saddle
	{ 0x2BEA8ED4, 0x2286EE30 }, // Beaver Roping Saddle
	{ 0xC76C46D9, 0x41D52CD8 }, // Panther Trail Saddle
	{ 0x353FC03C, 0xC4C732B2 }, // Cougar McClelland Saddle
	{ 0x7D795D72, 0 }, // Rattlesnake Vaquero Saddle
	{ 0xAD4A6355, 0 }, // Nuevo Paraiso Saddle
};

static const DWORD kHorseBlanketHashes[] = {
	0x003D34F3, 0x0DC87A9F, 0x0F537E4A, 0x0FAE487F, 0x127E0412,
	0x19C5E80C, 0x20D4A0BF, 0x2286EE30, 0x269583CA, 0x2A6D33E8,
	0x3278996D, 0x342916F3, 0x3973A986, 0x3BA0D76D, 0x41D52CD8,
	0x4655E362, 0x4A294AF1, 0x4BF1F80F, 0x508B80B9, 0x533A022A,
	0x53B325B7, 0x5894FB24, 0x5F0F9E4A, 0x64BE7DF8, 0x67CAAF37,
	0x6B2084E5, 0x71DFC3EA, 0x78FB209A, 0x7951D487, 0x7D637917,
	0x823A602A, 0x8FAD4DFE, 0x90A31F96, 0x97EBE669, 0x9AD633FC,
	0x9DE0EA65, 0x9E468686, 0xA3D5298D, 0xAB302059, 0xAD283105,
	0xB0F7BDA4, 0xB19B4519, 0xBBF05395, 0xC073E2CA, 0xC097E12C,
	0xC2EF5C93, 0xC4C732B2, 0xC7688D20, 0xC8A467FD, 0xCDD2FB96,
	0xD333865B, 0xD9E17DBB, 0xDBEF0E96, 0xE32A1050, 0xE409A807,
	0xEBB4B70D, 0xEC040C89, 0xED0190A3, 0xEDCB3D78, 0xF506CA32,
	0xF6484C84, 0xFA1153C6, 0xFDC3D6D3, 0xFDF4250B, 0xFFB1DE72,
};

static bool IsHorseBlanketComponent(DWORD hash)
{
	for (size_t i = 0; i < sizeof(kHorseBlanketHashes) / sizeof(kHorseBlanketHashes[0]); i++)
		if (kHorseBlanketHashes[i] == hash) return true;
	return false;
}

static DWORD BlanketRemover_GetBlanketCategory(int metaPedType)
{
	if (metaPedType < 0) return 0;
	return (DWORD)invoke<Any>(0x5FF9A878C3D115B8ull, 0x0FAE487F /* Trapper Blanket */, metaPedType, FALSE);
}

static bool IsBlanketComponent(DWORD component, DWORD blanketCategory, int metaPedType)
{
	if (IsHorseBlanketComponent(component)) return true;
	if (blanketCategory != 0 && blanketCategory != 0xFFFFFFFFu && metaPedType >= 0)
		return (DWORD)invoke<Any>(0x5FF9A878C3D115B8ull, component, metaPedType, FALSE) == blanketCategory;
	return false;
}

static bool GetBlanketChange(Ped horse, DWORD &removeItem, DWORD &addItem)
{
	if (!PED::_0xA0BC8FAED8CFEB3C(horse)) return false;
	const int count = (int)PED::_0x90403E8107B60E81(horse);
	if (count <= 0 || count >= 256) return false;

	const SaddleBlanket *rule = nullptr;
	DWORD items[256];
	for (int i = 0; i < count; ++i)
	{
		alignas(8) Any status[16] = {}, state[16] = {};
		items[i] = PED::_0x77BA37622E22023B(horse, i, FALSE, status, state);
		for (const auto &pair : kSaddleBlankets)
		{
			if (items[i] != pair.saddle) continue;
			if (rule && rule != &pair) return false;
			rule = &pair;
			break;
		}
	}
	if (!rule) return false;

	const int metaPedType = invoke<int>(0xEC9A1261BF0CE510ull, horse);
	const DWORD category = BlanketRemover_GetBlanketCategory(metaPedType);
	removeItem = 0;
	addItem = rule->blanket;
	for (int i = 0; i < count; ++i)
	{
		const DWORD item = items[i];
		if (!item || item == 0xFFFFFFFFu || item == rule->saddle) continue;
		if (item == rule->blanket) addItem = 0;
		else if (IsBlanketComponent(item, category, metaPedType)) removeItem = item;
	}
	return removeItem || addItem;
}

static void BlanketRemover_Tick(StableShopFrame &stable)
{
	if (!g_blanketRemover || DLC2::GET_IS_LOADING_SCREEN_ACTIVE() ||
		NETWORK::NETWORK_IS_SESSION_ACTIVE() || NETWORK::NETWORK_IS_GAME_IN_PROGRESS()) return;
	static DWORD lastCheck = 0;
	const DWORD now = GetTickCount();
	if (now - lastCheck < 100u) return;
	lastCheck = now;
	if (stable.Active())
	{
		const uint32_t entry = SelectedShopEntry();
		if (!entry) return;
		const uint32_t type = (uint32_t)DbReadInt(entry, "uiItemType");
		if (type != joaat_hash("GSUI_MENU_OPTION") && type != joaat_hash("GSUI_STABLE_SLOT")) return;
	}
	const Ped player = PLAYER::PLAYER_PED_ID();
	if (!ENTITY::DOES_ENTITY_EXIST(player)) return;

	struct LastChange { Ped horse; DWORD removed, added, time; };
	static LastChange last[kSlots + 1] = {};
	const auto id = PLAYER::PLAYER_ID();
	const Ped saddle = invoke<Ped>(0xB48050D326E9A2F3ull, id);
	const Ped temporary = invoke<Ped>(0xD3F7445CEA2E5035ull, id);
	SatchelTrimInventory inventory;
	Ped seen[kSlots + 1] = {};
	for (int i = 0; i <= kSlots; ++i)
	{
		const Ped horse = i == 0 ? saddle : SlotPed(i - 1);
		if (!horse || (i && horse == temporary) || find(seen, seen + i, horse) != seen + i ||
			!ENTITY::DOES_ENTITY_EXIST(horse) || ENTITY::IS_ENTITY_DEAD(horse)) continue;
		const Hash model = ENTITY::GET_ENTITY_MODEL(horse);
		if (!invoke<BOOL>(0x772A1969F649E902ull, model)) continue;
		if (i)
		{
			const auto slot = ReadSlot(i - 1);
			if (!slot.ok || !slot.state || slot.state > 2 || !slot.breed || slot.model != model) continue;
		}
		const Ped rider = invoke<Ped>(0xB676EFDA03DADA52ull, horse, FALSE);
		if (rider && rider != player) continue;

		seen[i] = horse;
		DWORD removeItem = 0, addItem = 0;
		if (!GetBlanketChange(horse, removeItem, addItem)) continue;
		auto &previous = last[i];
		if (previous.horse == horse && previous.removed == removeItem &&
			previous.added == addItem && now - previous.time < 1000u) continue;
		if (i && ReadHorseGuid(i - 1, inventory) == HorseGuid{}) continue;
		previous = {horse, removeItem, addItem, now};
		if (removeItem) invoke<Void>(0x0D7FFA1B2F69ED82ull, horse, removeItem, 0, FALSE);
		if (addItem) PED::_0xD3A7B003ED343FD9(horse, addItem, FALSE, FALSE, FALSE);
		PED::_0xCC8CA3E88256E58F(horse, FALSE, TRUE, TRUE, FALSE, FALSE);
	}
}

void OnlineHorses_Init()
{
	if (g_enabled) return;

	uint32_t hdr = 0;
	if (!RdG(kArrayHeader, hdr) || hdr != (uint32_t)kSlots) return;
	for (int i = 0; i < kSlots; i++)
	{
		SlotInfo s = ReadSlot(i);
		if (!s.ok || s.state > 2) return;
	}

	g_enabled = true;
}

static bool StableShopUiActive()
{
	static const char *paths[] = { "GenericShop.Scene", "GenericShop/Scene" };
	for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); i++)
		if (DbValid(invoke<Any>(0x0C827D175F1292F2ull, paths[i]))) return true;
	return false;
}
void OnlineHorses_Tick(StableShopFrame &stable)
{
	static DWORD lastPoll = 0;
	static DWORD lastAttempt = 0;
	static bool handledStable = false;
	static bool retryRestore = false;
	static bool wasLoading = true;
	static const Hash stableScript = Joaat("shop_horse_shop_sp");
	static const Hash shopMenu = Joaat("SHOP_MENU");
	if (DLC2::GET_IS_LOADING_SCREEN_ACTIVE() || NETWORK::NETWORK_IS_SESSION_ACTIVE() ||
		NETWORK::NETWORK_IS_GAME_IN_PROGRESS())
	{
		HorseSalePrices::Update(false);
		if (!wasLoading)
		{
			UpdateApocalypseMountProtection(0);
			WarHooves::Reset();
			g_donorMode = false;
			for (auto &entry : g_map) entry = MapEntry{};
			g_stallLoaded = false;
			g_horseRetrySince = 0;
			retryRestore = false;
			for (int d = 0; d < F_COUNT; ++d)
			{
				g_liveHorse[d] = -1;
				g_horseGap[d] = false;
			}
			handledStable = false;
			wasLoading = true;
		}
		return;
	}
	if (wasLoading && !PLAYER::IS_PLAYER_PLAYING(PLAYER::PLAYER_ID())) return;
	OnlineHorses_Init();
	HorseSalePrices::Update(g_enabled || g_stableUnlocker);
	if (!g_enabled) return;
	const bool pause = UI::IS_PAUSE_MENU_ACTIVE() != 0;
	const DWORD now = GetTickCount();
	uint32_t mode = UINT32_MAX;
	const bool accepted = RdG(kAcceptedHorseShop, mode) && mode == 0 &&
		SCRIPT::_GET_NUMBER_OF_INSTANCES_OF_SCRIPT_WITH_NAME_HASH(stableScript) > 0;
	const bool open = (accepted || g_donorMode) && UIAPPS::_0x4E511D093A86AD49(shopMenu);
	if (!pause && !accepted && !open && !g_donorMode)
	{
		UpdateOnlineHorseCoats(now);
		ShowMountedHorseOnReveal(now);
	}
	if (!accepted && !open) handledStable = false;
	const bool canEnter = accepted && !open && !pause && !handledStable && !g_donorMode && now - lastAttempt >= 50;
	const bool mustRestore = g_donorMode && !accepted && !open;
	if ((mustRestore && retryRestore && now - lastPoll < 300) ||
		(now - lastPoll < 200 && !canEnter && !mustRestore))
	{
		ApplyStableHudSafe(!pause);
		ApplyApocalypseVisuals(stable.Active());
		if (!pause && !wasLoading) ApplyApocalypseAlwaysCleanCalm(false, stable.Active());
		return;
	}
	lastPoll = now;
	SlotInfo slots[kSlots];
	if (!ReadOnlineSlots(slots)) return;
	if (wasLoading)
	{
		LoadOnlineHorseMap();
		wasLoading = false;
	}
	if (mustRestore)
	{
		retryRestore = true;
		if (!ToReal())
		{
			ApplyStableHudSafe(!pause);
			ApplyApocalypseVisuals(stable.Active());
			return;
		}
		retryRestore = false;
		g_donorMode = false;
	}
	else if (!g_donorMode && !open && !accepted)
		ToReal();
	if (canEnter)
	{
		lastAttempt = now;
		if (ConvertOnlineSlots())
		{
			g_donorMode = true;
			handledStable = true;
		}
	}
	else if (g_donorMode)
		MapOnlineDonors(slots);

	RenameNewlyAcquired();
	MapPrune(PLAYER::IS_PLAYER_CONTROL_ON(PLAYER::PLAYER_ID()) && !pause);
	RetireDonorActiveHorse();
	RetireMappedDonorPeds();
	ApplyStableHudSafe(!pause);
	const bool inStable = stable.Active();
	ApplyApocalypseVisuals(inStable);
	ApplyOnlineStats(inStable);
	UpdateApocalypseStableStats(inStable);
	ApplyApocalypseAlwaysCleanCalm(true, inStable);
}

void DrawText(float x, float y, char *str)
{
	UI::DRAW_TEXT(GAMEPLAY::CREATE_STRING(10, "LITERAL_STRING", str), x, y);
}

void DrawRect(float lineLeft, float lineTop, float lineWidth, float lineHeight, int r, int g, int b, int a)
{
	GRAPHICS::DRAW_RECT((lineLeft + (lineWidth * 0.5f)), (lineTop + (lineHeight * 0.5f)), lineWidth, lineHeight, r, g, b, a, 0, 0);
}

void MenuItemBase::WaitAndDraw(int ms)
{
	DWORD start = GetTickCount();
	DWORD duration = ms > 0 ? static_cast<DWORD>(ms) : 0;
	bool waited = false;
	while (GetTickCount() - start < duration || !waited)
	{
		WAIT(0);
		waited = true;
		if (auto menu = GetMenu())
			menu->OnDraw();
	}
}

bool MenuBase::SwitchTab()
{
	if (!HasTabs()) return false;
	const bool q = IsKeyDown('Q'), e = IsKeyDown('E');
	const bool change = !m_tabDown && q != e;
	m_tabDown = q || e;
	if (!change) return false;
	m_tab = 1 - m_tab;
	m_waitForSelectRelease = IsKeyDown(g_selectKey);
	MenuInput::MenuInputBeep();
	return true;
}

void MenuBase::MoveSelection(int direction)
{
	auto &page = m_pages[m_tab];
	const int count = static_cast<int>(page.items.size());
	int index = page.selected;
	for (int n = 0; n < count; ++n)
	{
		index = (index + direction + count) % count;
		if (page.items[index]->IsSelectable())
		{
			page.selected = index;
			return;
		}
	}
	page.selected = -1;
}

void MenuBase::OnDraw()
{
	CONTROLS::DISABLE_ALL_CONTROL_ACTIONS(0);
	auto &page = m_pages[m_tab];
	const int count = static_cast<int>(page.items.size());
	if (!count) page.selected = -1;
	else if (page.selected < 0 || !page.items[page.selected]->IsSelectable())
	{
		MoveSelection(1);
		m_waitForSelectRelease = IsKeyDown(g_selectKey);
	}
	const int visible = (std::min)(MenuBase_linesPerScreen, count);
	if (page.selected < page.first) page.first = (std::max)(0, page.selected);
	else if (page.selected >= page.first + visible) page.first = page.selected - visible + 1;

	const float w = layout.width, left = F2Menu::right - w, mid = left + w * 0.5f;
	const float cashClearance = layout.horses ? 0.0f : 0.060f;
	const float top = layout.horses ? F2Menu::listTop : 0.18f + cashClearance;
	F2Menu::Backdrop(left, 0.026f + cashClearance, w, 0.95f - cashClearance);
	F2Menu::Banner(left, 0.050f + cashClearance, w, m_title, layout.horses);
	if (HasTabs()) F2Menu::Tabs(mid, m_tab ? m_braithwaiteTab : layout.subtitle, m_tab);
	else if (layout.horses)
		F2Menu::Label(mid, 0.175f, layout.subtitle, F2Menu::Fit(layout.subtitle, w - 0.02f, 0.345f), F2Menu::white, true, true);
	else F2Menu::Line(left, top - 0.002f, w);
	for (int i = 0; i < visible; ++i)
	{
		const int index = page.first + i;
		page.items[index]->OnDraw(top + i * F2Menu::rowHeight, page.selected == index);
	}
	const float bottom = top + visible * F2Menu::rowHeight;
	if (visible) F2Menu::Line(left, bottom + 0.002f, w);
	if (count > visible && page.selected >= 0)
		F2Menu::Label(F2Menu::right - 0.022f, bottom + 0.017f, to_string(page.selected + 1) + " / " + to_string(count), 0.24f, F2Menu::muted, true);
	if (layout.horses && page.selected >= 0 && !IsFence()) return;

	char cashBuf[48];
	const int cash = ShopCashBalance();
	if (cash < 0)
		sprintf_s(cashBuf, "--");
	else
		sprintf_s(cashBuf, "$%d,%02d", cash / 100, cash % 100);
	if (!layout.horses || page.selected < 0)
		F2Menu::Brush("menu_bar", left, 0.893f, w, 0.009f, {224, 216, 206, 189});
	F2Menu::Label(left + F2Menu::inset, 0.923f, m_cash, F2Menu::Fit(m_cash, w - 0.115f, 0.32f), F2Menu::ivory);
	F2Menu::Price(0.923f, cashBuf, 0.32f, F2Menu::white);
}

int MenuBase::OnInput()
{
	const auto buttons = MenuInput::GetButtonState();
	if (!buttons.a) m_waitForSelectRelease = false;
	if (buttons.b)
	{
		MenuInput::MenuInputBeep();
		if (auto controller = GetController()) controller->PopMenu();
		return 200;
	}
	auto &page = m_pages[m_tab];
	if (page.selected < 0 || page.selected >= static_cast<int>(page.items.size())) return 0;
	if (buttons.a)
	{
		if (m_waitForSelectRelease || !page.items[page.selected]->IsSelectable()) return 0;
		m_waitForSelectRelease = true;
		MenuInput::MenuInputBeep();
		page.items[page.selected]->OnSelect();
	}
	else if (buttons.up || buttons.down)
	{
		MenuInput::MenuInputBeep();
		MoveSelection(buttons.up ? -1 : 1);
	}
	else return 0;
	return 150;
}

namespace OutfitOptions
{
	enum OutfitOption { NO, YES };
	constexpr OutfitOption NuevoParaiso = YES;
	constexpr OutfitOption LegendOfTheEast = NO;
	constexpr DWORD NuevoParaisoSaddle = 0xAD4A6355;

	constexpr int kCheatWords = 40 + 12000;
	constexpr int kVanityWord = kCheatWords + 2;
	constexpr uint32_t kVanityMask = 0xFFFF0000u;
	constexpr uint32_t kVanityStamp = 0x564E0000u;

	static bool ReadVanityWord(uint32_t &word)
	{
		uint32_t count;
		return RdG(kCheatWords, count) && count == 2 && RdG(kVanityWord, word);
	}

	static bool HasVanity()
	{
		uint32_t word;
		return ReadVanityWord(word) && (word & kVanityMask) == kVanityStamp;
	}

	static bool RecordVanity()
	{
		uint32_t hero, word;
		if (DLC2::GET_IS_LOADING_SCREEN_ACTIVE() || NETWORK::NETWORK_IS_SESSION_ACTIVE() ||
			NETWORK::NETWORK_IS_GAME_IN_PROGRESS() || !RdG(40 + 39, hero) ||
			(hero != joaat_hash("player_zero") && hero != joaat_hash("player_three")) ||
			!ReadVanityWord(word)) return false;
		if ((word & kVanityMask) == kVanityStamp) return true;
		if (word & kVanityMask) return false;
		return WrG(kVanityWord, word | kVanityStamp) && HasVanity();
	}
}

static bool UnlockAllOutfits()
{
	using namespace OutfitOptions;

	const DWORD wardrobeHash = GAMEPLAY::GET_HASH_KEY("WARDROBE");
	const DWORD slotWardrobe = GAMEPLAY::GET_HASH_KEY("SLOTID_WARDROBE");
	const DWORD outfitHash = GAMEPLAY::GET_HASH_KEY("OUTFIT");
	const DWORD addReasonHash = GAMEPLAY::GET_HASH_KEY("ADD_REASON_DEFAULT");

	Any characterGuid[104] = {};
	if (!ITEMS::_0x886DFD3E185C8A89(1, (Any*)0, GAMEPLAY::GET_HASH_KEY("CHARACTER"),
		GAMEPLAY::GET_HASH_KEY("SLOTID_NONE"), characterGuid)) return false;

	Any wardrobeGuid[104] = {};
	if (!ITEMS::_0x886DFD3E185C8A89(1, characterGuid, wardrobeHash, slotWardrobe, wardrobeGuid))
		return false;

	if (NuevoParaiso == YES && !RecordVanity()) return false;

	auto grant = [&](DWORD hash, Any *parent, DWORD slot, bool equip)
	{
		if (!slot || slot == 0xFFFFFFFF) return;
		UNLOCK::_0x1B7C5ADA8A6910A0(hash, TRUE);
		UNLOCK::_0x46B901A8ECDB5A61(hash, TRUE);

		Any existing[104] = {};
		if (ITEMS::_0x886DFD3E185C8A89(1, parent, hash, slot, existing) &&
			ITEMS::_0xB881CA836CC4B6D4(existing) &&
			invoke<int>(0xC97E0D2302382211ull, 1, existing, FALSE) > 0) return;

		Any itemGuid[104] = {};
		if (!ITEMS::_0xCB5D11F9508A928D(1, itemGuid, parent, hash, slot, 1, addReasonHash)) return;
		if (equip) ITEMS::_0x734311E2852760D0(1, itemGuid, TRUE);
	};

	std::unordered_set<DWORD> processed;
	auto clothing = [&](DWORD hash)
	{
		if (!hash || hash == 0xFFFFFFFF || !processed.insert(hash).second) return;
		DWORD slot = ITEMS::_0x6452B1D357D81742(hash, wardrobeHash);
		if (!slot) slot = ITEMS::_0x6452B1D357D81742(hash, outfitHash);
		grant(hash, wardrobeGuid, slot, true);
	};

		clothing(0xD27A6462); // John's Classic Hat
		clothing(0xD44F333A); // John's Gambler's Hat
		clothing(0x8E7B25F4); // Gunslinger Vest
		clothing(0x50D5054B); // Flannel Overshirt
		clothing(0x53CE18F9); // Rambler Boots
		clothing(0xA02BE8A3); // Plated Rambler Boots
		clothing(0xFFBC3D1C); // John's Holster
//		clothing(0xFFBC3D1C); // John's Off-Hand Holster
		clothing(0x7AF05834); // John's Satchel

	// Nuevo Paraiso Outfit
	if (NuevoParaiso == YES)
	{
		clothing(0x66F75EE9); // Plantation Hat
		clothing(0xFDB71807); // Rattlesnake Hunting Jacket
		clothing(0x20244373); // French Dress Shirt
		clothing(0xF8716430); // Grand Neckerchief
		clothing(0x5C536CAE); // Range Gloves
		clothing(0x850EEE39); // Work Pants
		clothing(0x528F31E6); // Fringed Shotgun Chaps
		clothing(0xA02BE8A3); // Plated Rambler Boots
		clothing(0xC589C410); // Western Snake Spurs
		clothing(0x673A0749); // Cotton Suspenders
		clothing(0xB7BD69B6); // Gun Belt
		clothing(0xDE5D4F11); // Holster
		grant(0x791E3638, characterGuid, slotWardrobe, true); // Outfit

		Any tackGuid[104] = {};
		if (ITEMS::_0x886DFD3E185C8A89(1, characterGuid, 0x3309E71D, 0xF2F4AB81, tackGuid) && ITEMS::_0xB881CA836CC4B6D4(tackGuid))
			grant(NuevoParaisoSaddle, tackGuid, GAMEPLAY::GET_HASH_KEY("SLOTID_HORSE_SADDLE"), false); // Saddle
	}

	// The Legend Of The East Outfit
	if (LegendOfTheEast == YES)
	{
		clothing(0x50BE4FDC); // Good Big Valley Hat
		clothing(0xDCCC987F); // Blazing Shotgun Coat
		clothing(0x116571F8); // Pocket Watch Vest
		clothing(0x51DB26E0); // French Dress Shirt
		clothing(0xE508E276); // Neck Scarf
		clothing(0xA5BA114A); // Cavalry Gloves
		clothing(0xD878CABC); // Town Pants
		clothing(0xBE183EBD); // Black Half Chaps
		clothing(0x2A92455D); // Relentless Boots
		clothing(0x13629C06); // Vaquero Deluxe Spurs
		clothing(0x673A0749); // Cotton Suspenders
		clothing(0x2E43D36D); // Gun Belt
		clothing(0xA9CBE70B); // Holster
		clothing(0xEDFD6B8E); // Off-Hand Holster
		clothing(0xDC99106D); // Satchel
		grant(0x7F1041CA, characterGuid, slotWardrobe, true); // Outfit
	}

	ITEMS::_0x9B4E793B1CB6550A();
	return true;
}

namespace StoryHorseRename
{
	typedef void *(*GetScrProgramFn)(uint32_t hash);

	static const uint8_t kOpLen[256] = {
		  1,   3,   3,   4,   1,   1,   1,   1,   1,   1,   3,   1,   1,   1,   1,   1,
		  1,   1,   1,   1,   2,   3,   1,   2,   3,   1,   1,   1,   1,   1,   1,   2,
		  1,   4,   0,   3,   1,   3,   4,   2,   4,   2,   1,   1,   1,   1,   3,   1,
		  1,   1,   1,   1,   1,   1,   1,   5,   1,   4,   3,   3, 255,   1,   4,   1,
		  3,   1,   1,   1,   3,   1,   3,   1,   1,   1,   3,   2,   1,   1,   2,   1,
		  3,   1,   1,   1,   2,   1,   1,   1,   3,   1,   1,   1,   2,   4,   2,   3,
		  1,   1,   1,   2,   2,   1,   2,   2,   3,   1,   1,   4,   2,   2,   1,   3,
		  3,   1,   3,   1,   1,   3,   1,   1,   3,   2,   1,   4,   1,   1,   1,   3,
		  2,   1,   1,   1,   1,   4,   5,   3,   1,   2,   3,   3,   3,   1,   1,   1,
		  1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,
		  1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,
		  1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,
		  1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,
		  1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,
		  1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,
		  1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,
	};

	static const uint8_t  kOpEnter  = 0x22;
	static const uint8_t  kOpLeave  = 0x50;
	static const uint32_t kOrdinal  = 0x597;
	static const uint8_t  kPatch[5] = { 0x13, 0x2F, 0x50, 0x01, 0x01 };

	enum Status
	{
		ST_NOT_LOADED = 0, ST_PATCHED = 1, ST_ALREADY = 2,
		ST_MISMATCH = -1, ST_FAULT = -2, ST_WRITE_FAIL = -3
	};

	static const uint8_t *ScanRegion(const uint8_t *b, const uint8_t *e, const int *pat, size_t n)
	{
		if (!b || e <= b || (size_t)(e - b) < n) return nullptr;
		const uint8_t *last = e - n;
		for (const uint8_t *p = b; p <= last; ++p)
		{
			if (*p != (uint8_t)pat[0]) continue;
			size_t i = 1;
			for (; i < n; ++i) if (pat[i] >= 0 && p[i] != (uint8_t)pat[i]) break;
			if (i == n) return p;
		}
		return nullptr;
	}

	static const uint8_t *ScanImage(const int *pat, size_t n)
	{
		const uint8_t *base = (const uint8_t *)GetModuleHandleA(NULL);
		if (!base) return nullptr;
		const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)base;
		if (dos->e_magic != IMAGE_DOS_SIGNATURE) return nullptr;
		const IMAGE_NT_HEADERS *nt = (const IMAGE_NT_HEADERS *)(base + dos->e_lfanew);
		if (nt->Signature != IMAGE_NT_SIGNATURE) return nullptr;
		const uint8_t *p = base, *end = base + nt->OptionalHeader.SizeOfImage;
		const DWORD execMask = PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
		while (p < end)
		{
			MEMORY_BASIC_INFORMATION mbi;
			if (!VirtualQuery(p, &mbi, sizeof(mbi))) break;
			const uint8_t *rb = (const uint8_t *)mbi.BaseAddress;
			const uint8_t *re = rb + mbi.RegionSize;
			if (mbi.State == MEM_COMMIT && (mbi.Protect & execMask) && !(mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)))
			{
				const uint8_t *hit = ScanRegion(rb < base ? base : rb, re > end ? end : re, pat, n);
				if (hit) return hit;
			}
			if (re <= p) break;
			p = re;
		}
		return nullptr;
	}

	static GetScrProgramFn ResolveGetProgram()
	{
		static const int pat[] = { 0xE8, -1, -1, -1, -1, 0x48, 0x63, 0x48, 0x20 };
		const uint8_t *m = ScanImage(pat, sizeof(pat) / sizeof(pat[0]));
		if (!m) return nullptr;
		int32_t rel = 0;
		memcpy(&rel, m + 1, sizeof(rel));
		return (GetScrProgramFn)(m + 5 + rel);
	}

	static inline uint8_t *CodePtr(uint8_t **pages, uint32_t size, uint32_t pos)
	{
		return pos < size ? pages[pos >> 14] + (pos & 0x3FFF) : nullptr;
	}
	static inline uint32_t OpLength(const uint8_t *p)
	{
		uint8_t l = kOpLen[*p];
		if (l == 0)   return 5u + p[4];
		if (l == 255) return 2u + 6u * p[1];
		return l;
	}

	static bool LocateFunctionBody(uint8_t **pages, uint32_t size, uint32_t &outStart, uint32_t &outEnd)
	{
		uint8_t *cur = pages[0];
		if (!cur) return false;
		uint32_t pos = 0, enters = 0, start = 0;
		bool haveStart = false;
		for (;;)
		{
			uint8_t op = *cur;
			if (op == kOpEnter)
			{
				if (enters == kOrdinal + 1) { start = pos; haveStart = true; }
				else enters++;
			}
			else if (op == kOpLeave && haveStart)
			{
				outStart = start; outEnd = pos;
				return true;
			}
			cur = CodePtr(pages, size, pos);
			if (!cur) return false;
			pos += OpLength(cur);
			if (pos >= size) return false;
		}
	}

	static uint8_t *FindPatchSite(uint8_t **pages, uint32_t size)
	{
		uint32_t start = 0, end = 0;
		if (!LocateFunctionBody(pages, size, start, end)) return nullptr;
		if (end < start + sizeof(kPatch)) return nullptr;
		uint8_t *leave = CodePtr(pages, size, end - 3);
		if (!leave || leave[0] != kOpLeave || leave[1] != kPatch[3] || leave[2] != kPatch[4])
			return nullptr;
		if (((start & 0x3FFF) + sizeof(kPatch)) > 0x4000) return nullptr;
		return CodePtr(pages, size, start);
	}

	struct BonusPriceCall
	{
		uint32_t multiplier = 0;
		uint32_t destination = 0;
		uint16_t oldValue = 0;
		uint16_t newValue = 0;
		bool wide = false;
	};

	static constexpr uint32_t kBonusHorseItems[] = { 0x642DA5B7, 0xDAF88C3F };
	static constexpr uint32_t kBonusDiscountIds[] = {
		static_cast<uint32_t>(-447735677), static_cast<uint32_t>(-1087485820)
	};

	static uint32_t ReadOperand(const uint8_t *bytes)
	{
		uint32_t value;
		memcpy(&value, bytes, sizeof(value));
		return value;
	}

	static bool FindBonusPriceCalls(const vector<uint8_t> &code, BonusPriceCall (&hits)[2][2])
	{
		unsigned counts[2] = {};
		for (uint32_t pos = 0; pos + 19 <= code.size(); ++pos)
		{
			const uint8_t *op = code.data() + pos;
			if (op[0] != 0x37) continue;

			const uint32_t item = ReadOperand(op + 1);
			const unsigned horse = item == kBonusHorseItems[0] ? 0 : item == kBonusHorseItems[1] ? 1 : 2;
			if (horse == 2) continue;

			uint32_t offset = 5;
			uint16_t before = op[offset], after = 0x48;
			const bool wide = before == 0x86;
			if (wide)
			{
				const uint32_t bits = ReadOperand(op + offset + 1);
				if (bits != 0 && bits != 0x3F800000) continue;
				offset += 4;
				before = static_cast<uint16_t>(bits >> 16);
				after = 0x3F80;
			}
			else if (before != 0x73 && before != after)
				continue;

			if (op[offset + 1] != 0x37 || ReadOperand(op + offset + 2) != kBonusDiscountIds[horse] ||
				op[offset + 6] != 0x39)
				continue;
			const uint32_t target = uint32_t(op[offset + 7]) |
				(uint32_t(op[offset + 8]) << 8) | (uint32_t(op[offset + 9]) << 16);
			if (target + 2 > code.size() || code[target] != kOpEnter || code[target + 1] != 4)
				return false;
			if (counts[horse] == 2) return false;
			hits[horse][counts[horse]++] = BonusPriceCall{pos + offset - (wide ? 1 : 0), target, before, after, wide};
		}
		return counts[0] == 2 && counts[1] == 2 &&
			hits[0][0].destination == hits[1][0].destination &&
			hits[0][1].destination == hits[1][1].destination &&
			hits[0][0].destination != hits[0][1].destination;
	}

	static bool HasBonusCashPrice(uint32_t item)
	{
		Any cost[74] = {};
		cost[2 * 4] = 15;
		cost[2 * 36] = 10;
		static const uint32_t cash = Joaat("CURRENCY_CASH");
		static const uint32_t shopCost = Joaat("COST_SHOP_DEFAULT");
		if (!ITEMDATABASE::_0x74F7928816E4E181(item, shopCost, cost)) return false;

		const uint32_t count = cost[2 * 3];
		if (count > 15) return false;
		for (uint32_t i = 0; i < count; ++i)
		{
			const uint32_t index = 2 * (5 + 2 * i);
			if (cost[index] == cash && static_cast<int32_t>(cost[index + 2]) > 0)
				return true;
		}
		return false;
	}

	static bool WritePriceOpcode(uint8_t *address, uint8_t from, uint8_t to)
	{
		uint8_t current = 0;
		if (!address || !Satchel_Read(reinterpret_cast<uintptr_t>(address), current) || current != from)
			return false;
		DWORD protection = 0;
		if (!VirtualProtect(address, 1, PAGE_READWRITE, &protection)) return false;
		SIZE_T written = 0;
		const bool ok = WriteProcessMemory(GetCurrentProcess(), address, &to, 1, &written) && written == 1;
		DWORD ignored = 0;
		VirtualProtect(address, 1, protection, &ignored);
		return ok;
	}

	static bool WritePriceMultiplier(uint8_t **pages, uint32_t size, const BonusPriceCall &call, bool restore)
	{
		const uint16_t from = restore ? call.newValue : call.oldValue;
		const uint16_t to = restore ? call.oldValue : call.newValue;
		if (from == to) return true;

		uint8_t *first = CodePtr(pages, size, call.multiplier);
		if (!WritePriceOpcode(first, static_cast<uint8_t>(from), static_cast<uint8_t>(to))) return false;
		if (!call.wide || WritePriceOpcode(CodePtr(pages, size, call.multiplier + 1),
			static_cast<uint8_t>(from >> 8), static_cast<uint8_t>(to >> 8))) return true;

		WritePriceOpcode(first, static_cast<uint8_t>(to), static_cast<uint8_t>(from));
		return false;
	}

	static bool ReadProgramCode(uintptr_t program, vector<uint8_t *> &pages, vector<uint8_t> &code)
	{
		uintptr_t pageTable = 0;
		uint32_t size = 0;
		if (!Satchel_Read(program + 0x10, pageTable) || !pageTable ||
			!Satchel_Read(program + 0x1C, size) || size < 0x1000 || size > 0x400000)
			return false;

		code.resize(size);
		pages.resize((size + 0x3FFF) >> 14);
		if (!Satchel_Read(pageTable, pages.data(), pages.size() * sizeof(pages[0]))) return false;
		for (size_t i = 0; i < pages.size(); ++i)
		{
			const size_t offset = i << 14;
			const size_t length = size - offset < 0x4000 ? size - offset : 0x4000;
			if (!pages[i] || !Satchel_Read(reinterpret_cast<uintptr_t>(pages[i]), code.data() + offset, length))
				return false;
		}
		return true;
	}

	static void TryBonusPricePatch(GetScrProgramFn getProgram, uint32_t hash)
	{
		static uintptr_t checked = 0;
		const auto program = reinterpret_cast<uintptr_t>(getProgram(hash));
		if (!program)
		{
			checked = 0;
			return;
		}
		if (checked == program) return;

		const bool price[] = { HasBonusCashPrice(kBonusHorseItems[0]), HasBonusCashPrice(kBonusHorseItems[1]) };
		if (!price[0] && !price[1]) return;

		vector<uint8_t *> pages;
		vector<uint8_t> code;
		if (!ReadProgramCode(program, pages, code)) return;
		const auto size = static_cast<uint32_t>(code.size());
		checked = program;

		BonusPriceCall hits[2][2] = {};
		if (!FindBonusPriceCalls(code, hits)) return;

		for (unsigned horse = 0; horse < 2; ++horse)
		{
			if (!price[horse]) continue;
			uint32_t changed = 0;
			for (; changed < 2; ++changed)
			{
				if (!WritePriceMultiplier(pages.data(), size, hits[horse][changed], false))
					break;
			}
			if (changed == 2) continue;
			while (changed > 0)
				WritePriceMultiplier(pages.data(), size, hits[horse][--changed], true);
		}
	}

	static int TryPatch(GetScrProgramFn getProgram, uint32_t hash)
	{
		__try
		{
			uint8_t *prog = (uint8_t *)getProgram(hash);
			if (!prog) return ST_NOT_LOADED;
			uint8_t **pages = *(uint8_t ***)(prog + 0x10);
			uint32_t size   = *(uint32_t *)(prog + 0x1C);
			if (!pages || size < 0x1000 || size > 0x4000000) return ST_MISMATCH;

			uint8_t *dst = FindPatchSite(pages, size);
			if (!dst) return ST_MISMATCH;
			if (memcmp(dst, kPatch, sizeof(kPatch)) == 0) return ST_ALREADY;

			DWORD oldProt = 0, tmp = 0;
			if (!VirtualProtect(dst, sizeof(kPatch), PAGE_EXECUTE_READWRITE, &oldProt)) return ST_WRITE_FAIL;
			memcpy(dst, kPatch, sizeof(kPatch));
			VirtualProtect(dst, sizeof(kPatch), oldProt, &tmp);
			return ST_PATCHED;
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
			return ST_FAULT;
		}
	}

	void Tick()
	{
		static DWORD last = 0;
		DWORD now = GetTickCount();
		if (now - last < 250) return;
		last = now;

		static bool resolved = false;
		static GetScrProgramFn fn = nullptr;
		if (!resolved)
		{
			resolved = true;
			fn = ResolveGetProgram();
		}
		if (!fn) return;

		static const uint32_t hash = Joaat("shop_horse_shop_sp");
		TryPatch(fn, hash);
		if (!NETWORK::NETWORK_IS_SESSION_ACTIVE() && !NETWORK::NETWORK_IS_GAME_IN_PROGRESS())
			TryBonusPricePatch(fn, hash);
	}
}

void StoryHorseRename_Tick() { StoryHorseRename::Tick(); }

namespace ShopScript
{
	using StoryHorseRename::GetScrProgramFn;

	static constexpr uint32_t kShopCost = joaat_hash("COST_SHOP_DEFAULT");
	static constexpr uint32_t kCash = joaat_hash("CURRENCY_CASH");
	static constexpr size_t kMaxCosts = 15;

	struct CostEntry
	{
		uint64_t currency;
		uint64_t amount;
	};

	struct AcquireCost
	{
		uint64_t fields[3];
		uint64_t count;
		uint64_t capacity;
		CostEntry entries[kMaxCosts];
		uint64_t additionalCount;
		uint64_t additionalCapacity;
	};
	static_assert(sizeof(AcquireCost) == 37 * sizeof(uint64_t), "Acquire cost layout");

	static CostEntry *FindCashEntry(AcquireCost &cost)
	{
		const uint32_t count = static_cast<uint32_t>(cost.count);
		if (count > kMaxCosts) return nullptr;
		for (uint32_t i = 0; i < count; ++i)
		{
			if (static_cast<uint32_t>(cost.entries[i].currency) == kCash)
				return &cost.entries[i];
		}
		return nullptr;
	}

	static bool GetLiveTable(GetScrProgramFn getProgram, uint32_t script,
		scrNativeHandler *&table, uint32_t &count, uintptr_t *liveProgram = nullptr)
	{
		table = nullptr;
		if (!getProgram) return false;

		uintptr_t program = 0;
		__try
		{
			program = reinterpret_cast<uintptr_t>(getProgram(script));
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
			return false;
		}

		if (liveProgram) *liveProgram = program;
		uint32_t name = 0;
		return program && Satchel_Read(program + 0x58, name) && name == script &&
			Satchel_Read(program + 0x2C, count) && count > 0 && count <= 4096 &&
			Satchel_Read(program + 0x40, table) && table &&
			(reinterpret_cast<uintptr_t>(table) % alignof(scrNativeHandler) == 0);
	}

	static bool ExchangeSlot(scrNativeHandler *slot, scrNativeHandler from, scrNativeHandler to)
	{
		DWORD protection = 0;
		if (!VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &protection)) return false;
		const auto previous = InterlockedCompareExchangePointer(
			reinterpret_cast<void *volatile *>(slot), reinterpret_cast<void *>(to),
			reinterpret_cast<void *>(from));
		DWORD ignored = 0;
		VirtualProtect(slot, sizeof(*slot), protection, &ignored);
		return previous == reinterpret_cast<void *>(from);
	}

	struct PricePatch
	{
		uint8_t *address = nullptr;
		size_t size = 0;
		uint8_t original[8] = {};
		uint8_t replacement[8] = {};
	};

	struct PriceHook
	{
		scrNativeHandler s_round = nullptr;
		scrNativeHandler *s_roundSlot = nullptr;
		PricePatch s_price;
		bool s_multiplierFirst = false;

		bool Round(scrNativeCallContext *ctx, uint32_t &item) const
		{
			if (ctx->m_ArgCount != 3)
			{
				s_round(ctx);
				return false;
			}

			const int32_t base = ctx->GetArg<int32_t>(s_multiplierFirst ? 1 : 0);
			const float multiplier = ctx->GetArg<float>(s_multiplierFirst ? 0 : 1);
			item = ctx->GetArg<uint32_t>(2);
			const float total = static_cast<float>(base) * multiplier;
			uint64_t arg = 0;
			memcpy(&arg, &total, sizeof(total));
			scrNativeCallContext round = {};
			round.m_ReturnValue = ctx->m_ReturnValue;
			round.m_ArgCount = 1;
			round.m_Args = &arg;
			s_round(&round);
			return true;
		}

		bool FindPricePatch(const vector<uint8_t> &code, const vector<scrNativeHandler> &entries,
			PricePatch &patch, uint32_t &offset, size_t &nativeIndex, bool &multiplierFirst, bool strict)
		{
			bool found = false;
			for (uint32_t pos = 0; pos + 22 <= code.size(); ++pos)
			{
				const auto *p = code.data() + pos;
				if (p[0] != 0x66 || p[1] != 0 || p[2] != 0x37 ||
					StoryHorseRename::ReadOperand(p + 3) != ShopScript::kShopCost)
					continue;
				unsigned call = 7;
				if (p[call] == 0x6F && p[call + 1] == 1 && p[call + 2] == 0)
					call += 3;
				else
				{
					if (p[call] == 0x09) ++call;
					else if (!strict && p[call] == 0x6D && p[call + 1] == 1) call += 2;
					else continue;

					if (p[call] == 0x2F) ++call;
					else if (!strict && p[call] == 0x6D && p[call + 1] == 0) call += 2;
					else continue;
				}
				if (p[call] != 0x66 || p[call + 1] != 1 || p[call + 2] != 0x39) continue;
				call += 2;
				const uint32_t target = uint32_t(p[call + 1]) | (uint32_t(p[call + 2]) << 8) |
					(uint32_t(p[call + 3]) << 16);
				if (target + 2 > code.size() || code[target] != 0x22 || code[target + 1] != 5)
					continue;
				unsigned start = call + 4;
				if (pos + start + 8 > code.size() || p[start] != 0x36) continue;
				const bool first = p[start + 1] == 0x24;
				if (first && (pos < 2 || p[-2] != 0x66)) continue;
				if (!first && (p[start + 1] != 0x66 || p[start + 3] != 0x24)) continue;
				const uint8_t multiplierSlot = first ? p[-1] : p[start + 2];
				if (strict ? multiplierSlot != 4 : (multiplierSlot < 4 || multiplierSlot > 6)) continue;
				const unsigned native = start + (first ? 2 : 4);
				if (p[native] != 0x03 || p[native + 1] != 5) continue;
				const size_t le = p[native + 2] | (size_t(p[native + 3]) << 8);
				const size_t be = p[native + 3] | (size_t(p[native + 2]) << 8);
				const size_t index = le < entries.size() && entries[le] == s_round ? le : be;
				if (index >= entries.size() || entries[index] != s_round) continue;

				unsigned end = native + 4;
				if (pos + end + 7 > code.size()) continue;
				if (p[end] == 0x67 && p[end + 2] == 0x66 && p[end + 1] == p[end + 3]) end += 4;
				if (p[end] != 0x50 || p[end + 1] != 2 || p[end + 2] != 1) continue;
				if (found) return false;

				patch.size = native + 4 - start;
				memcpy(patch.original, p + start, patch.size);
				memcpy(patch.replacement, patch.original, patch.size);
				patch.replacement[0] = 0x66;
				patch.replacement[1] = first ? 0 : p[start + 2];
				if (!first)
				{
					patch.replacement[2] = 0x66;
					patch.replacement[3] = 0;
				}
				patch.replacement[native + 1 - start] = 13;
				offset = pos + start;
				nativeIndex = index;
				multiplierFirst = first;
				found = true;
			}
			return found;
		}

		static bool WritePricePatch(const PricePatch &patch, bool restore)
		{
			const uint8_t *from = restore ? patch.replacement : patch.original;
			const uint8_t *to = restore ? patch.original : patch.replacement;
			uint8_t current[8] = {};
			if (!Satchel_Read(reinterpret_cast<uintptr_t>(patch.address), current, patch.size)) return false;
			if (memcmp(current, to, patch.size) == 0) return true;
			if (memcmp(current, from, patch.size) != 0) return false;
			DWORD protect = 0, ignored = 0;
			if (!VirtualProtect(patch.address, patch.size, PAGE_READWRITE, &protect)) return false;
			memcpy(patch.address, to, patch.size);
			VirtualProtect(patch.address, patch.size, protect, &ignored);
			return true;
		}

		void Install(uintptr_t program, scrNativeHandler *table,
			const vector<scrNativeHandler> &entries, scrNativeHandler replacement, bool strict)
		{
			vector<uint8_t *> pages;
			vector<uint8_t> code;
			if (!s_round || !StoryHorseRename::ReadProgramCode(program, pages, code)) return;
			const auto size = static_cast<uint32_t>(code.size());

			PricePatch patch = {};
			uint32_t offset = 0;
			size_t index = 0;
			bool first = false;
			if (!FindPricePatch(code, entries, patch, offset, index, first, strict) ||
				(offset & 0x3FFF) + patch.size > 0x4000)
				return;

			patch.address = StoryHorseRename::CodePtr(pages.data(), size, offset);
			if (!patch.address || !ShopScript::ExchangeSlot(&table[index], s_round, replacement)) return;
			s_roundSlot = &table[index];
			s_multiplierFirst = first;
			if (WritePricePatch(patch, false)) s_price = patch;
			else if (ShopScript::ExchangeSlot(s_roundSlot, replacement, s_round))
				s_roundSlot = nullptr;
		}

		bool Restore(bool live, scrNativeHandler replacement)
		{
			if (live)
			{
				if (s_price.address && !WritePricePatch(s_price, true)) return false;
				s_price = {};
				if (s_roundSlot)
				{
					scrNativeHandler current = nullptr;
					if (!Satchel_Read(reinterpret_cast<uintptr_t>(s_roundSlot), current) ||
						(current == replacement && !ShopScript::ExchangeSlot(s_roundSlot, current, s_round)))
						return false;
				}
			}
			s_price = {};
			s_roundSlot = nullptr;
			return true;
		}
	};
}

namespace HorseSalePrices
{
	static constexpr uint32_t clay = joaat_hash("clemenscove");
	static constexpr uint32_t stable = joaat_hash("shop_horse_shop_sp");
	static constexpr uint32_t sellCost = 0x30AA1CF3;
	static scrNativeHandler getModel = nullptr;
	static bool active = false;
	static int pendingCents = 0;

	static int BaseCents(uint32_t model)
	{
		const auto *horse = FindOnline(model);
		return horse ? horse->baseCents : 0;
	}

	static int MappedCents(int donor, Ped ped)
	{
		if (donor < 0 || donor >= F_COUNT) return 0;
		const auto &entry = g_map[donor];
		const int i = entry.ownerSlot;
		if (!entry.valid || i < 0 || i >= kSlots || (ped && SlotPed(i) != ped)) return 0;
		const auto slot = ReadSlot(i);
		if (!slot.ok || !slot.state || slot.gender != entry.gender) return 0;
		if (DonorOfPair(slot.breed, slot.model) != donor &&
			(!ped || slot.model != entry.realModel || slot.breed != entry.realBreed)) return 0;
		return BaseCents(entry.realModel);
	}

	struct Binding
	{
		uint64_t hash;
		scrNativeHandler replacement;
		scrNativeHandler original = nullptr;
		scrNativeHandler *table = nullptr;
		uint32_t index = 0;

		void Sync(scrNativeHandler *live, uint32_t count, bool enable, GetNativeHandlerFn lookup)
		{
			scrNativeHandler current = nullptr;
			if (live && table == live && index < count && Satchel_Read(uintptr_t(live + index), current) &&
				current == replacement)
			{
				if (!enable && ShopScript::ExchangeSlot(live + index, replacement, original)) table = nullptr;
				return;
			}
			table = nullptr;
			if (!live || !enable || !lookup) return;
			if (!original) original = lookup(hash);
			if (!original) return;
			vector<scrNativeHandler> entries(count);
			if (!Satchel_Read(uintptr_t(live), entries.data(), count * sizeof(*live))) return;
			for (index = 0; index < count; ++index)
			{
				if (entries[index] != original && entries[index] != replacement) continue;
				if (entries[index] == replacement || ShopScript::ExchangeSlot(live + index, original, replacement))
					table = live;
				return;
			}
		}
	};

	static void Bonding(scrNativeCallContext *ctx);
	static void RoundSale(scrNativeCallContext *ctx);
	static void SellPrice(scrNativeCallContext *ctx);
	static Binding rankCall{ 0xA4C8E23E29040DE0ull, Bonding };
	static Binding roundCall{ 0xF2DB717A73826179ull, RoundSale };
	static Binding sellCall{ 0x7A62A2EEDE1C3766ull, SellPrice };

	static void Bonding(scrNativeCallContext *ctx)
	{
		pendingCents = 0;
		if (!active || !getModel || !roundCall.table || ctx->m_ArgCount != 2 || !ctx->m_Args ||
			!ctx->m_ReturnValue || ctx->GetArg<int>(1) != 7) return rankCall.original(ctx);

		uint64_t horse = ctx->m_Args[0], model = 0;
		rankCall.original(ctx);
		const int rank = *static_cast<const int *>(ctx->m_ReturnValue);
		if (!horse || rank < 0 || rank > 4) return;
		scrNativeCallContext query = {};
		query.m_ArgCount = 1;
		query.m_Args = &horse;
		query.m_ReturnValue = &model;
		getModel(&query);
		int base = BaseCents(uint32_t(model));
		if (!base) base = MappedCents(HorseDonor(uint32_t(model)), Ped(horse));
		static constexpr int percent[] = { 4, 8, 12, 20, 30 };
		pendingCents = base * percent[rank] / 100;
	}

	static void RoundSale(scrNativeCallContext *ctx)
	{
		const int price = pendingCents;
		pendingCents = 0;
		if (!active || !price || ctx->m_ArgCount != 1 || !ctx->m_Args || !ctx->m_ReturnValue)
			return roundCall.original(ctx);
		const float value = float(price);
		uint64_t arg = 0;
		memcpy(&arg, &value, sizeof(value));
		scrNativeCallContext sale = {};
		sale.m_ArgCount = 1;
		sale.m_Args = &arg;
		sale.m_ReturnValue = ctx->m_ReturnValue;
		roundCall.original(&sale);
	}

	static uintptr_t checkedShop = 0;
	static uint8_t *bonusRule = nullptr;

	static uint32_t FindBonusRule(const vector<uint8_t> &code, uint8_t matchResult)
	{
		constexpr uint8_t head[] = { 0x22, 1, 3, 0, 0, 0x66, 0, 0x3C, 2, 0 };
		const uint8_t tail[] = { 0x68, 7, 0, matchResult, 0x50, 1, 1, 0x68, 0, 0, 0x2F, 0x50, 1, 1 };
		uint32_t result = 0;
		for (uint32_t i = 0; i + sizeof(head) + 12 + sizeof(tail) <= code.size(); ++i)
		{
			const auto *p = code.data() + i;
			if (*p != head[0] || memcmp(p, head, sizeof(head))) continue;
			const auto *cases = p + sizeof(head);
			if (StoryHorseRename::ReadOperand(cases) != StoryHorseRename::kBonusHorseItems[1] ||
				StoryHorseRename::ReadOperand(cases + 6) != StoryHorseRename::kBonusHorseItems[0] ||
				cases[4] != 9 || cases[5] || cases[10] != 3 || cases[11] ||
				memcmp(cases + 12, tail, sizeof(tail))) continue;
			if (result) return 0;
			result = i + sizeof(head) + 12 + 3;
		}
		return result;
	}

	static void SyncBonusRule(uintptr_t program, bool enable)
	{
		constexpr uint8_t yes = 0x09, no = 0x2F;
		if (program != checkedShop)
		{
			checkedShop = 0;
			bonusRule = nullptr;
		}
		if (!program || (!enable && !bonusRule)) return;
		uint8_t current = 0;
		if (enable && checkedShop && (!bonusRule ||
			(Satchel_Read(uintptr_t(bonusRule), current) && current == no))) return;

		vector<uint8_t *> pages;
		vector<uint8_t> code;
		if (!StoryHorseRename::ReadProgramCode(program, pages, code)) return;
		const uint32_t offset = FindBonusRule(code, enable ? yes : no);
		auto *op = offset ? StoryHorseRename::CodePtr(pages.data(), static_cast<uint32_t>(code.size()), offset) : nullptr;
		if (enable)
		{
			checkedShop = program;
			bonusRule = op && StoryHorseRename::WritePriceOpcode(op, yes, no) ? op : nullptr;
		}
		else
		{
			if (op == bonusRule && !StoryHorseRename::WritePriceOpcode(op, no, yes)) return;
			checkedShop = 0;
			bonusRule = nullptr;
		}
	}

	static void SellPrice(scrNativeCallContext *ctx)
	{
		if (!active || ctx->m_ArgCount != 3 || !ctx->m_Args || !ctx->m_ReturnValue ||
			ctx->GetArg<uint32_t>(1) != sellCost) return sellCall.original(ctx);
		const auto item = ctx->GetArg<uint32_t>(0);
		int base = bonusRule ? StableUnlocker::BonusResaleCents(item) : 0;
		if (!base && g_donorMode)
		{
			for (int d = 0; d < F_COUNT; ++d)
				if (kDonors[d].item == item) { base = MappedCents(d, 0); break; }
		}
		auto *out = ctx->GetArg<uint64_t *>(2);
		if (!base || !out || uint32_t(out[4]) != 10) return sellCall.original(ctx);
		out[3] = 1;
		out[5] = ShopScript::kCash;
		out[6] = uint32_t(base);
		*static_cast<uint32_t *>(ctx->m_ReturnValue) = 1;
	}

	static void Update(bool enable)
	{
		pendingCents = 0;
		static ULONGLONG next = 0;
		if (!enable && !active && !rankCall.table && !roundCall.table && !sellCall.table && !bonusRule) return;
		const auto now = GetTickCount64();
		if (enable && active && now < next) return;
		next = now + 100;
		active = enable;
		static const auto program = StoryHorseRename::ResolveGetProgram();
		static const auto lookup = ResolveNativeHandlerLookup();
		if (!program || !lookup) return;
		const bool onlinePrices = enable && g_enabled;
		if (onlinePrices && !getModel) getModel = lookup(0xDA76A9F39210D365ull);

		scrNativeHandler *table = nullptr;
		uint32_t count = 0;
		if (!ShopScript::GetLiveTable(program, clay, table, count)) table = nullptr;
		roundCall.Sync(table, count, onlinePrices && getModel, lookup);
		rankCall.Sync(table, count, onlinePrices && roundCall.table, lookup);
		uintptr_t shop = 0;
		if (!ShopScript::GetLiveTable(program, stable, table, count, &shop)) table = nullptr;
		sellCall.Sync(table, count, enable, lookup);
		SyncBonusRule(table ? shop : 0, enable && g_stableUnlocker && sellCall.table);
	}
}

namespace HorseFence
{
	static constexpr uint32_t script = joaat_hash("clemenscove");
	static constexpr char sellNamed[] = "SHOP_HORSE_FENCE_SELL_NAMED";
	static constexpr char literal[] = "LITERAL_STRING";
	static scrNativeHandler format = nullptr;
	static scrNativeHandler *installed = nullptr;
	static uint32_t index = 0;
	static uint64_t nameToken = 0;
	static string savedName;

	static Ped vendor = 0;
	static bool visiting = false;
	static ULONGLONG nextVendor = 0;

	static bool IsClay(Ped ped)
	{
		return ped && ENTITY::DOES_ENTITY_EXIST(ped) && ENTITY::GET_ENTITY_MODEL(ped) == clayModel;
	}

	static bool TradeUnlocked()
	{
		return WorldMarkers::StoryMissionState(1835011, 19) >= 5 && !GAMEPLAY::GET_MISSION_FLAG() &&
			SCRIPT::_GET_NUMBER_OF_INSTANCES_OF_SCRIPT_WITH_NAME_HASH(joaat_hash("grays2")) == 0;
	}

	static bool CanTrade(bool delivering)
	{
		if (!enabled || !visiting || !IsClay(vendor) || !ENTITY::IS_ENTITY_VISIBLE(vendor) ||
			PED::IS_PED_DEAD_OR_DYING(vendor, TRUE) || PED::IS_PED_FATALLY_INJURED(vendor) ||
			PED::IS_PED_INJURED(vendor) || DLC2::GET_IS_LOADING_SCREEN_ACTIVE() || !TradeUnlocked()) return false;
		const Ped player = PLAYER::PLAYER_PED_ID();
		if (!player || !ENTITY::DOES_ENTITY_EXIST(player)) return false;
		const auto p = ENTITY::GET_ENTITY_COORDS(player, TRUE, TRUE);
		const auto v = ENTITY::GET_ENTITY_COORDS(vendor, TRUE, TRUE);
		const float dx = p.x - v.x, dy = p.y - v.y, dz = p.z - v.z;
		return dx * dx + dy * dy + dz * dz <= (delivering ? 25.0f : 6.66f);
	}

	static Ped FindClay()
	{
		Ped ped = 0;
		auto *slot = getStaticPtr("clemenscove", 178 + 22);
		if (slot && Satchel_Read(uintptr_t(slot), ped) && IsClay(ped)) return ped;
		if (IsClay(vendor)) return vendor;
		int nearby[256];
		const int count = SafeWorldGetAllPeds(nearby, _countof(nearby));
		for (int i = 0; i < count && i < int(_countof(nearby)); ++i)
		{
			ped = nearby[i];
			if (!IsClay(ped)) continue;
			const auto pos = ENTITY::GET_ENTITY_COORDS(ped, TRUE, TRUE);
			const float x = pos.x - 717.0f, y = pos.y + 828.0f;
			if (x * x + y * y <= 10000.0f) return ped;
		}
		return 0;
	}

	struct PastureHorse
	{
		ShopHorse horse = {};
		int gender = -1;
		int point = 0;
		int offer = -1;
		vector<HorseEntry> variants;
		size_t drawn = 0;
		bool rotate = false;
		int sex = -1;
		Ped previous = 0;
		bool requested = false;
		bool available = false;
		bool hadCarryBlock = false;
		ULONGLONG nextBrandCheck = 0;
		int64_t restock = 0;
		ULONGLONG nextActivity = 0;

		bool IsBraithwaite() const { return variants.front().braithwaite; }
	};
	static vector<PastureHorse> pasture;
	static size_t cursor = 0;

	static constexpr int cannotBeMounted = 136, blockLeading = 300, blockFocus = 301;
	static constexpr int blockHorsePrompts = 412, blockMountPrompt = 419;
	static constexpr int blockPlayerEntry = 0, blockCarriables = 34;

	static void SetStockInteractions(Ped ped, bool locked)
	{
		TRANSPORT::_0xBA8818212633500A(ped, blockPlayerEntry, locked);
		for (int flag : {cannotBeMounted, blockLeading, blockFocus, blockHorsePrompts, blockMountPrompt})
			PED::SET_PED_CONFIG_FLAG(ped, flag, locked);
		PED::_0xFD6943B6DF77E449(ped, !locked);
	}

	static void LockStock(PastureHorse &h, bool locked)
	{
		constexpr int mount = 1, interact = 5, transfer = 6, lead = 11, block = 0, hide = 1;
		const Ped ped = h.horse.ped;
		SetStockInteractions(ped, locked);
		if (locked) h.hadCarryBlock = ENTITY::_0x808077647856DE62(ped, blockCarriables) != 0;
		if (!h.hadCarryBlock) ENTITY::_0x18FF3110CF47115D(ped, blockCarriables, locked);
		const Player player = PLAYER::PLAYER_ID();
		for (int prompt : {mount, interact, transfer, lead})
		{
			PLAYER::_0xA3DB37EDF9A74635(player, ped, prompt, block, locked);
			PLAYER::_0xA3DB37EDF9A74635(player, ped, prompt, hide, locked);
		}
	}

	static void Release(PastureHorse &h)
	{
		if (h.requested) STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(h.horse.model);
		if (ShopHorseExists(h.horse))
		{
			LockStock(h, false);
			ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&h.horse.ped);
		}
		h.horse.ped = 0;
		h.nextBrandCheck = 0;
		h.requested = false;
		h.available = false;
		h.nextActivity = 0;
	}

	static void StartRestock(PastureHorse &h)
	{
		if (!h.restock) h.restock = int64_t(TIME::_0x78FD8BE812E436B2()) + 86400;
		h.available = false;
	}

	static void OutOfStock(PastureHorse &h)
	{
		h.previous = 0;
		h.sex = -1;
		h.rotate = true;
		StartRestock(h);
		Release(h);
	}

	struct PasturePoint { float x, y; };
	static constexpr PasturePoint pasturePoints[] = {
		{699,-838}, {704,-839}, {709,-838}, {714,-838}, {719,-838},
		{703,-844}, {708,-843}, {713,-844}, {718,-843}, {723,-844},
		{706,-848}, {711,-849}, {716,-848}, {721,-849}, {725,-848},
		{708,-853}, {713,-854}, {718,-853}, {723,-854}, {727,-853},
		{710,-858}, {715,-859}, {720,-858}, {725,-859}, {729,-858},
		{712,-863}, {717,-864}, {722,-863}, {728,-864},
		{715,-869}, {720,-869}, {725,-868}
	};
	static constexpr int pointCount = _countof(pasturePoints);

	static bool FreePasturePoint(int index, Vector3 &position)
	{
		const auto &point = pasturePoints[index];
		float z = 0.0f;
		if (!GAMEPLAY::GET_GROUND_Z_FOR_3D_COORD(point.x, point.y, 56.0f, &z, FALSE) ||
			z < 46 || z > 53 || PED::IS_ANY_PED_NEAR_POINT(point.x, point.y, z, 3.8f)) return false;
		position = {point.x, point.y, z};
		return true;
	}

	static bool Inside(const Vector3 &pos)
	{
		static constexpr PasturePoint fence[] = {
			{691,-832}, {724,-832}, {731,-848}, {736,-868}, {724,-876},
			{716,-877}, {709,-873}, {700,-848}, {691,-839}
		};
		bool inside = false;
		for (size_t i = 0, j = _countof(fence) - 1; i < _countof(fence); j = i++)
		{
			const auto &a = fence[i], &b = fence[j];
			if ((a.y > pos.y) != (b.y > pos.y) &&
				pos.x < a.x + (pos.y - a.y) * (b.x - a.x) / (b.y - a.y))
				inside = !inside;
		}
		return inside;
	}

	static bool Taken(Ped ped)
	{
		if (invoke<Ped>(0xB676EFDA03DADA52ull, ped, FALSE)) return true;
		for (int i = 0; i < kSlots; ++i)
			if (SlotPed(i) == ped) return true;
		return false;
	}

	static string RegularPrice(const string &model, int price)
	{
		for (const auto &group : pasture)
		{
			if (group.IsBraithwaite()) continue;
			for (const auto &variant : group.variants)
				if (!_stricmp(variant.model.c_str(), model.c_str()))
					return variant.price != price ? variant.priceDisplay : string{};
		}
		return {};
	}

	static int StockGender(int offer)
	{
		for (const auto &h : pasture)
			if (h.offer == offer) return h.available ? h.sex : -1;
		return -1;
	}

	static Ped StockPed(int offer, DWORD model)
	{
		for (const auto &h : pasture)
		{
			if (h.offer != offer || h.horse.model != model || !h.available || !ShopHorseExists(h.horse)) continue;
			const Ped ped = h.horse.ped;
			if (!ENTITY::IS_ENTITY_VISIBLE(ped) || PED::IS_PED_DEAD_OR_DYING(ped, TRUE) || Taken(ped) || PED::_0x9682F850056C9ADE(ped) ||
				!PED::_0xA0BC8FAED8CFEB3C(ped) || !Inside(ENTITY::GET_ENTITY_COORDS(ped, TRUE, TRUE))) return 0;
			return ped;
		}
		return 0;
	}

	static void Sold(int offer, Ped ped)
	{
		for (auto &h : pasture)
		{
			if (h.offer != offer || h.horse.ped != ped) continue;
			LockStock(h, false);
			h.horse.ped = 0;
			return OutOfStock(h);
		}
	}

	static void PickHorse(PastureHorse &h)
	{
		auto &v = h.variants;
		if (h.drawn == v.size()) h.drawn = 0;
		size_t pick = h.drawn + size_t(rand()) % (v.size() - h.drawn);
		if (!h.drawn && v.size() > 1 && h.horse.model == Joaat(v[pick].model.c_str()))
			pick = (pick + 1 + size_t(rand()) % (v.size() - 1)) % v.size();
		swap(v[h.drawn], v[pick]);
		const auto &choice = v[h.drawn++];
		g_stables[stableIndex].horses[h.offer] = choice;
		h.horse.model = Joaat(choice.model.c_str());
		h.gender = choice.gender;
		h.rotate = false;
	}

	static void Configure()
	{
		vector<PastureHorse> next;
		if (stableIndex >= 0)
		{
			auto &menu = g_stables[stableIndex].horses;
			vector<HorseEntry> offers;
			offers.swap(menu);
			stable_partition(offers.begin(), offers.end(), [](const HorseEntry &e) { return e.braithwaite; });
			for (const auto &offer : offers)
			{
				const DWORD model = Joaat(offer.model.c_str());
				if (!STREAMING::IS_MODEL_IN_CDIMAGE(model) || !STREAMING::IS_MODEL_VALID(model) ||
					!invoke<BOOL>(0x772A1969F649E902ull, model)) continue;
				if (offer.fenceBreed)
				{
					auto group = find_if(next.begin(), next.end(), [&](const PastureHorse &h) {
						return h.IsBraithwaite() == offer.braithwaite && h.variants.front().fenceBreed == offer.fenceBreed;
					});
					if (group != next.end())
					{
						group->variants.push_back(offer);
						continue;
					}
				}
				next.emplace_back();
				auto &h = next.back();
				h.offer = int(menu.size());
				h.point = int(next.size() - 1) * 13 % pointCount;
				h.variants.push_back(offer);
				menu.emplace_back();
			}
			for (auto &h : next)
			{
				const auto key = h.variants.front().fenceBreed;
				auto old = find_if(pasture.begin(), pasture.end(), [&](const PastureHorse &p) {
					if (p.IsBraithwaite() != h.IsBraithwaite() || p.variants.front().fenceBreed != key) return false;
					return key || (p.horse.model == Joaat(h.variants.front().model.c_str()) && p.gender == h.variants.front().gender);
				});
				if (old != pasture.end())
				{
					auto same = find_if(h.variants.begin(), h.variants.end(), [&](const HorseEntry &e) {
						return Joaat(e.model.c_str()) == old->horse.model && e.gender == old->gender;
					});
					if (same != h.variants.end())
					{
						swap(*same, h.variants.front());
						swap(old->variants, h.variants);
						old->offer = h.offer;
						h = std::move(*old);
						pasture.erase(old);
						h.drawn = 1;
						menu[h.offer] = h.variants.front();
						continue;
					}
				}
				PickHorse(h);
			}
		}
		for (auto &h : pasture) Release(h);
		pasture.swap(next);
		cursor = 0;
	}

	static void SpawnInPasture(PastureHorse &h, const Vector3 &player)
	{
		if (h.restock && int64_t(TIME::_0x78FD8BE812E436B2()) < h.restock) return;
		if (h.rotate)
		{
			if (g_activeStableIndex == stableIndex) return;
			PickHorse(h);
		}
		const DWORD model = h.horse.model;
		if (h.previous)
		{
			const Ped prev = h.previous;
			h.previous = 0;
			if (ShopHorseExists({prev, model}))
			{
				if (PED::IS_PED_DEAD_OR_DYING(prev, TRUE) || Taken(prev) ||
					!Inside(ENTITY::GET_ENTITY_COORDS(prev, TRUE, TRUE)) ||
					ENTITY::IS_ENTITY_A_MISSION_ENTITY(prev)) return OutOfStock(h);
				ENTITY::SET_ENTITY_AS_MISSION_ENTITY(prev, TRUE, FALSE);
				h.horse.ped = prev;
				LockStock(h, true);
				return;
			}
		}
		if (!h.requested)
		{
			STREAMING::REQUEST_MODEL(model, FALSE);
			h.requested = true;
		}
		if (!STREAMING::HAS_MODEL_LOADED(model)) return;
		Vector3 point = {};
		for (int tries = 0; !FreePasturePoint(h.point, point); ++tries)
		{
			h.point = (h.point + 7) % pointCount;
			if (tries == 4) return;
		}
		const float x = point.x, y = point.y, z = point.z;
		const float dx = x - player.x, dy = y - player.y;
		if (h.restock && (dx * dx + dy * dy < 100.0f || CAM::IS_SPHERE_VISIBLE(x, y, z + 1.0f, 2.5f)))
		{
			h.point = (h.point + 7) % pointCount;
			return;
		}
		const Ped ped = PED::CREATE_PED(model, x, y, z, float(rand() % 360), FALSE, TRUE, FALSE, FALSE);
		STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(model);
		h.requested = false;
		if (!ped || !ENTITY::DOES_ENTITY_EXIST(ped)) return;
		if (!ENTITY::IS_ENTITY_A_MISSION_ENTITY(ped)) ENTITY::SET_ENTITY_AS_MISSION_ENTITY(ped, TRUE, FALSE);
		h.horse.ped = ped;
		h.restock = 0;
		PED::SET_PED_VISIBLE(ped, TRUE);
		ENTITY::_0x9587913B9E772D29(ped, TRUE);
		if (h.sex < 0) h.sex = h.gender >= 0 ? h.gender : rand() % 2;
		invoke<Void>(0x5653AB26C82938CFull, ped, 0xA28B, h.sex == 1 ? 0.0f : 1.0f);
		if (h.IsBraithwaite())
		{
			Braithwaite::ApplyBrand(ped);
			h.nextBrandCheck = GetTickCount64() + 1500;
		}
		else PED::_0xCC8CA3E88256E58F(ped, FALSE, TRUE, TRUE, FALSE, FALSE);
		PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(ped, FALSE);
		ANIMALTUNING::_0xAEB97D84CDF3C00B(ped, FALSE);
		LockStock(h, true);
	}

	static void Tend(PastureHorse &h, const Vector3 &player, ULONGLONG now)
	{
		const Ped ped = h.horse.ped;
		if (!ped) return SpawnInPasture(h, player);
		if (!ShopHorseExists(h.horse) || PED::IS_PED_DEAD_OR_DYING(ped, TRUE))
			return OutOfStock(h);
		if (!PED::GET_PED_CONFIG_FLAG(ped, cannotBeMounted, TRUE) || !PED::GET_PED_CONFIG_FLAG(ped, blockFocus, TRUE) ||
			!PED::GET_PED_CONFIG_FLAG(ped, blockHorsePrompts, TRUE) || !TRANSPORT::_0xF382C92CCC1CCDBC(ped, blockPlayerEntry, TRUE))
			SetStockInteractions(ped, true);
		const Vector3 pos = ENTITY::GET_ENTITY_COORDS(ped, TRUE, TRUE);
		const bool lassoed = PED::_0x9682F850056C9ADE(ped);
		if (!Inside(pos))
		{
			if (Taken(ped)) return OutOfStock(h);
			StartRestock(h);
			const float dx = pos.x - 714.0f, dy = pos.y + 854.0f;
			if (dx * dx + dy * dy > 38.0f * 38.0f || lassoed || int64_t(TIME::_0x78FD8BE812E436B2()) >= h.restock)
				return OutOfStock(h);
			return;
		}
		h.restock = 0;
		h.available = !lassoed && !Taken(ped) && PED::_0xA0BC8FAED8CFEB3C(ped) && ENTITY::IS_ENTITY_VISIBLE(ped);
		if (h.available && h.IsBraithwaite() && now >= h.nextBrandCheck)
		{
			h.nextBrandCheck = now + 3000;
			if (!Braithwaite::HasBrand(ped)) Braithwaite::ApplyBrand(ped);
		}
		if (!h.available || now < h.nextActivity || PED::IS_PED_FLEEING(ped) ||
			PED::IS_PED_USING_ANY_SCENARIO(ped) || PED::IS_PED_INJURED(ped) ||
			PED::IS_PED_RAGDOLL(ped) || ENTITY::GET_ENTITY_SPEED(ped) > 0.4f) return;
		const float x = pos.x - player.x, y = pos.y - player.y;
		if (x * x + y * y < 16.0f) return;
		const int action = rand() % 10;
		h.nextActivity = now + 20000 + rand() % 25000;
		const int hour = TIME::GET_CLOCK_HOURS();
		const bool night = hour >= 20 || hour < 6;
		const Hash activity = action < (night ? 5 : 1) ? joaat_hash("WORLD_ANIMAL_HORSE_SLEEPING_DOMESTIC") :
			action < (night ? 8 : 3) ? joaat_hash("WORLD_ANIMAL_HORSE_RESTING_DOMESTIC") :
			joaat_hash("WORLD_ANIMAL_HORSE_GRAZING_DOMESTIC");
		AI::_0x524B54361229154F(ped, activity, 50000 + rand() % 70000, TRUE, 0, -1.0f, FALSE);
	}

	static void Visit(bool story, ULONGLONG now)
	{
		static ULONGLONG priorityUntil = 0;
		static uint32_t storyThread = 0;
		static bool loading = false;
		if (!story) loading = true;
		const Ped player = story && stableIndex >= 0 ? PLAYER::PLAYER_PED_ID() : 0;
		bool inRange = player && ENTITY::DOES_ENTITY_EXIST(player) && !GAMEPLAY::GET_MISSION_FLAG();
		Vector3 pos = {};
		if (inRange)
		{
			pos = ENTITY::GET_ENTITY_COORDS(player, TRUE, TRUE);
			const float x = pos.x - 711.0f, y = pos.y + 843.5f;
			const float limit = visiting ? 160.0f : 105.0f;
			inRange = x * x + y * y < limit * limit;
		}
		if (!inRange)
		{
			if (visiting)
			{
				for (auto &h : pasture)
				{
					if (ShopHorseExists(h.horse))
					{
						const Ped ped = h.horse.ped;
						if (story && (Taken(ped) || PED::IS_PED_DEAD_OR_DYING(ped, TRUE) ||
							!Inside(ENTITY::GET_ENTITY_COORDS(ped, TRUE, TRUE))))
						{
							OutOfStock(h);
							continue;
						}
						h.previous = ped;
					}
					Release(h);
				}
				visiting = false;
				vendor = 0;
			}
			return;
		}
		if (!visiting || !storyThread)
		{
			uint32_t current = 0;
			constexpr int mainStoryScript = 23 + 1;
			const bool valid = RdG(mainStoryScript, current) && current && current != 0xFFFFFFFFu &&
				SCRIPT::IS_THREAD_ACTIVE(static_cast<int>(current), FALSE);
			if (valid && storyThread ? current != storyThread : loading)
			{
				for (auto &h : pasture)
				{
					h.previous = 0;
					h.restock = 0;
					h.sex = -1;
					h.rotate = true;
				}
			}
			if (valid) storyThread = current;
			loading = false;
		}
		if (!visiting)
		{
			priorityUntil = now + 2000;
			cursor = 0;
			visiting = true;
			nextVendor = 0;
		}
		if (now >= nextVendor)
		{
			nextVendor = now + 750;
			vendor = TradeUnlocked() ? FindClay() : 0;
		}
		if (now < priorityUntil)
		{
			bool waiting = false;
			for (auto &h : pasture)
			{
				if (!h.IsBraithwaite()) break;
				if (h.horse.ped || h.restock) continue;
				SpawnInPasture(h, pos);
				if (!h.horse.ped) waiting = true;
			}
			if (waiting) return;
			priorityUntil = 0;
		}
		for (size_t i = 0; i < 2 && i < pasture.size(); ++i)
		{
			Tend(pasture[cursor], pos, now);
			cursor = (cursor + 1) % pasture.size();
		}
	}

	static string HorseName(uint64_t token)
	{
		if (token && token == nameToken) return savedName;
		Ped horse = 0;
		auto *slot = getStaticPtr("clemenscove", 178 + 24);
		if (slot && Satchel_Read(reinterpret_cast<uintptr_t>(slot), horse) && horse)
			for (int i = 0; i < kSlots; ++i)
				if (SlotPed(i) == horse) return ReadName(i);
		return {};
	}

	static void FormatSale(scrNativeCallContext *ctx)
	{
		if (!enabled || !installed || !ctx->m_Args || !ctx->m_ReturnValue ||
			(ctx->m_ArgCount != 3 && ctx->m_ArgCount != 4)) return format(ctx);
		const uint32_t flags = ctx->GetArg<uint32_t>(0);
		if (flags != 10 && flags != 2) return format(ctx);
		char label[sizeof(sellNamed)];
		if (!Satchel_Read(ctx->m_Args[1], label)) return format(ctx);
		if (flags == 10 && ctx->m_ArgCount == 3 && !memcmp(label, literal, sizeof(literal)))
		{
			char text[64];
			if (!Satchel_Read(ctx->m_Args[2], text) || !text[0] || !memchr(text, 0, sizeof(text))) return format(ctx);
			for (int i = 0; i < kSlots; ++i)
			{
				if (ReadName(i) != text) continue;
				savedName = text;
				format(ctx);
				nameToken = *static_cast<uint64_t *>(ctx->m_ReturnValue);
				return;
			}
			return format(ctx);
		}
		if (memcmp(label, sellNamed, sizeof(label)) || ctx->m_ArgCount != (flags == 10 ? 4u : 3u))
			return format(ctx);

		const auto name = HorseName(flags == 10 ? ctx->m_Args[2] : 0);
		const uint64_t price = ctx->m_Args[ctx->m_ArgCount - 1];
		uint64_t fresh = 0;
		if (!name.empty())
		{
			uint64_t args[] = { 10, uintptr_t(literal), uintptr_t(name.c_str()) };
			scrNativeCallContext input = {};
			input.m_Args = args;
			input.m_ArgCount = _countof(args);
			input.m_ReturnValue = &fresh;
			format(&input);
		}
		uint64_t named[] = { 10, ctx->m_Args[1], fresh, price };
		uint64_t generic[] = { 2, uintptr_t("SHOP_HORSE_FENCE_SELL"), price };
		scrNativeCallContext sale = {};
		sale.m_Args = fresh ? named : generic;
		sale.m_ArgCount = fresh ? _countof(named) : _countof(generic);
		sale.m_ReturnValue = ctx->m_ReturnValue;
		format(&sale);
	}

	static void Update(bool active)
	{
		if (!active && !installed) return;
		static const auto program = StoryHorseRename::ResolveGetProgram();
		scrNativeHandler *table = nullptr;
		uint32_t count = 0;
		const bool live = ShopScript::GetLiveTable(program, script, table, count);
		if (!active || !live || table != installed)
		{
			nameToken = 0;
			savedName.clear();
		}
		scrNativeHandler current = nullptr;
		if (live && table == installed && index < count &&
			Satchel_Read(uintptr_t(table + index), current) && current == FormatSale)
		{
			if (!active && ShopScript::ExchangeSlot(table + index, FormatSale, format)) installed = nullptr;
			return;
		}
		installed = nullptr;
		if (!active || !live) return;
		static const auto lookup = ResolveNativeHandlerLookup();
		if (!lookup) return;
		if (!format) format = lookup(0xFA925AC00EB830B9ull);
		if (!format) return;
		vector<scrNativeHandler> entries(count);
		if (!Satchel_Read(uintptr_t(table), entries.data(), count * sizeof(*table))) return;
		for (index = 0; index < count; ++index)
		{
			if (entries[index] != format && entries[index] != FormatSale) continue;
			if (entries[index] == FormatSale || ShopScript::ExchangeSlot(table + index, format, FormatSale))
				installed = table;
			return;
		}
	}

	static void Tick()
	{
		if (!enabled && !visiting) return Update(false);
		if (visiting && enabled && !pasture.empty())
		{
			Entity target = 0;
			if (invoke<BOOL>(0x3EE1F7A8C32F24E1ull, PLAYER::PLAYER_ID(), &target, TRUE, FALSE) && target)
			{
				for (const auto &h : pasture)
					if (h.horse.ped == target && ShopHorseExists(h.horse))
					{
						CONTROLS::DISABLE_CONTROL_ACTION(0, joaat_hash("INPUT_ENTER"), TRUE);
						CONTROLS::DISABLE_CONTROL_ACTION(0, joaat_hash("INPUT_INTERACT_ANIMAL"), TRUE);
						CONTROLS::DISABLE_CONTROL_ACTION(0, joaat_hash("INPUT_SADDLE_TRANSFER"), TRUE);
						break;
					}
			}
		}
		static ULONGLONG next = 0;
		const auto now = GetTickCount64();
		if (now < next) return;
		next = now + 100;
		const bool story = !DLC2::GET_IS_LOADING_SCREEN_ACTIVE() && !NETWORK::NETWORK_IS_SESSION_ACTIVE() &&
			!NETWORK::NETWORK_IS_GAME_IN_PROGRESS();
		Update(enabled && story);
		Visit(story, now);
	}
}

namespace SaddleStats
{
	using Values = array<int, 5>;
	struct Saddle
	{
		uint32_t item;
		const char *name;
		Values stats;
		bool enabled;
		array<uint32_t, 6> original;
	};

	static Saddle saddles[] = {
		{ 0xD225CCA0, "Boar Mother Hubbard Saddle" },
		{ 0xB5802A5F, "Alligator Ranch Cutter Saddle" },
		{ 0xDE5A2905, "Bear Dakota Saddle" },
		{ 0x2BEA8ED4, "Beaver Roping Saddle" },
		{ 0xC76C46D9, "Panther Trail Saddle" },
		{ 0x353FC03C, "Cougar McClelland Saddle" },
		{ 0x7D795D72, "Rattlesnake Vaquero Saddle" },
		{ 0xAD4A6355, "Nuevo Paraiso Saddle" }
	};
	static bool configured = false;
	static bool legendaryPelts = false;
	static bool active = false;

	static bool Read(const char *ini, Saddle &saddle)
	{
		char line[128];
		DWORD length = GetPrivateProfileStringA("Saddle_Custom_Stats", saddle.name, "", line, sizeof(line), ini);
		if (!length || length >= sizeof(line) - 1) return false;
		Values values = {};
		const char *p = line;
		for (size_t j = 0; j < values.size(); ++j)
		{
			while (*p == ' ' || *p == '\t') ++p;
			if (*p < '0' || *p > '9') return false;
			char *end = nullptr;
			long v = strtol(p, &end, 10);
			if (v < 0 || v > (j == 4 ? 9 : 100)) return false;
			values[j] = int(v);
			p = end;
			while (*p == ' ' || *p == '\t') ++p;
			if (j < 4 && *p++ != '|') return false;
		}
		if (*p && *p != ';') return false;
		saddle.stats = values;
		return true;
	}

	static void Load(const string &ini)
	{
		legendaryPelts = GetPrivateProfileIntA("Config", "Legendary_Pelt/Skin_Saddles", 0, ini.c_str()) == 1 ||
			GetPrivateProfileIntA("Config", "Legendary_Skin/Pelt_Saddles", 0, ini.c_str()) == 1;
		configured = false;
		for (auto &saddle : saddles)
		{
			saddle.enabled = Read(ini.c_str(), saddle);
			configured |= saddle.enabled;
		}
	}

	static constexpr uint32_t slotBase = 0xD5AD1000;
	static constexpr size_t effects = 6;
	static scrNativeHandler listEffects = nullptr;
	static scrNativeHandler readEffect = nullptr;

	static void List(scrNativeCallContext *ctx)
	{
		if (!active || ctx->m_ArgCount != 2 || !ctx->m_Args || !ctx->m_ReturnValue)
			return listEffects(ctx);
		const uint32_t key = ctx->GetArg<uint32_t>(0);
		auto *data = ctx->GetArg<uint64_t *>(1);
		listEffects(ctx);
		if (!data || !*static_cast<uint32_t *>(ctx->m_ReturnValue) ||
			uint32_t(data[0]) != effects || uint32_t(data[1]) < effects) return;
		for (size_t i = 0; i < _countof(saddles); ++i)
		{
			auto &s = saddles[i];
			if (s.item != key || !s.enabled) continue;
			for (size_t j = 0; j < effects; ++j)
			{
				s.original[j] = uint32_t(data[j + 2]);
				data[j + 2] = slotBase + i * effects + j;
			}
			return;
		}
	}

	static void Info(scrNativeCallContext *ctx)
	{
		if (ctx->m_ArgCount != 2 || !ctx->m_Args || !ctx->m_ReturnValue) return readEffect(ctx);
		const uint32_t slot = ctx->GetArg<uint32_t>(0) - slotBase;
		if (slot >= _countof(saddles) * effects) return readEffect(ctx);
		const auto &s = saddles[slot / effects];
		const uint32_t id = s.original[slot % effects];
		if (!id) return readEffect(ctx);
		auto *data = ctx->GetArg<uint64_t *>(1);
		uint64_t args[] = { id, ctx->m_Args[1] };
		auto *saved = ctx->m_Args;
		ctx->m_Args = args;
		readEffect(ctx);
		ctx->m_Args = saved;
		if (!active || !s.enabled || !data || !*static_cast<uint32_t *>(ctx->m_ReturnValue)) return;
		static constexpr uint32_t types[] = {
			0xF2935D5F, 0x45900CD7, 0xCD995CA6, 0x5FB62877, 0x9F69F9E3, 0x7C5A4804
		};
		for (size_t j = 0; j < effects; ++j)
		{
			if (uint32_t(data[1]) != types[j]) continue;
			const int v = s.stats[j < 4 ? j : 4];
			data[2] = uint64_t(v * (j < 4 ? 10 : 100));
			const float rate = j < 4 ? float(v) : (v ? (1001 * v - 10) / 100.f : 0.f);
			memcpy(&data[5], &rate, sizeof(rate));
			return;
		}
	}

	static ShopScript::GetScrProgramFn program = nullptr;

	namespace Pelts
	{
		static scrNativeHandler add = nullptr;
		static scrNativeHandler *installed = nullptr;
		static uint32_t index = 0;
		static constexpr uint32_t trapper = joaat_hash("shop_trapper");
		static constexpr uint32_t stock = 0xAEEE1782;

		static uint32_t Perfect(uint32_t legendary)
		{
			switch (legendary)
			{
			case joaat_hash("PROVISION_BOAR_LEGENDARY_SKIN_PRISTINE"): return 0x91395440;
			case joaat_hash("PROVISION_ALLIGATOR_LEGENDARY_SKIN_PRISTINE"): return 0x9F2344FD;
			case joaat_hash("PROVISION_BEAR_LEGENDARY_FUR_PRISTINE"): return 0x4D0CA201;
			case joaat_hash("PROVISION_BEAVER_LEGENDARY_FUR_PRISTINE"): return 0x32F01C0A;
			case joaat_hash("PROVISION_PANTHER_LEGENDARY_FUR_PRISTINE"): return 0x755F3AFE;
			case joaat_hash("PROVISION_COUGAR_LEGENDARY_FUR_PRISTINE"): return 0x95389BDE;
			default: return 0;
			}
		}

		static void Deposit(scrNativeCallContext *ctx)
		{
			if (!legendaryPelts || !active || ctx->m_ArgCount != 7 || !ctx->m_Args || !ctx->m_ReturnValue ||
				ctx->GetArg<int>(0) != kSatchelStoryInventory || ctx->GetArg<uint32_t>(4) != stock ||
				ctx->GetArg<int>(5) <= 0 || ctx->GetArg<uint32_t>(6) != joaat_hash("ADD_REASON_DEFAULT"))
				return add(ctx);
			const uint32_t perfect = Perfect(ctx->GetArg<uint32_t>(3));
			const uint64_t owner = ctx->m_Args[2];
			add(ctx);
			if (!perfect || !owner || !*static_cast<uint32_t *>(ctx->m_ReturnValue)) return;

			uint64_t guid[4] = {}, result = 0;
			uint64_t args[] = { kSatchelStoryInventory, uintptr_t(guid), owner, perfect,
				stock, 1, joaat_hash("ADD_REASON_DEFAULT") };
			scrNativeCallContext bonus = {};
			bonus.m_ReturnValue = &result;
			bonus.m_ArgCount = _countof(args);
			bonus.m_Args = args;
			add(&bonus);
		}

		static void Update(bool enable)
		{
			if (!add || (!enable && !installed)) return;
			scrNativeHandler *table = nullptr;
			uint32_t count = 0;
			if (!ShopScript::GetLiveTable(program, trapper, table, count))
			{
				installed = nullptr;
				return;
			}
			scrNativeHandler current = nullptr;
			if (installed == table && index < count &&
				Satchel_Read(reinterpret_cast<uintptr_t>(table + index), current) && current == Deposit)
			{
				if (!enable && ShopScript::ExchangeSlot(table + index, Deposit, add)) installed = nullptr;
				return;
			}
			installed = nullptr;
			if (!enable) return;
			vector<scrNativeHandler> entries(count);
			if (!Satchel_Read(reinterpret_cast<uintptr_t>(table), entries.data(), count * sizeof(*table))) return;
			for (uint32_t i = 0; i < count; ++i)
			{
				if (entries[i] != add && entries[i] != Deposit) continue;
				if (entries[i] == Deposit || ShopScript::ExchangeSlot(table + i, add, Deposit))
				{
					installed = table;
					index = i;
				}
				return;
			}
		}
	}

	struct Script
	{
		uint32_t name;
		scrNativeHandler *installed;
		uint32_t first, second;

		void Update(bool enable)
		{
			scrNativeHandler *table = nullptr;
			uint32_t count = 0;
			if (!ShopScript::GetLiveTable(program, name, table, count))
			{
				installed = nullptr;
				return;
			}
			scrNativeHandler a = nullptr, b = nullptr;
			if (enable && installed == table && first < count && second < count &&
				Satchel_Read(reinterpret_cast<uintptr_t>(table + first), a) && a == List &&
				Satchel_Read(reinterpret_cast<uintptr_t>(table + second), b) && b == Info) return;
			installed = nullptr;
			static scrNativeHandler entries[4096];
			if (count > _countof(entries) ||
				!Satchel_Read(reinterpret_cast<uintptr_t>(table), entries, count * sizeof(*table))) return;
			first = second = count;
			for (uint32_t i = 0; i < count; ++i)
			{
				if (entries[i] == listEffects || entries[i] == List) first = i;
				if (entries[i] == readEffect || entries[i] == Info) second = i;
			}
			if (!enable || first == count || second == count)
			{
				if (first < count && entries[first] == List)
					ShopScript::ExchangeSlot(table + first, List, listEffects);
				if (second < count && entries[second] == Info)
					ShopScript::ExchangeSlot(table + second, Info, readEffect);
				return;
			}
			if (entries[second] != Info && !ShopScript::ExchangeSlot(table + second, readEffect, Info)) return;
			if (entries[first] != List && !ShopScript::ExchangeSlot(table + first, listEffects, List))
			{
				ShopScript::ExchangeSlot(table + second, Info, readEffect);
				return;
			}
			installed = table;
		}
	};

	static constexpr uint32_t pauseMenu = joaat_hash("pause_menu");
	static Script scripts[] = {
		{ joaat_hash("player_horse") }, { joaat_hash("shop_horse_shop_sp") },
		{ joaat_hash("shop_horse_shop") }, { joaat_hash("shop_trapper") }, { pauseMenu }
	};

	static void KeepPauseMenuLoaded(bool needed, DWORD now)
	{
		static bool requested = false;
		static DWORD requestedAt = 0;
		if (requested && (!needed || (now - requestedAt >= 5000 && !SCRIPT::HAS_SCRIPT_WITH_NAME_HASH_LOADED(pauseMenu))))
		{
			SCRIPT::SET_SCRIPT_WITH_NAME_HASH_AS_NO_LONGER_NEEDED(pauseMenu);
			requested = false;
		}
		if (needed && !requested)
		{
			SCRIPT::REQUEST_SCRIPT_WITH_NAME_HASH(pauseMenu);
			requestedAt = now;
			requested = true;
		}
	}

	static void Shutdown()
	{
		active = false;
		Pelts::Update(false);
		if (program && listEffects && readEffect)
			for (auto &script : scripts) script.Update(false);
	}

	static void Tick()
	{
		if (!configured && !legendaryPelts && !active) return;
		static DWORD last = 0;
		const DWORD now = GetTickCount();
		if (now - last < 100) return;
		last = now;
		if ((!configured && !legendaryPelts) || NETWORK::NETWORK_IS_SESSION_ACTIVE() || NETWORK::NETWORK_IS_GAME_IN_PROGRESS())
		{
			if (active) Shutdown();
			KeepPauseMenuLoaded(false, now);
			return;
		}
		static const auto lookup = ResolveNativeHandlerLookup();
		if (!lookup) return;
		if (!program)
		{
			static const auto getProgram = StoryHorseRename::ResolveGetProgram();
			if (!getProgram) return;
			program = getProgram;
		}
		if (configured && (!listEffects || !readEffect))
		{
			listEffects = lookup(0x9379BE60DC55BBE6ull);
			readEffect = lookup(0xCF2D360D27FD1ABFull);
		}
		if (legendaryPelts && !Pelts::add) Pelts::add = lookup(0xCB5D11F9508A928Dull);
		active = true;
		const bool stats = configured && listEffects && readEffect && listEffects != readEffect;
		KeepPauseMenuLoaded(stats, now);
		for (auto &script : scripts)
			if (stats || script.installed) script.Update(stats);
		Pelts::Update(legendaryPelts);
	}
}

namespace BlackwaterShops
{
	using StoryHorseRename::GetScrProgramFn;

	static constexpr uint32_t kShortUpdate = joaat_hash("short_update");
	static constexpr uint32_t kLongUpdate = joaat_hash("long_update");
	static constexpr uint8_t kStableId = 13;
	static constexpr uint8_t kTailorId = 17;
	static constexpr uint32_t kStableShop = joaat_hash("shop_horse_shop_sp");
	static constexpr uint32_t kTailorShop = joaat_hash("shop_tailor");

	enum Opcode : uint8_t
	{
		PushZero = 0x2F,
		PushOne = 0x09,
		PushByte = 0x6D,
		Native = 0x03,
		Enter = 0x22,
		Leave = 0x50,
		LoadLocal = 0x66,
		Call = 0x39,
		JumpIfFalse = 0x8B,
		JumpIfEqual = 0x72,
		Nop = 0x13,
	};

	struct StableGate
	{
		uint32_t offset;
		uint32_t stablesIntroduced;
		uint32_t epilogueCompleted;
		uint32_t epilogueActive;
	};

	static constexpr StableGate kShortStableGate = {0xD275, 0x10C35, 0x242BF, 0x106C1};
	static constexpr StableGate kLongStableGate = {0x5F351, 0x1EE1C, 0x66E7, 0x66BB};
	static constexpr uint32_t kStableGateSize = 0x52;

	struct ScriptPatch
	{
		uint32_t offset = 0;
		vector<uint8_t> original;
		vector<uint8_t> replacement;

		static uint8_t *Address(uintptr_t program, uint32_t offset, size_t length)
		{
			uintptr_t pages = 0;
			uint32_t codeSize = 0;
			uint8_t *page = nullptr;
			const uint32_t pageOffset = offset & 0x3FFF;
			if (!program || !Satchel_Read(program + 0x1C, codeSize) || offset >= codeSize ||
				length > codeSize - offset || length > 0x4000 - pageOffset ||
				!Satchel_Read(program + 0x10, pages) || !pages ||
				!Satchel_Read(pages + (offset >> 14) * sizeof(page), page) || !page)
				return nullptr;
			return page + pageOffset;
		}

		static bool Write(uint8_t *address, const vector<uint8_t> &bytes)
		{
			DWORD protection = 0;
			if (!VirtualProtect(address, bytes.size(), PAGE_READWRITE, &protection)) return false;
			memcpy(address, bytes.data(), bytes.size());
			DWORD ignored = 0;
			VirtualProtect(address, bytes.size(), protection, &ignored);
			return true;
		}

		bool Install(uintptr_t program, uint32_t at, const vector<uint8_t> &bytes)
		{
			uint8_t *address = Address(program, at, bytes.size());
			vector<uint8_t> previous(bytes.size());
			if (!address || !Satchel_Read(reinterpret_cast<uintptr_t>(address), previous.data(), previous.size()) ||
				!Write(address, bytes))
				return false;

			offset = at;
			original.swap(previous);
			replacement = bytes;
			return true;
		}

		bool Restore(uintptr_t program)
		{
			if (original.empty()) return true;
			if (program)
			{
				uint8_t *address = Address(program, offset, replacement.size());
				vector<uint8_t> current(replacement.size());
				if (!address || !Satchel_Read(reinterpret_cast<uintptr_t>(address), current.data(), current.size()))
					return false;
				if (current == replacement && !Write(address, original)) return false;
			}
			original.clear();
			replacement.clear();
			return true;
		}
	};

	struct ProgramState
	{
		uintptr_t program = 0;
		scrNativeHandler *table = nullptr;
		scrNativeHandler *frameCountSlot = nullptr;
		ScriptPatch stableGate;
		ScriptPatch mapGate;
		ScriptPatch promptGate;
		scrNativeHandler *promptSlot = nullptr;
		scrNativeHandler promptHandler = nullptr;
		vector<ScriptPatch> accessGates;
		scrNativeHandler accessHandler = nullptr;
		bool checkedAccess = false;
		bool checkedStable = false;
		bool checkedMap = false;
	};

	static ProgramState s_short;
	static ProgramState s_long;
	static ProgramState s_tailorShop;
	static ProgramState s_stableShop;
	static GetScrProgramFn s_getProgram = nullptr;
	static scrNativeHandler s_frameCount = nullptr;
	static bool s_story = false;
	static bool s_promptReady = false;

	static void AppendCall(vector<uint8_t> &code, uint32_t target)
	{
		code.insert(code.end(), {Call, uint8_t(target), uint8_t(target >> 8), uint8_t(target >> 16)});
	}

	static size_t AppendJump(vector<uint8_t> &code, Opcode opcode)
	{
		code.insert(code.end(), {opcode, 0, 0});
		return code.size() - 3;
	}

	static void SetJump(vector<uint8_t> &code, size_t from, size_t to)
	{
		const uint16_t delta = static_cast<uint16_t>(to - (from + 3));
		code[from + 1] = uint8_t(delta);
		code[from + 2] = uint8_t(delta >> 8);
	}

	static void AppendReturn(vector<uint8_t> &code, bool value, uint8_t arguments)
	{
		code.insert(code.end(), {value ? PushOne : PushZero, Leave, arguments, 1});
	}

	static bool MatchesCall(const uint8_t *at, uint32_t target)
	{
		return at[0] == Call && at[1] == uint8_t(target) &&
			at[2] == uint8_t(target >> 8) && at[3] == uint8_t(target >> 16);
	}

	static bool InstallStableGate(ProgramState &state, const StableGate &gate)
	{
		const uint8_t *address = ScriptPatch::Address(state.program, gate.offset, kStableGateSize + 1);
		uint8_t original[kStableGateSize + 1] = {};
		if (!address || !Satchel_Read(reinterpret_cast<uintptr_t>(address), original, sizeof(original)) ||
			original[0] != Enter || original[1] != 1 || original[kStableGateSize] != Enter ||
			original[kStableGateSize - 3] != Leave || original[kStableGateSize - 2] != 1 ||
			original[kStableGateSize - 1] != 1)
			return false;

		const size_t body = 5 + original[4];
		if (body >= kStableGateSize) return false;
		const uint8_t constants[] = {30, 15, 15};
		const uint32_t calls[] = {gate.stablesIntroduced, gate.epilogueCompleted, gate.epilogueActive};
		size_t matched = 0;
		for (size_t i = body; i + 6 <= kStableGateSize && matched < 3; ++i)
			if (original[i] == PushByte && original[i + 1] == constants[matched] &&
				MatchesCall(original + i + 2, calls[matched]))
				++matched;
		if (matched != 3) return false;

		vector<uint8_t> code;
		code.insert(code.end(), {PushByte, 30});
		AppendCall(code, gate.stablesIntroduced);
		const size_t beforeIntroduction = AppendJump(code, JumpIfFalse);
		const uint8_t earlyStables[] = {76, 63, 35, kStableId};
		size_t earlyAccess[_countof(earlyStables)] = {};
		for (size_t i = 0; i < _countof(earlyStables); ++i)
		{
			code.insert(code.end(), {LoadLocal, 0, PushByte, earlyStables[i]});
			earlyAccess[i] = AppendJump(code, JumpIfEqual);
		}
		code.insert(code.end(), {PushByte, 15});
		AppendCall(code, gate.epilogueCompleted);
		const size_t checkActive = AppendJump(code, JumpIfFalse);
		AppendReturn(code, true, 1);
		SetJump(code, checkActive, code.size());
		code.insert(code.end(), {PushByte, 15});
		AppendCall(code, gate.epilogueActive);
		code.insert(code.end(), {Leave, 1, 1});
		const size_t deny = code.size();
		AppendReturn(code, false, 1);
		const size_t allow = code.size();
		AppendReturn(code, true, 1);
		SetJump(code, beforeIntroduction, deny);
		for (size_t jump : earlyAccess) SetJump(code, jump, allow);
		if (code.size() > kStableGateSize - body) return false;
		code.resize(kStableGateSize - body, Nop);
		return state.stableGate.Install(state.program, gate.offset + static_cast<uint32_t>(body), code);
	}

	static constexpr int kBlackwaterTown = 38;
	static constexpr int kTownFlags = 23118 + 1;
	static constexpr int kCurrentTown = 1894899 + 2;
	static constexpr int kLawState = 1935630;
	static constexpr uint32_t kTownLockdown = 1u << 25;
	static constexpr uint32_t kStoryRestriction = 1u << 24;
	static constexpr uint32_t kBlackwaterMainGameLaw = joaat_hash("LAW_REGION_BLACKWATER_MAINGAME");
	static constexpr int kStableType = 9;
	static constexpr int kTailorType = 7;

	static uint32_t ReadGlobal(int index, uint32_t fallback = 0)
	{
		uint32_t value = 0;
		return RdG(index, value) ? value : fallback;
	}

	static bool TownLocked(uint32_t town)
	{
		return town < 150 && (ReadGlobal(kTownFlags + static_cast<int>(town) * 11) & kTownLockdown) != 0;
	}

	static bool IsEarlyBlackwater()
	{
		return s_story && ReadGlobal(40 + 39) == joaat_hash("Player_Zero") &&
			((ReadGlobal(kTownFlags + kBlackwaterTown * 11) & (kTownLockdown | kStoryRestriction)) != 0 ||
				ReadGlobal(kLawState + 26) == kBlackwaterMainGameLaw);
	}

	static bool ShopEnabled(uint32_t shop)
	{
		return (shop == kStableId && g_stableUnlocker) || (shop == kTailorId && g_tailorUnlocker);
	}

	static uint32_t ShopForType(int type)
	{
		return ReadGlobal(1914319 + 3 + 1 + type * 446 + 10, UINT32_MAX);
	}

	static bool LawBlocksShop(uint32_t shop, bool includeWitnesses)
	{
		const bool incident = ReadGlobal(kLawState + 18) != 0;
		const bool registeredCrime = static_cast<int32_t>(ReadGlobal(kLawState + 20, UINT32_MAX)) >= 0;
		const bool witnesses = includeWitnesses && ReadGlobal(kLawState + 13) != 0;
		if (ShopEnabled(shop) && IsEarlyBlackwater() && ReadGlobal(kCurrentTown) == kBlackwaterTown &&
			!registeredCrime && !witnesses && ReadGlobal(kLawState + 26) == kBlackwaterMainGameLaw)
			return false;
		return incident || registeredCrime || witnesses;
	}

	static void WriteResult(scrNativeCallContext *ctx, bool value)
	{
		*static_cast<uint32_t *>(ctx->m_ReturnValue) = value ? 1u : 0u;
	}

	template<int Type>
	static void ShopFrameCount(scrNativeCallContext *ctx)
	{
		if (ctx->m_ArgCount == 4)
		{
			WriteResult(ctx, LawBlocksShop(ShopForType(Type), ctx->m_Args[1] != 0));
			return;
		}
		s_frameCount(ctx);
	}

	static void TownFrameCount(scrNativeCallContext *ctx)
	{
		if (ctx->m_ArgCount == 1)
		{
			const uint32_t town = static_cast<uint32_t>(ctx->m_Args[0]);
			WriteResult(ctx, TownLocked(town) && !(town == kBlackwaterTown && g_stableUnlocker && IsEarlyBlackwater()));
			return;
		}
		if (ctx->m_ArgCount == 3)
		{
			WriteResult(ctx, LawBlocksShop(static_cast<uint32_t>(ctx->m_Args[1]), true));
			return;
		}
		s_frameCount(ctx);
	}

	static bool FindNativeSlot(ProgramState &state, uint32_t count, uint64_t hash,
		scrNativeHandler &original, size_t &index)
	{
		static const auto lookup = ResolveNativeHandlerLookup();
		if (!lookup) return false;
		const auto handler = lookup(hash);
		if (!handler) return false;
		vector<scrNativeHandler> handlers(count);
		if (!Satchel_Read(reinterpret_cast<uintptr_t>(state.table), handlers.data(),
			handlers.size() * sizeof(handlers[0])))
			return false;
		const auto it = find(handlers.begin(), handlers.end(), handler);
		if (it == handlers.end() || find(it + 1, handlers.end(), handler) != handlers.end())
			return false;
		index = static_cast<size_t>(it - handlers.begin());
		original = handler;
		return true;
	}

	static void AppendNative(vector<uint8_t> &code, uint8_t argc, size_t index)
	{
		code.insert(code.end(), {Native, uint8_t((argc << 2) | 1), uint8_t(index >> 8), uint8_t(index)});
	}

	struct AccessSite
	{
		uint32_t begin;
		uint32_t end;
		uint32_t call;
		uint8_t args;
	};

	static constexpr AccessSite kTownSites[] = {
		{0x33DC8, 0x340A3, 0x1ECED, 1},
		{0x6202B, 0x6218B, 0x5CD5, 3},
	};

	static constexpr AccessSite kTailorSites[] = {
		{0x3F33, 0x4012, 0xDCF1, 4},
		{0x11899, 0x11954, 0xDCF1, 4},
		{0x1E398, 0x1E4B8, 0xDCF1, 4},
		{0x1F6D1, 0x1F963, 0xDCF1, 4},
		{0x2C192, 0x2C2F2, 0xDCF1, 4},
	};

	static constexpr AccessSite kStableSites[] = {
		{0x3FA1, 0x4082, 0xE5B1, 4},
		{0x5018, 0x5151, 0xE5B1, 4},
		{0x15241, 0x152D1, 0xE5B1, 4},
		{0x2204C, 0x2216C, 0xE5B1, 4},
		{0x23385, 0x23617, 0xE5B1, 4},
		{0x29FFF, 0x2A29D, 0xE5B1, 4},
		{0x364D2, 0x36632, 0xE5B1, 4},
	};

	static bool PrepareAccessPatch(uintptr_t program, const AccessSite &site, size_t index,
		uint32_t &offset, vector<uint8_t> &patch)
	{
		vector<uint8_t> code(site.end - site.begin);
		for (size_t copied = 0; copied < code.size();)
		{
			const uint32_t position = site.begin + static_cast<uint32_t>(copied);
			const size_t length = (std::min)(code.size() - copied, size_t(0x4000 - (position & 0x3FFF)));
			const auto *address = ScriptPatch::Address(program, position, length);
			if (!address || !Satchel_Read(reinterpret_cast<uintptr_t>(address), code.data() + copied, length))
				return false;
			copied += length;
		}
		if (code[0] != Enter) return false;

		for (size_t i = 5 + code[4]; i + 4 <= code.size(); ++i)
		{
			if (!MatchesCall(code.data() + i, site.call)) continue;
			if (site.args == 1)
			{
				if (i < 6 || code[i - 6] != LoadLocal || code[i - 5] != 0 ||
					!MatchesCall(code.data() + i - 4, 0x32BED))
					continue;
			}
			else
			{
				if (i < 3 || (code[i - 3] != PushOne && code[i - 3] != PushZero) ||
					code[i - 2] != PushZero || code[i - 1] != PushOne)
					continue;
			}
			if (offset) return false;
			offset = site.begin + static_cast<uint32_t>(i);
			if (site.args == 3)
			{
				offset -= 3;
				patch = {LoadLocal, 1, PushOne};
			}
			AppendNative(patch, site.args, index);
		}
		return offset != 0;
	}

	template<size_t N>
	static bool InstallAccessGates(ProgramState &state, uint32_t count, const AccessSite (&sites)[N],
		scrNativeHandler handler)
	{
		size_t index = 0;
		if (!FindNativeSlot(state, count, 0x77DFA958FCF100C1ull, s_frameCount, index)) return false;
		auto *slot = state.table + index;

		struct PendingPatch { uint32_t offset = 0; vector<uint8_t> code; };
		vector<PendingPatch> pending;
		for (const auto &site : sites)
		{
			PendingPatch patch;
			if (PrepareAccessPatch(state.program, site, index, patch.offset, patch.code))
				pending.push_back(std::move(patch));
		}
		if (pending.empty() || !ShopScript::ExchangeSlot(slot, s_frameCount, handler)) return false;
		state.accessHandler = handler;
		state.frameCountSlot = slot;
		state.accessGates.reserve(pending.size());
		for (auto &patch : pending)
		{
			ScriptPatch applied;
			if (applied.Install(state.program, patch.offset, patch.code))
				state.accessGates.push_back(std::move(applied));
		}
		return !state.accessGates.empty();
	}

	static bool HideArthurShop(uint32_t shop, bool arthur, bool stable, bool tailor)
	{
		return arthur && shop >= 6 && shop <= 17 &&
			!(shop == kStableId && stable) && !(shop == kTailorId && tailor);
	}

	static void FrameCountOrShopVisibility(scrNativeCallContext *ctx)
	{
		if (ctx->m_ArgCount != 2)
		{
			s_frameCount(ctx);
			return;
		}
		const uint32_t shop = static_cast<uint32_t>(ctx->m_Args[1]);
		const bool arthur = static_cast<uint32_t>(ctx->m_Args[0]) != 0;
		const bool stable = s_story && g_stableUnlocker && !s_short.stableGate.original.empty() &&
			!s_long.stableGate.original.empty();
		const bool tailor = s_story && g_tailorUnlocker;
		*static_cast<uint32_t *>(ctx->m_ReturnValue) = HideArthurShop(shop, arthur, stable, tailor) ? 1u : 0u;
	}

	static constexpr int kShopPromptEnabled = 1914319 + 17374;
	static scrNativeHandler s_isBitSet = nullptr;

	template<int Type>
	static void ShopPromptOrIsBitSet(scrNativeCallContext *ctx)
	{
		if (ctx->m_ArgCount != 0)
		{
			s_isBitSet(ctx);
			return;
		}
		const auto shop = ShopForType(Type);
		const bool enable = ReadGlobal(kShopPromptEnabled) != 0 ||
			(s_promptReady && LawBlocksShop(UINT32_MAX, true) && !LawBlocksShop(shop, true));
		WriteResult(ctx, enable);
	}

	template<int Type>
	static void InstallPromptGate(ProgramState &state, uint32_t count, uint32_t function)
	{
		uint8_t header[5] = {};
		const auto *entry = ScriptPatch::Address(state.program, function, sizeof(header));
		if (!entry || !Satchel_Read(reinterpret_cast<uintptr_t>(entry), header, sizeof(header)) ||
			header[0] != Enter || header[1] != 0)
			return;
		const uint32_t body = function + 5 + header[4];
		uint8_t original[7] = {};
		const auto *address = ScriptPatch::Address(state.program, body, sizeof(original));
		const uint8_t expected[] = {0x85, uint8_t(kShopPromptEnabled), uint8_t(kShopPromptEnabled >> 8),
			uint8_t(kShopPromptEnabled >> 16), Leave, 0, 1};
		if (!address || !Satchel_Read(reinterpret_cast<uintptr_t>(address), original, sizeof(original)) ||
			memcmp(original, expected, sizeof(expected)))
			return;
		size_t index = 0;
		if (!FindNativeSlot(state, count, 0x4ED6CFDFE8D4131Aull, s_isBitSet, index)) return;
		vector<uint8_t> patch;
		AppendNative(patch, 0, index);
		auto *slot = state.table + index;
		if (!ShopScript::ExchangeSlot(slot, s_isBitSet, ShopPromptOrIsBitSet<Type>)) return;
		state.promptSlot = slot;
		state.promptHandler = ShopPromptOrIsBitSet<Type>;
		state.promptGate.Install(state.program, body, patch);
	}

	template<size_t N>
	static void OpenShopDoors(uint32_t shop, int type, const uint32_t (&doors)[N])
	{
		const int record = 1914319 + 4 + type * 446;
		const int closure = 1914319 + 19002 + static_cast<int>(shop) * 3;
		if (!ShopEnabled(shop) || ShopForType(type) != shop || ReadGlobal(record + 3) != 1 ||
			ReadGlobal(closure, UINT32_MAX) || ReadGlobal(closure + 1, UINT32_MAX))
			return;

		for (uint32_t door : doors)
		{
			if (!OBJECT::_DOES_DOOR_EXIST(door)) continue;
			const int state = OBJECT::_0x160AA1B32F6139B8(door);
			if (state == 1 || state == 2) OBJECT::_SET_DOOR_ACCELERATION_LIMIT(door, 0);
		}
	}

	static bool CanUnlockTailorDoor(float x, float y, float z, int hour)
	{
		const float dx = x - (-757.4f);
		const float dy = y - (-1290.22f);
		const float dz = z - 42.84f;
		return dx * dx + dy * dy <= 36.0f && dz * dz <= 9.0f &&
			hour >= 6 && hour < 24;
	}

	static void RestoreBlackwaterTailor()
	{
		static constexpr int shopRecord = 1914319 + 4 + kTailorType * 446;
		static constexpr int tailorIndex = 521;
		static constexpr int characterRecord = 1895087 + 1 + tailorIndex * 3;
		static constexpr uint32_t tailorHash = joaat_hash("blw_tailor");
		const uint32_t assignedIndex = ReadGlobal(shopRecord + 21, UINT32_MAX);
		if (ShopForType(kTailorType) != kTailorId ||
			(assignedIndex != tailorIndex && assignedIndex != UINT32_MAX) ||
			ReadGlobal(characterRecord) != tailorHash)
			return;

		auto character = ReadGlobal(characterRecord + 1);
		if (STORYPED::_0x800DF3FC913355F3(character))
		{
			if (STORYPED::_0xEB98B38CA60742D7(character)) return;
			if (assignedIndex == tailorIndex &&
				ENTITY::DOES_ENTITY_EXIST(STORYPED::_0x31C70A716CAE1FEE(character)))
				return;
		}

		static DWORD lastAttempt = 0;
		const DWORD now = GetTickCount();
		if (now - lastAttempt < 2000) return;
		lastAttempt = now;

		if (!STORYPED::_0x800DF3FC913355F3(character))
		{
			character = STORYPED::_0x112DDF56300BC6E5(tailorHash);
			if (!STORYPED::_0x800DF3FC913355F3(character))
			{
				character = STORYPED::_0x4F76E3676583D951(tailorHash);
				if (!STORYPED::_0x800DF3FC913355F3(character)) return;
				STORYPED::_0x4F81EAD1DE8FA19B(character);
			}
			if (!WrG(characterRecord + 1, character)) return;
		}

		if (STORYPED::_0xEB98B38CA60742D7(character)) return;
		if (assignedIndex == UINT32_MAX && !WrG(shopRecord + 21, tailorIndex)) return;

		invoke<Void>(0x187D65F3AEC5D679ull, tailorHash, "Blackwater/Shops/Blw_Tailor");
		const auto existing = STORYPED::_0x31C70A716CAE1FEE(character);
		if (ENTITY::DOES_ENTITY_EXIST(existing) ||
			ENTITY::DOES_ENTITY_EXIST(STORYPED::_0x0CADC3A977997472(character, false)))
			STORYPED::_0x631CD2D77FDC0316(character);
	}

	static void UnlockBlackwaterTailorDoor()
	{
		if (ReadGlobal(40 + 39) != joaat_hash("Player_Zero")) return;
		const auto ped = PLAYER::PLAYER_PED_ID();
		if (!PLAYER::IS_PLAYER_PLAYING(PLAYER::PLAYER_ID()) || PED::IS_PED_DEAD_OR_DYING(ped, true) ||
			PED::IS_PED_IN_COMBAT(ped, 0) || !CAM::IS_SCREEN_FADED_IN())
			return;

		const auto pos = ENTITY::GET_ENTITY_COORDS(ped, true, false);
		if (!CanUnlockTailorDoor(pos.x, pos.y, pos.z, TIME::GET_CLOCK_HOURS())) return;

		RestoreBlackwaterTailor();

		static constexpr uint32_t door = 2526664466u;
		if (!OBJECT::_DOES_DOOR_EXIST(door))
		{
			OBJECT::_0xD99229FE93B46286(door, true, true, false, 0, 0, false);
			if (!OBJECT::_DOES_DOOR_EXIST(door)) return;
		}

		const int state = OBJECT::_0x160AA1B32F6139B8(door);
		if (state > 0) OBJECT::_SET_DOOR_ACCELERATION_LIMIT(door, 0);
	}

	static bool RestoreNativeGates(ProgramState &state, bool live)
	{
		const auto program = live ? state.program : 0;
		if (!state.mapGate.Restore(program) || !state.promptGate.Restore(program)) return false;
		for (auto &patch : state.accessGates)
			if (!patch.Restore(program)) return false;
		if (live && state.frameCountSlot)
		{
			scrNativeHandler current = nullptr;
			if (!Satchel_Read(reinterpret_cast<uintptr_t>(state.frameCountSlot), current) ||
				(current == state.accessHandler &&
					!ShopScript::ExchangeSlot(state.frameCountSlot, current, s_frameCount)))
				return false;
		}
		if (live && state.promptSlot)
		{
			scrNativeHandler current = nullptr;
			if (!Satchel_Read(reinterpret_cast<uintptr_t>(state.promptSlot), current) ||
				(current == state.promptHandler && !ShopScript::ExchangeSlot(state.promptSlot, current, s_isBitSet)))
				return false;
		}
		state.promptSlot = nullptr;
		state.promptHandler = nullptr;
		state.frameCountSlot = nullptr;
		state.accessHandler = nullptr;
		state.accessGates.clear();
		return true;
	}

	static bool InstallMapGate(ProgramState &state, uint32_t count)
	{
		static constexpr uint32_t function = 0x4E509;
		static constexpr uint32_t nextFunction = 0x4E665;
		static constexpr uint32_t isArthur = 0x103C5;
		uint8_t original[nextFunction - function + 1] = {};
		const auto *address = ScriptPatch::Address(state.program, function, sizeof(original));
		if (!address || !Satchel_Read(reinterpret_cast<uintptr_t>(address), original, sizeof(original)) ||
			original[0] != Enter || original[1] != 2 || original[sizeof(original) - 1] != Enter)
			return false;

		size_t condition = 0, after = 0;
		for (size_t i = 5 + original[4]; i + 4 < sizeof(original); ++i)
		{
			if (!MatchesCall(original + i, isArthur)) continue;
			if (condition) return false;
			condition = i;
		}
		if (!condition) return false;
		bool lowerBound = false, upperBound = false;
		for (size_t i = condition + 4; i + 4 < sizeof(original) && i < condition + 48; ++i)
		{
			if (original[i] == LoadLocal && original[i + 1] == 0)
			{
				lowerBound |= original[i + 2] == 0x4D ||
					(original[i + 2] == PushByte && original[i + 3] == 6);
				upperBound |= original[i + 2] == PushByte && original[i + 3] == 17;
			}
			if (original[i] == PushZero && original[i + 1] == Leave && original[i + 2] == 2 &&
				original[i + 3] == 1)
			{
				after = i + 4;
				break;
			}
		}
		if (!lowerBound || !upperBound || after < condition + 17 || after + 4 >= sizeof(original) ||
			original[after] != LoadLocal || original[after + 1] != 0 ||
			original[after + 2] != PushByte || original[after + 3] != 18)
			return false;

		size_t index = 0;
		if (!FindNativeSlot(state, count, 0x77DFA958FCF100C1ull, s_frameCount, index)) return false;

		vector<uint8_t> code;
		AppendCall(code, isArthur);
		code.insert(code.end(), {LoadLocal, 0, Native, 9, uint8_t(index >> 8), uint8_t(index)});
		const size_t show = AppendJump(code, JumpIfFalse);
		AppendReturn(code, false, 2);
		code.resize(after - condition, Nop);
		SetJump(code, show, code.size());

		if (!ShopScript::ExchangeSlot(state.table + index, s_frameCount, FrameCountOrShopVisibility))
			return false;
		state.frameCountSlot = state.table + index;
		state.accessHandler = FrameCountOrShopVisibility;
		if (state.mapGate.Install(state.program, function + static_cast<uint32_t>(condition), code))
			return true;

		RestoreNativeGates(state, true);
		return false;
	}

	static bool NeedsCleanup(const ProgramState &state)
	{
		return state.checkedStable || state.checkedMap || state.checkedAccess;
	}

	static void Update(ProgramState &state, uint32_t script, const StableGate &gate,
		bool stable, bool map, bool access = false)
	{
		if (!stable && !map && !access && !NeedsCleanup(state)) return;

		uintptr_t program = 0;
		scrNativeHandler *table = nullptr;
		uint32_t count = 0;
		if (!ShopScript::GetLiveTable(s_getProgram, script, table, count, &program) && program)
			return;
		if (program != state.program || table != state.table)
		{
			state = ProgramState{};
			state.program = program;
			state.table = table;
		}
		if (!program) return;

		if (!stable && state.stableGate.Restore(program)) state.checkedStable = false;
		if (!map && !access && RestoreNativeGates(state, true))
		{
			state.checkedMap = false;
			state.checkedAccess = false;
		}

		if (stable && !state.checkedStable)
		{
			state.checkedStable = true;
			InstallStableGate(state, gate);
		}
		if (map && !state.checkedMap)
		{
			state.checkedMap = true;
			InstallMapGate(state, count);
		}
		if (access && !state.checkedAccess)
		{
			state.checkedAccess = true;
			if (script == kShortUpdate)
				InstallAccessGates(state, count, kTownSites, TownFrameCount);
			else if (script == kStableShop)
			{
				InstallAccessGates(state, count, kStableSites, ShopFrameCount<kStableType>);
				InstallPromptGate<kStableType>(state, count, 0x1F259);
			}
			else if (script == kTailorShop)
			{
				InstallAccessGates(state, count, kTailorSites, ShopFrameCount<kTailorType>);
				InstallPromptGate<kTailorType>(state, count, 0x1B5A5);
			}
		}
	}

	static void Tick()
	{
		if (!g_stableUnlocker && !g_tailorUnlocker && !NeedsCleanup(s_short) &&
			!NeedsCleanup(s_long) && !NeedsCleanup(s_stableShop) && !NeedsCleanup(s_tailorShop))
			return;
		static DWORD last = 0;
		const DWORD now = GetTickCount();
		if (now - last < 100) return;
		last = now;
		s_story = !NETWORK::NETWORK_IS_SESSION_ACTIVE() && !NETWORK::NETWORK_IS_GAME_IN_PROGRESS();
		if (s_story && g_tailorUnlocker) UnlockBlackwaterTailorDoor();
		if (s_story && !s_getProgram)
		{
			static const auto getProgram = StoryHorseRename::ResolveGetProgram();
			s_getProgram = getProgram;
		}
		if (!s_getProgram) return;

		const bool stable = s_story && g_stableUnlocker;
		const bool tailor = s_story && g_tailorUnlocker;
		Update(s_short, kShortUpdate, kShortStableGate, stable, false, stable || tailor);
		Update(s_long, kLongUpdate, kLongStableGate, stable, stable || tailor);
		Update(s_stableShop, kStableShop, kShortStableGate, false, false, stable);
		Update(s_tailorShop, kTailorShop, kShortStableGate, false, false, tailor);
		s_promptReady = false;
		if ((stable || tailor) && IsEarlyBlackwater() && ReadGlobal(kCurrentTown) == kBlackwaterTown)
		{
			const auto player = PLAYER::PLAYER_ID();
			const auto ped = PLAYER::PLAYER_PED_ID();
			s_promptReady = PLAYER::IS_PLAYER_PLAYING(player) && !PED::IS_PED_DEAD_OR_DYING(ped, true) &&
				!PED::IS_PED_IN_COMBAT(ped, 0) && CAM::IS_SCREEN_FADED_IN() &&
				(ReadGlobal(kLawState) & 4096u) == 0;
			if (s_promptReady)
			{
				static constexpr uint32_t stableDoors[] = {
					3317385806u, 3010471352u, joaat_hash("BLA_CARRIAGE_DOOR03"), joaat_hash("BLA_CARRIAGE_DOOR04")
				};
				OpenShopDoors(kStableId, kStableType, stableDoors);
			}
		}
	}

	static void Shutdown()
	{
		s_story = false;
		if (!s_getProgram) return;
		Update(s_short, kShortUpdate, kShortStableGate, false, false);
		Update(s_long, kLongUpdate, kLongStableGate, false, false);
		Update(s_stableShop, kStableShop, kShortStableGate, false, false);
		Update(s_tailorShop, kTailorShop, kShortStableGate, false, false);
	}
}

namespace MangyBackup
{
	constexpr int saddleSlot = 40 + 1095 + 3054;
	static const Donor choices[] = {
		kDonors[DONOR_1], kDonors[DONOR_2], kDonors[DONOR_3],
		{ joaat_hash("BREED_AMERICANSTANDARDBRED_BLACK"), joaat_hash("A_C_HORSE_AMERICANSTANDARDBRED_BLACK"), 0 },
		{ joaat_hash("BREED_MUSTANG_WILDBAY"), joaat_hash("A_C_HORSE_MUSTANG_WILDBAY"), 0 }
	};

	static unsigned Available(const SlotInfo (&slots)[kSlots], uint32_t saddle, unsigned online)
	{
		unsigned stored = 0, occupied = 0;
		for (int i = 1; i <= 4; ++i)
		{
			const auto &s = slots[i];
			if (!s.state) continue;
			const int d = DonorOfPair(s.breed, s.model);
			if (d < DONOR_1 || d > DONOR_3) continue;
			occupied |= 1u << d;
			if (i >= 2 && uint32_t(i) != saddle && !(online & (1u << d))) stored |= 1u << d;
		}
		if (stored == 7) return (1u << 3) | (1u << 4);
		const unsigned free = 7u & ~(occupied | online);
		return free ? free : (7u & ~stored);
	}

	static int Pick(unsigned mask, uint32_t roll)
	{
		int available[_countof(choices)], count = 0;
		for (int d = 0; d < int(_countof(choices)); ++d)
			if (mask & (1u << d)) available[count++] = d;
		return count ? available[roll % count] : -1;
	}

	struct Source { uint32_t script, size, offset[2]; };
	static constexpr Source sources[] = {
		{ joaat_hash("short_update"), 721410, {601382, 601452} }, { joaat_hash("generic_mission"), 340167, {271726, 271796} },
		{ joaat_hash("respawn_dump_body"), 84053, {73352, 73422} },
		{ joaat_hash("abigail2_1"), 398630, {315976, 316046} }, { joaat_hash("act_bankrobbery01"), 358053, {304107, 304177} },
		{ joaat_hash("act_cajav_homerob1"), 247289, {220337, 220407} }, { joaat_hash("act_calen_fff1"), 239020, {207112, 207182} },
		{ joaat_hash("act_caunc_rustling"), 391695, {353138, 353208} }, { joaat_hash("act_caunc_rustling_invite"), 152371, {118214, 118284} },
		{ joaat_hash("act_fishing01"), 298039, {270501, 270571} }, { joaat_hash("act_fishing03"), 270023, {243831, 243901} },
		{ joaat_hash("act_fishing06"), 290122, {238460, 238530} }, { joaat_hash("act_gen_fff"), 239020, {207112, 207182} },
		{ joaat_hash("act_gen_fishing"), 225456, {197978, 198048} }, { joaat_hash("act_gen_poker"), 241496, {209586, 209656} },
		{ joaat_hash("act_hunting_2"), 290814, {269450, 269520} }, { joaat_hash("ambush_bnd_ridge_ambush"), 109405, {103154, 103224} },
		{ joaat_hash("ambush_bnd_sniper_attack"), 98556, {93479, 93549} }, { joaat_hash("ambush_exc_hide_cover"), 94993, {90785, 90855} },
		{ joaat_hash("ambush_exc_lookout_attack"), 95646, {91399, 91469} }, { joaat_hash("ambush_exc_road_robbery"), 155156, {139263, 139333} },
		{ joaat_hash("ambush_exc_wagon_bomb"), 103367, {100114, 100184} }, { joaat_hash("ambush_inb_bridge_ambush"), 100245, {95388, 95458} },
		{ joaat_hash("ambush_inb_forest"), 147597, {141430, 141500} }, { joaat_hash("ambush_inb_forest_attack"), 107123, {102880, 102950} },
		{ joaat_hash("ambush_inb_road_attack"), 95765, {91522, 91592} }, { joaat_hash("ambush_odr_bridge_ambush"), 138970, {117725, 117795} },
		{ joaat_hash("ambush_odr_bridge_trap"), 141349, {129733, 129803} }, { joaat_hash("ambush_odr_lookout_attack"), 96196, {91965, 92035} },
		{ joaat_hash("ambush_odr_ride_out"), 107547, {103316, 103386} }, { joaat_hash("ambush_odr_road_robbery"), 137582, {116335, 116405} },
		{ joaat_hash("ambush_sav_forest_attack"), 109349, {103098, 103168} }, { joaat_hash("ambush_sav_lookout_attack"), 92289, {88042, 88112} },
		{ joaat_hash("ambush_sav_river_ambush"), 103290, {97038, 97108} }, { joaat_hash("ambush_sav_tree_line"), 99717, {95470, 95540} },
		{ joaat_hash("bankrob01_invite"), 161308, {117484, 117554} }, { joaat_hash("beat_drunk_dueler"), 305943, {285260, 285330} },
		{ joaat_hash("beat_duel_boaster"), 168124, {163332, 163402} }, { joaat_hash("beat_duel_winner"), 166246, {161531, 161601} },
		{ joaat_hash("beat_escort"), 201926, {124817, 124887} }, { joaat_hash("beat_herbalist_camp"), 245600, {228714, 228784} },
		{ joaat_hash("beat_sharp_shooter"), 204863, {200555, 200625} }, { joaat_hash("beechers2_2"), 418233, {341508, 341578} },
		{ joaat_hash("beechers2_2_outro"), 25817, {20825, 20932} }, { joaat_hash("bounty1"), 395057, {318511, 318581} },
		{ joaat_hash("braithwaites1"), 526779, {434761, 434831} }, { joaat_hash("braithwaites2"), 478132, {393536, 393606} },
		{ joaat_hash("braithwaites3"), 435152, {360214, 360284} }, { joaat_hash("braithwaites3_intro"), 160139, {130257, 130327} },
		{ joaat_hash("camp_beaverhollow"), 288270, {273663, 273733} }, { joaat_hash("camp_beechershope"), 412872, {344460, 344530} },
		{ joaat_hash("camp_clemenspoint"), 332238, {315056, 315126} }, { joaat_hash("camp_colter"), 282752, {252731, 252801} },
		{ joaat_hash("camp_guarma"), 337777, {302492, 302562} }, { joaat_hash("camp_horseshoeoverlook"), 327601, {310403, 310473} },
		{ joaat_hash("camp_lakay"), 282158, {252134, 252204} }, { joaat_hash("camp_pronghornranch"), 299321, {268292, 268362} },
		{ joaat_hash("camp_shadybelle"), 326627, {309444, 309514} }, { joaat_hash("coachrobberies"), 320623, {272382, 272452} },
		{ joaat_hash("coachrobberies_gang1"), 287194, {250742, 250812} }, { joaat_hash("coachrobberies_gang1_invite"), 148677, {120427, 120497} },
		{ joaat_hash("coachrobberies_gang2"), 280631, {247552, 247622} }, { joaat_hash("coachrobberies_gang2_invite"), 148987, {115345, 115415} },
		{ joaat_hash("coachrobberies_gang3"), 260620, {231201, 231271} }, { joaat_hash("coachrobberies_gang3_invite"), 151647, {117832, 117902} },
		{ joaat_hash("coachrobberies_gang4"), 285831, {248797, 248867} }, { joaat_hash("cornwall1"), 513179, {423653, 423723} },
		{ joaat_hash("cornwall1_intro"), 142097, {128593, 128663} }, { joaat_hash("discoverable_generic_location"), 112836, {107925, 107995} },
		{ joaat_hash("event_area_appleseed_stg1"), 260304, {249723, 249793} }, { joaat_hash("event_area_appleseed_stg2"), 208884, {204059, 204129} },
		{ joaat_hash("event_area_appleseed_stg3"), 344336, {304329, 304399} }, { joaat_hash("event_area_castorspond"), 255839, {224213, 224283} },
		{ joaat_hash("event_area_centralunion_stg1"), 415291, {359650, 359720} }, { joaat_hash("event_area_centralunion_stg2"), 425088, {372471, 372541} },
		{ joaat_hash("event_area_centralunion_stg3"), 334227, {291096, 291166} }, { joaat_hash("feud1"), 540354, {456225, 456295} },
		{ joaat_hash("finale1"), 611299, {513768, 513838} }, { joaat_hash("finale1_intro"), 122701, {95492, 95562} },
		{ joaat_hash("finale2"), 481688, {403878, 403948} }, { joaat_hash("finale2_intro"), 161664, {132103, 132173} },
		{ joaat_hash("finale3"), 380349, {300563, 300633} }, { joaat_hash("fishing01_invite"), 152941, {132155, 132225} },
		{ joaat_hash("fishing02_invite"), 151444, {110410, 110480} }, { joaat_hash("fussar1"), 481854, {401925, 401995} },
		{ joaat_hash("fussar2"), 438819, {346564, 346634} }, { joaat_hash("gang1"), 458317, {370003, 370073} },
		{ joaat_hash("gang1_outro"), 77611, {37252, 37359} }, { joaat_hash("gang2"), 498455, {384747, 384817} },
		{ joaat_hash("gang3"), 511272, {405194, 405264} }, { joaat_hash("generic_companion_activity"), 225780, {198304, 198374} },
		{ joaat_hash("grays1"), 526426, {433347, 433417} }, { joaat_hash("grays2"), 473242, {378843, 378913} },
		{ joaat_hash("grays2_outro"), 31089, {23985, 24092} }, { joaat_hash("grays3"), 446240, {366537, 366607} },
		{ joaat_hash("guama1"), 344933, {275909, 275979} }, { joaat_hash("guama2"), 416375, {339384, 339454} },
		{ joaat_hash("guama3"), 502508, {420796, 420866} }, { joaat_hash("homeinvasion"), 735113, {448670, 448740} },
		{ joaat_hash("homerobjavier_invite"), 151366, {139816, 139886} }, { joaat_hash("hunting02_invite"), 149917, {115869, 115939} },
		{ joaat_hash("hunting1"), 496062, {403259, 403329} }, { joaat_hash("hunting1_intro"), 143180, {97424, 97494} },
		{ joaat_hash("industry1"), 567735, {469540, 469610} }, { joaat_hash("industry3"), 554009, {424971, 425041} },
		{ joaat_hash("laramie1"), 375584, {296716, 296786} }, { joaat_hash("law_arrest"), 157268, {115728, 115798} },
		{ joaat_hash("loanshark_horsechase1"), 307313, {252061, 252131} }, { joaat_hash("loanshark_hunter"), 344221, {279222, 279292} },
		{ joaat_hash("loanshark_soldier"), 322578, {250400, 250470} }, { joaat_hash("marston1"), 469533, {378155, 378225} },
		{ joaat_hash("marston2"), 447653, {366800, 366870} }, { joaat_hash("marston4"), 464896, {376785, 376859} },
		{ joaat_hash("marston5_1"), 400835, {324510, 324580} }, { joaat_hash("marston5_2"), 405037, {317084, 317154} },
		{ joaat_hash("marston5_3"), 420003, {342154, 342224} }, { joaat_hash("marston6"), 463719, {353602, 353672} },
		{ joaat_hash("marston6_intro"), 154857, {138058, 138128} }, { joaat_hash("marston7"), 444064, {355820, 355890} },
		{ joaat_hash("marston8"), 452826, {358945, 359015} }, { joaat_hash("marston8_intro"), 159757, {146805, 146875} },
		{ joaat_hash("mary1"), 437132, {326708, 326778} }, { joaat_hash("mary3"), 438812, {365097, 365167} },
		{ joaat_hash("mary3_intro"), 121642, {109938, 110008} }, { joaat_hash("mob1"), 527974, {430128, 430198} },
		{ joaat_hash("mob2"), 509605, {401319, 401389} }, { joaat_hash("mob3"), 469353, {394800, 394870} },
		{ joaat_hash("mob4"), 452443, {358560, 358630} }, { joaat_hash("mob5"), 481624, {396506, 396576} },
		{ joaat_hash("mudtown1"), 449670, {365945, 366015} }, { joaat_hash("mudtown1_intro"), 126474, {113777, 113847} },
		{ joaat_hash("mudtown1_outro"), 174843, {160566, 160636} }, { joaat_hash("mudtown2"), 415459, {342609, 342679} },
		{ joaat_hash("mudtown3"), 502162, {389279, 389349} }, { joaat_hash("mudtown3b"), 445141, {356468, 356538} },
		{ joaat_hash("mudtown4"), 668090, {513954, 514024} }, { joaat_hash("mudtown4_intro"), 173384, {143001, 143071} },
		{ joaat_hash("mudtown5"), 615770, {446818, 446888} }, { joaat_hash("mudtown5_intro"), 148285, {119314, 119384} },
		{ joaat_hash("native1"), 501562, {385958, 386028} }, { joaat_hash("native2"), 452103, {376759, 376832} },
		{ joaat_hash("native2_intro"), 143254, {129425, 129495} }, { joaat_hash("native3"), 605727, {524149, 524219} },
		{ joaat_hash("native3_intro"), 155498, {129587, 129657} }, { joaat_hash("native_son1"), 473142, {379409, 379479} },
		{ joaat_hash("native_son2"), 465824, {377599, 377669} }, { joaat_hash("native_son3"), 558576, {442341, 442412} },
		{ joaat_hash("odriscolls1"), 545179, {459109, 459179} }, { joaat_hash("odriscolls1_intro"), 163151, {146489, 146559} },
		{ joaat_hash("odriscolls3"), 506709, {407580, 407650} }, { joaat_hash("odriscolls3_outro"), 100389, {53996, 54103} },
		{ joaat_hash("odriscolls4"), 484472, {402549, 402619} }, { joaat_hash("odriscolls5"), 470869, {387551, 387621} },
		{ joaat_hash("player_camp"), 276557, {119334, 119404} }, { joaat_hash("rcm_abigail11"), 433670, {414113, 414183} },
		{ joaat_hash("rcm_abigail22"), 351901, {319711, 319781} }, { joaat_hash("rcm_beau_and_penelope11"), 387052, {370630, 370700} },
		{ joaat_hash("rcm_beau_and_penelope12"), 425389, {380159, 380229} }, { joaat_hash("rcm_beau_and_penelope21"), 434925, {420831, 420901} },
		{ joaat_hash("rcm_beechers11"), 349575, {335817, 335887} }, { joaat_hash("rcm_beechers12"), 406846, {385781, 385851} },
		{ joaat_hash("rcm_beechers21"), 353485, {335911, 335981} }, { joaat_hash("rcm_bh_bandito_mine"), 411708, {360532, 360602} },
		{ joaat_hash("rcm_bh_bandito_shack"), 411840, {361299, 361369} }, { joaat_hash("rcm_bh_blackwater_hunt"), 407308, {389920, 389990} },
		{ joaat_hash("rcm_bh_camp_return"), 406305, {388753, 388823} }, { joaat_hash("rcm_bh_sd_saloon"), 397008, {383302, 383372} },
		{ joaat_hash("rcm_bh_shack_escape"), 389540, {369750, 369820} }, { joaat_hash("rcm_bh_skinner_brother"), 395317, {344337, 344407} },
		{ joaat_hash("rcm_bounty_duel1"), 410657, {360983, 361053} }, { joaat_hash("rcm_bounty_exconfed1"), 404836, {383261, 383331} },
		{ joaat_hash("rcm_bounty_rancher1"), 414358, {358860, 358930} }, { joaat_hash("rcm_callaway3"), 409212, {395544, 395614} },
		{ joaat_hash("rcm_coach_robbery1"), 427529, {417511, 417581} }, { joaat_hash("rcm_collect_rare_fish2"), 364102, {350482, 350552} },
		{ joaat_hash("rcm_creole1"), 381746, {347822, 347892} }, { joaat_hash("rcm_down3"), 388771, {334986, 335056} },
		{ joaat_hash("rcm_dusters21"), 499065, {485512, 485582} }, { joaat_hash("rcm_dusters61"), 382843, {369425, 369495} },
		{ joaat_hash("rcm_dusters62"), 414520, {400970, 401040} }, { joaat_hash("rcm_dutch11"), 457152, {444029, 444099} },
		{ joaat_hash("rcm_dutch21"), 471291, {457783, 457853} }, { joaat_hash("rcm_dutch31"), 515265, {500593, 500663} },
		{ joaat_hash("rcm_edith_down22"), 363711, {340104, 340174} }, { joaat_hash("rcm_evelyn_miller2"), 364995, {345511, 345581} },
		{ joaat_hash("rcm_evelyn_miller4"), 357029, {305491, 305561} }, { joaat_hash("rcm_evelyn_miller5"), 347447, {322387, 322457} },
		{ joaat_hash("rcm_exconfed11"), 496950, {482491, 482561} }, { joaat_hash("rcm_gunslinger1_2"), 398783, {379883, 379953} },
		{ joaat_hash("rcm_gunslinger2_1"), 396615, {379213, 379283} }, { joaat_hash("rcm_gunslinger3_1"), 394790, {381134, 381204} },
		{ joaat_hash("rcm_gunslinger5_1"), 360375, {340061, 340131} }, { joaat_hash("rcm_herbalist_camp"), 425378, {402575, 402645} },
		{ joaat_hash("rcm_here_kitty_kitty2"), 348983, {329883, 329953} }, { joaat_hash("rcm_homerob00"), 437302, {415208, 415278} },
		{ joaat_hash("rcm_homerob01"), 393205, {373053, 373123} }, { joaat_hash("rcm_jack2"), 397944, {384448, 384518} },
		{ joaat_hash("rcm_mason3"), 419595, {379915, 379985} }, { joaat_hash("rcm_monroe11"), 423077, {407544, 407614} },
		{ joaat_hash("rcm_mr_mayor2"), 361595, {342681, 342751} }, { joaat_hash("rcm_mr_mayor3"), 382535, {364038, 364108} },
		{ joaat_hash("rcm_native2"), 418644, {397804, 397874} }, { joaat_hash("rcm_oh_brother3"), 348796, {332845, 332915} },
		{ joaat_hash("rcm_pearson1"), 463845, {448946, 449016} }, { joaat_hash("rcm_poisoned_well1"), 348906, {335437, 335507} },
		{ joaat_hash("rcm_poisoned_well5"), 357846, {346712, 346782} }, { joaat_hash("rcm_ride_the_lightning3"), 336618, {289049, 289119} },
		{ joaat_hash("rcm_serial_killer1"), 347486, {333865, 333935} }, { joaat_hash("rcm_war_veteran3"), 384289, {370723, 370793} },
		{ joaat_hash("rcm_war_veteran4"), 372149, {326867, 326937} }, { joaat_hash("reverend1"), 470196, {360345, 360415} },
		{ joaat_hash("sadie2"), 439993, {353927, 353997} }, { joaat_hash("sadie2_intro"), 180458, {145859, 145929} },
		{ joaat_hash("sadie3"), 480847, {389400, 389470} }, { joaat_hash("sadie4"), 408259, {324375, 324445} },
		{ joaat_hash("sadie5"), 453576, {357366, 357436} }, { joaat_hash("saint_denis1"), 629707, {462980, 463050} },
		{ joaat_hash("saint_denis1_intro"), 150330, {135526, 135596} }, { joaat_hash("saloon1"), 422081, {347757, 347827} },
		{ joaat_hash("saloon1_intro"), 143240, {118049, 118119} }, { joaat_hash("sean1"), 471517, {388737, 388807} },
		{ joaat_hash("sean1_intro"), 162787, {146230, 146300} }, { joaat_hash("shop_horse_shop_sp"), 545839, {505824, 505894} },
		{ joaat_hash("smuggler2"), 464564, {394616, 394686} }, { joaat_hash("spd_swampweirdo1"), 100624, {84628, 84698} },
		{ joaat_hash("susan1"), 412320, {336381, 336451} }, { joaat_hash("train_robbery1"), 475320, {402317, 402387} },
		{ joaat_hash("train_robbery2"), 435628, {354982, 355052} }, { joaat_hash("train_robbery2_intro"), 159341, {145514, 145584} },
		{ joaat_hash("train_robbery3"), 400623, {328396, 328466} }, { joaat_hash("train_robbery4"), 563196, {477098, 477168} },
		{ joaat_hash("train_robbery4_intro"), 145673, {118294, 118364} }, { joaat_hash("trelawny1"), 464917, {381685, 381755} },
		{ joaat_hash("utopia1"), 503949, {407563, 407633} }, { joaat_hash("utopia2"), 474880, {390206, 390276} },
		{ joaat_hash("utopia2_intro"), 163050, {140336, 140406} }, { joaat_hash("winter1"), 539598, {415643, 415713} },
		{ joaat_hash("winter2"), 457981, {381123, 381193} }, { joaat_hash("winter4"), 584102, {487101, 487171} },
		{ joaat_hash("winter4_intro"), 125119, {85040, 85110} },
	};
	using Pair = array<BYTE, 21>;

	static Pair Values(int choice)
	{
		const auto &horse = choice < 0 ? kDonors[DONOR_4] : choices[choice];
		Pair result = { 0x37,0,0,0,0,0x50,0,1,0x22,0,2,0,0,0x37,0,0,0,0,0x50,0,1 };
		memcpy(result.data() + 1, &horse.breed, sizeof(horse.breed));
		memcpy(result.data() + 14, &horse.model, sizeof(horse.model));
		return result;
	}

	struct Applied
	{
		uintptr_t program = 0, address[2] = {};
		int choice = -1;
	};
	static Applied applied[_countof(sources)];
	static StoryHorseRename::GetScrProgramFn program = nullptr;

	static bool Put(uintptr_t at, const Pair &before, const Pair &after)
	{
		Pair current;
		if (!Satchel_Read(at, current) || current != before) return false;
		SIZE_T written = 0;
		const auto dest = reinterpret_cast<void *>(at + 1);
		const bool ok = WriteProcessMemory(GetCurrentProcess(), dest, after.data() + 1, 17, &written) != FALSE;
		if (!written || !Satchel_Read(at, current)) return false;
		if (ok && written == 17 && current == after) return true;
		Pair partial = before;
		if (written <= 17)
		{
			memcpy(partial.data() + 1, after.data() + 1, written);
			if (current == partial) WriteProcessMemory(GetCurrentProcess(), dest, before.data() + 1, written, nullptr);
		}
		return false;
	}

	static bool UpdateSource(size_t i, int choice)
	{
		const auto &source = sources[i];
		auto &last = applied[i];
		if (choice < 0 && last.choice < 0) return true;
		scrNativeHandler *table = nullptr;
		uint32_t count = 0, size = 0;
		Applied next;
		next.choice = choice;
		if (!ShopScript::GetLiveTable(program, source.script, table, count, &next.program) ||
			!Satchel_Read(next.program + 0x1C, size) || size != source.size) return false;
		Pair current[2];
		for (int j = 0; j < 2; ++j)
		{
			auto p = BlackwaterShops::ScriptPatch::Address(next.program, source.offset[j], sizeof(Pair));
			next.address[j] = reinterpret_cast<uintptr_t>(p);
			if (!p || !Satchel_Read(next.address[j], current[j])) return false;
		}
		if (current[0] != current[1]) return false;
		if (current[0] != Values(-1) && (last.choice < 0 || last.program != next.program ||
			last.address[0] != next.address[0] || last.address[1] != next.address[1] ||
			current[0] != Values(last.choice))) return false;
		const Pair target = Values(choice);
		if (current[0] != target)
		{
			if (!Put(next.address[0], current[0], target)) return false;
			if (!Put(next.address[1], current[1], target))
			{
				Put(next.address[0], target, current[0]);
				return false;
			}
		}
		last = next;
		return true;
	}

	static int selected = -1;
	static unsigned allowed = 0;
	static bool vacant = false;
	struct BackupName
	{
		int donor = -1;
		Ped horse = 0;
		ULONGLONG next = 0, expires = 0, written = 0;
	};
	static BackupName pendingName;
	static ULONGLONG nextBatch = 0, retryProgram = 0;
	static StallRecords startupHorses;

	static unsigned OnlineMask(const SlotInfo (&slots)[kSlots])
	{
		unsigned mask = 0;
		for (int d = 0; d <= DONOR_3; ++d)
			if (g_map[d].valid || g_liveHorse[d] >= 0) mask |= 1u << d;
		const auto &records = g_stallLoaded ? g_stall : startupHorses;
		for (const auto &h : records)
		{
			const int i = h.ownerSlot;
			if (h.status != 'P' || i < 2 || i > 4 || h.donor < 0 || h.donor > DONOR_3 ||
				!slots[i].state || slots[i].gender != h.gender ||
				DonorOfPair(slots[i].breed, slots[i].model) != h.donor) continue;
			if (h.name == ReadName(i)) mask |= 1u << h.donor;
		}
		return mask;
	}

	static void Choose(const SlotInfo (&slots)[kSlots], uint32_t saddle)
	{
		const bool empty = !slots[0].state || !slots[0].model || !slots[0].breed;
		const unsigned pool = Available(slots, saddle, OnlineMask(slots));
		if (pool != allowed || (empty && !vacant))
		{
			LARGE_INTEGER counter;
			QueryPerformanceCounter(&counter);
			selected = Pick(pool, counter.LowPart ^ counter.HighPart);
			allowed = pool;
			nextBatch = 0;
		}
		vacant = empty;
	}

	static void TrackBackup(bool active)
	{
		if (!vacant) return;
		if (pendingName.horse || pendingName.donor != selected || pendingName.expires) pendingName = {};
		if (active && selected >= DONOR_1 && selected <= DONOR_3) pendingName.donor = selected;
	}

	static bool DefaultBackupName(const string &name, int donor)
	{
		if (name.empty() || SameName(name, DefaultHorseName())) return true;
		const string key = "BREED_MURFREEBROOD_MANGE_0" + to_string(donor + 1);
		if (SameName(name, WorldMarkers::Label(key + "_BREED", "")) ||
			SameName(name, WorldMarkers::Label(key, ""))) return true;
		static const char *const breeds[] = { "APPALOOSA", "NOKOTA", "TENNESSEEWALKER" };
		return SameName(name, LocalizedBreedName(breeds[donor]));
	}

	static void NameBackup(const SlotInfo &slot, ULONGLONG now)
	{
		auto &p = pendingName;
		const int d = p.donor;
		if (d < 0 || vacant) return;
		if (slot.state != 1 || DonorOfPair(slot.breed, slot.model) != d ||
			g_map[d].valid || g_liveHorse[d] >= 0 || g_activeStableIndex >= 0 ||
			(p.expires && now >= p.expires))
		{
			p = {};
			return;
		}
		if (now < p.next) return;
		p.next = now + 100;
		if (DLC2::GET_IS_LOADING_SCREEN_ACTIVE()) return;
		if (!p.expires) p.expires = now + 8000;
		const Ped horse = SlotPed(0);
		if (!horse || !ENTITY::DOES_ENTITY_EXIST(horse)) return;
		if ((p.horse && p.horse != horse) || ENTITY::IS_ENTITY_DEAD(horse) ||
			uint32_t(ENTITY::GET_ENTITY_MODEL(horse)) != slot.model)
		{
			p = {};
			return;
		}
		p.horse = horse;
		uint32_t bond = 0;
		if (slot.gender != 1 || !RdG(GIdx(0, 372), bond) || bond != 1 ||
			!PED::_0xA0BC8FAED8CFEB3C(horse) ||
			invoke<Ped>(0x46FA0AE18F4C7FA9ull, PLAYER::PLAYER_ID()) != horse) return;

		const string nickname = WorldMarkers::Label("BREED_MANGY_BACKUP",
			LANGUAGE::_GET_CURRENT_LANGUAGE_ID() == 5 ? "Pangar\xC3\xA9 Desnutrido" : "");
		if (nickname.empty() || nickname.size() > 31) return;
		const string name = ReadName(0);
		if (name == nickname && p.written)
		{
			if (now - p.written >= 1000) p = {};
			return;
		}
		if (name != nickname && !DefaultBackupName(name, d))
		{
			p = {};
			return;
		}
		if (SlotPed(0) != horse || !SameHorseSlot(slot, ReadSlot(0)) || ReadName(0) != name) return;
		if (name != nickname) WriteNameForce(0, nickname);
		if (ReadName(0) != nickname) return;
		invoke<Void>(0x4A48B6E03BABB4ACull, horse, nickname.c_str());
		p.written = now;
	}

	static void Restore()
	{
		for (size_t i = 0; i < _countof(sources); ++i) UpdateSource(i, -1);
		selected = -1;
		allowed = 0;
		vacant = false;
		pendingName = {};
		nextBatch = 0;
	}

	static void Update(bool early)
	{
		const ULONGLONG now = GetTickCount64();
		if (!program)
		{
			if (now < retryProgram) return;
			retryProgram = now + 1000;
			program = StoryHorseRename::ResolveGetProgram();
			if (!program) return;
		}
		if (early)
		{
			scrNativeHandler *table = nullptr;
			uint32_t count = 0;
			if (!ShopScript::GetLiveTable(program, sources[0].script, table, count) &&
				!ShopScript::GetLiveTable(program, sources[1].script, table, count) &&
				!ShopScript::GetLiveTable(program, sources[2].script, table, count)) return;
		}
		uint32_t mode = 0, saddle = 0;
		if (!RdG(1572887 + 12, mode)) return;
		if (mode != UINT32_MAX)
		{
			if (selected >= 0) Restore();
			return;
		}
		SlotInfo slots[kSlots];
		const bool ready = !g_donorMode && RdG(saddleSlot, saddle) && ReadOnlineSlots(slots);
		if (ready) Choose(slots, saddle);
		if (selected < 0) return;
		const bool batch = now >= nextBatch;
		if (batch) nextBatch = now + 150;
		const size_t limit = batch ? _countof(sources) : 3;
		bool active = false;
		for (size_t i = 0; i < limit; ++i)
			if (UpdateSource(i, selected)) active = true;
		if (ready)
		{
			TrackBackup(active);
			if (!early) NameBackup(slots[0], now);
		}
	}

	static SRWLOCK startupLock = SRWLOCK_INIT;
	static bool scriptStarted = false;

	static DWORD WINAPI EarlyStart(void *module)
	{
		const string ini = GetIniPath();
		const bool backup = GetPrivateProfileIntA("Config", "Horse_Mangy_Backup", 0, ini.c_str()) == 1;
		const bool lockdown = GetPrivateProfileIntA("Config", "Clear_All_Bounties_and_Lockdown_Areas", 0, ini.c_str()) == 1;
		if ((backup || lockdown) && NoAutosaveAlert::Supported(GetModuleHandleW(nullptr)))
		{
			for (unsigned attempt = 0; attempt < 30000; ++attempt)
			{
				AcquireSRWLockExclusive(&startupLock);
				const bool stop = scriptStarted;
				if (!stop && lockdown)
				{
#if defined(__clang__) && defined(__MINGW32__)
					(void)DreamakerSehRun([] { LockdownReturn::Capture(); });
#else
					LockdownReturn::Capture();
#endif
				}
				if (!stop && backup)
				{
					if (!attempt)
					{
						StallFile file(StallPath(), GENERIC_READ, OPEN_EXISTING);
						uint64_t generation = 0;
						if (file.handle != INVALID_HANDLE_VALUE && !ReadStallFile(file, startupHorses, generation))
							startupHorses.clear();
					}
#if defined(__clang__) && defined(__MINGW32__)
					(void)DreamakerSehRun([] { Update(true); });
#else
					Update(true);
#endif
				}
				if (!stop && lockdown && attempt == 29999) LockdownReturn::Restore();
				const bool choosing = !stop && lockdown && LockdownReturn::load.phase >= 6 && LockdownReturn::load.phase <= 14;
				const DWORD delay = choosing ? 1u : backup && (stop || selected < 0 || vacant) ? 10u : 25u;
				ReleaseSRWLockExclusive(&startupLock);
				if (stop) break;
				Sleep(delay);
			}
		}
		FreeLibraryAndExitThread(static_cast<HMODULE>(module), 0);
	}

	static void Start(HMODULE module)
	{
		HMODULE hold = nullptr;
		if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(module), &hold)) return;
		const HANDLE thread = CreateThread(nullptr, 0, EarlyStart, hold, 0, nullptr);
		if (thread) CloseHandle(thread);
		else FreeLibrary(hold);
	}

	static void Begin()
	{
		AcquireSRWLockExclusive(&startupLock);
		scriptStarted = true;
		nextBatch = 0;
		ReleaseSRWLockExclusive(&startupLock);
		Tick();
	}

	static void Tick()
	{
		static const bool supported = NoAutosaveAlert::Supported(GetModuleHandleW(nullptr));
		if (g_horseMangyBackup && supported) Update(false);
		else if (selected >= 0) Restore();
	}
}

namespace Gunsmith
{
	using ShopScript::GetScrProgramFn;
	using ShopScript::AcquireCost;
	using ShopScript::CostEntry;
	using ShopScript::kShopCost;
	using ShopScript::kMaxCosts;
	using ShopScript::FindCashEntry;
	using ShopScript::ExchangeSlot;

	static constexpr uint32_t kShopScript = joaat_hash("shop_gunsmith");
	static constexpr uint32_t kEvans = joaat_hash("WEAPON_REPEATER_EVANS");
	static constexpr uint32_t kEvansMission = 0x6C7F0A41;

	static constexpr uint32_t kWeapons[] = {
		joaat_hash("WEAPON_REVOLVER_CATTLEMAN"),
		joaat_hash("WEAPON_REVOLVER_DOUBLEACTION"),
		joaat_hash("WEAPON_REVOLVER_SCHOFIELD"),
		joaat_hash("WEAPON_REVOLVER_LEMAT"),
		joaat_hash("WEAPON_PISTOL_VOLCANIC"),
		joaat_hash("WEAPON_PISTOL_SEMIAUTO"),
		joaat_hash("WEAPON_PISTOL_MAUSER"),
		joaat_hash("WEAPON_PISTOL_M1899"),
		joaat_hash("WEAPON_REPEATER_CARBINE"),
		joaat_hash("WEAPON_REPEATER_WINCHESTER"),
		joaat_hash("WEAPON_REPEATER_HENRY"),
		joaat_hash("WEAPON_REPEATER_EVANS"),
		joaat_hash("WEAPON_RIFLE_VARMINT"),
		joaat_hash("WEAPON_RIFLE_SPRINGFIELD"),
		joaat_hash("WEAPON_RIFLE_BOLTACTION"),
		joaat_hash("WEAPON_SNIPERRIFLE_ROLLINGBLOCK"),
		joaat_hash("WEAPON_SNIPERRIFLE_CARCANO"),
		joaat_hash("WEAPON_SHOTGUN_SAWEDOFF"),
		joaat_hash("WEAPON_SHOTGUN_DOUBLEBARREL"),
		joaat_hash("WEAPON_SHOTGUN_PUMP"),
		joaat_hash("WEAPON_SHOTGUN_REPEATING"),
		joaat_hash("WEAPON_SHOTGUN_SEMIAUTO"),
	};

	struct EditionWeapon
	{
		uint32_t modifier;
		uint32_t item;
	};

	static constexpr EditionWeapon kEditionWeapons[] = {
		{ static_cast<uint32_t>(-2026391750), joaat_hash("WEAPON_PISTOL_VOLCANIC") },
		{ static_cast<uint32_t>(-2040758394), joaat_hash("WEAPON_SHOTGUN_PUMP") },
		{ static_cast<uint32_t>(-2002058406), joaat_hash("WEAPON_RIFLE_VARMINT") },
	};

	static constexpr int kActiveShop = 1914319 + 16855;
	static constexpr int kShopRecords = 1914319 + 3 + 1;
	static constexpr int kShopRecordSize = 446;
	static constexpr int kShopRecordCount = 35;
	static constexpr int kBuyModifiersOffset = 35 + 141 + 1;
	static constexpr int kBuyModifierSize = 7;
	static constexpr int kBuyModifierCount = 20;
	static constexpr uint32_t kItemModifier = 1;
	static int s_editionModifierBase = 0;
	static const EditionWeapon *s_editionModifiers[kBuyModifierCount] = {};

	static bool RestoreEditionPrices()
	{
		bool restored = true;
		for (int i = 0; i < kBuyModifierCount; ++i)
		{
			const EditionWeapon *weapon = s_editionModifiers[i];
			if (!weapon) continue;
			const int entry = s_editionModifierBase + i * kBuyModifierSize;
			uint32_t id = 0, type = 0, item = 0;
			if (!RdG(entry, id) || !RdG(entry + 1, type) || !RdG(entry + 2, item) ||
				(id == weapon->modifier && type == kItemModifier && item == 0 && !WrG(entry + 2, weapon->item)))
			{
				restored = false;
				continue;
			}
			s_editionModifiers[i] = nullptr;
		}
		if (restored) s_editionModifierBase = 0;
		return restored;
	}

	static void UpdateEditionPrices(bool enabled)
	{
		int base = 0;
		uint32_t shop = 0, thread = 0;
		if (enabled && RdG(kActiveShop, shop) && shop < kShopRecordCount &&
			RdG(kActiveShop + 2, thread) && thread && thread != UINT32_MAX &&
			SCRIPT::_0x724CB89D35B283D0(thread) == kShopScript)
			base = kShopRecords + static_cast<int>(shop) * kShopRecordSize + kBuyModifiersOffset;

		if (base != s_editionModifierBase && !RestoreEditionPrices()) return;
		if (!base) return;
		s_editionModifierBase = base;
		for (int i = 0; i < kBuyModifierCount; ++i)
		{
			const int entry = base + i * kBuyModifierSize;
			uint32_t id = 0;
			if (!RdG(entry, id)) continue;
			for (const auto &weapon : kEditionWeapons)
			{
				if (id != weapon.modifier) continue;
				uint32_t type = 0, item = 0, multiplier = 0;
				if (RdG(entry + 1, type) && type == kItemModifier && RdG(entry + 2, item) &&
					item == weapon.item && RdG(entry + 6, multiplier) && multiplier == 0 &&
					WrG(entry + 2, 0))
					s_editionModifiers[i] = &weapon;
				break;
			}
		}
	}

	struct Hook
	{
		uint64_t hash;
		scrNativeHandler replacement;
		scrNativeHandler original;
		scrNativeHandler *slot;
	};

	static void IsVisible(scrNativeCallContext *ctx);
	static void FillCost(scrNativeCallContext *ctx);
	static void FillStockRequirement(scrNativeCallContext *ctx);

	enum NativeSlot { Visibility, CashCost, StockRequirement };
	static Hook s_hooks[] = {
		{ 0x8588A14B75AF096Bull, IsVisible, nullptr, nullptr },
		{ 0x74F7928816E4E181ull, FillCost, nullptr, nullptr },
		{ 0xE0EA5C031AE5539Full, FillStockRequirement, nullptr, nullptr },
	};
	static GetScrProgramFn s_getProgram = nullptr;
	static scrNativeHandler *s_table = nullptr;
	static scrNativeHandler *s_incompatibleTable = nullptr;
	static uint32_t s_unlocks[_countof(kWeapons)] = {};
	static bool s_active = false;
	static int s_evansMissionStatus = 0;

	static int FindEvansMissionStatus()
	{
		constexpr int missionTable = 1835011;
		constexpr int missionStride = 74;
		constexpr int statusTable = 12106;
		constexpr int statusStride = 7;
		uint32_t count = 0;
		if (!RdG(missionTable, count) || count == 0 || count > 200) return 0;
		for (uint32_t i = 0; i < count && i <= 80; ++i)
		{
			const int record = missionTable + 1 + static_cast<int>(i) * missionStride;
			char name[32] = {};
			if (!Satchel_Read(reinterpret_cast<uintptr_t>(getGlobalPtr(record + 8)), name, sizeof(name)) ||
				!memchr(name, 0, sizeof(name)) || joaat_hash(name) != kEvansMission)
				continue;
			uint32_t mission = 0;
			if (RdG(record + 1, mission) && mission > 0 && mission < 771)
				return statusTable + 1 + static_cast<int>(mission) * statusStride + 1;
		}
		return 0;
	}

	static bool EvansMissionIncomplete()
	{
		uint32_t state = 0;
		return s_evansMissionStatus && RdG(s_evansMissionStatus, state) && state < 5;
	}

	static bool ReadWeaponUnlocks()
	{
		bool found = false;
		for (size_t i = 0; i < _countof(kWeapons); ++i)
		{
			s_unlocks[i] = 0;
			AcquireCost cost = {};
			cost.capacity = kMaxCosts;
			cost.additionalCapacity = 10;
			if (!ITEMDATABASE::_0x74F7928816E4E181(kWeapons[i], kShopCost, reinterpret_cast<Any *>(&cost)))
				continue;
			const CostEntry *cash = FindCashEntry(cost);
			if (!cash || static_cast<int32_t>(cash->amount) <= 0) continue;
			s_unlocks[i] = WEAPON::_0x865F36299079FB75(kWeapons[i]);
			found = found || s_unlocks[i] != 0;
		}
		return found;
	}

	static void IsVisible(scrNativeCallContext *ctx)
	{
		const uint32_t unlock = ctx->GetArg<uint32_t>(0);
		s_hooks[Visibility].original(ctx);
		if (!s_active || !g_gunsmithUnlocker || !unlock) return;
		for (uint32_t candidate : s_unlocks)
		{
			if (candidate != unlock) continue;
			*static_cast<uint32_t *>(ctx->m_ReturnValue) = TRUE;
			return;
		}
	}

	static bool IsNaturallyVisible(uint32_t unlock)
	{
		uint64_t arg = unlock;
		uint64_t result = 0;
		scrNativeCallContext ctx = {};
		ctx.m_Args = &arg;
		ctx.m_ArgCount = 1;
		ctx.m_ReturnValue = &result;
		s_hooks[Visibility].original(&ctx);
		return static_cast<uint32_t>(result) != 0;
	}

	static void FillCost(scrNativeCallContext *ctx)
	{
		const uint32_t item = ctx->GetArg<uint32_t>(0);
		const uint32_t costType = ctx->GetArg<uint32_t>(1);
		auto *cost = ctx->GetArg<AcquireCost *>(2);
		s_hooks[CashCost].original(ctx);
		if (!s_active || !g_gunsmithUnlocker || costType != kShopCost || !cost ||
			!*static_cast<const uint32_t *>(ctx->m_ReturnValue))
			return;

		for (size_t i = 0; i < _countof(kWeapons); ++i)
		{
			const uint32_t unlock = s_unlocks[i];
			if (kWeapons[i] != item || !unlock) continue;
			CostEntry *cash = FindCashEntry(*cost);
			if (!cash) return;
			const int32_t amount = static_cast<int32_t>(cash->amount);
			if (amount > 0 && amount <= INT32_MAX / 2 &&
				(!IsNaturallyVisible(unlock) || (item == kEvans && EvansMissionIncomplete())))
				cash->amount = (cash->amount & 0xFFFFFFFF00000000ull) | static_cast<uint32_t>(amount * 2);
			return;
		}
	}

	static void FillStockRequirement(scrNativeCallContext *ctx)
	{
		const uint32_t item = ctx->GetArg<uint32_t>(1);
		auto *rule = ctx->GetArg<uint64_t *>(4);
		s_hooks[StockRequirement].original(ctx);
		if (!s_active || !g_gunsmithUnlocker || !rule ||
			!*static_cast<const uint32_t *>(ctx->m_ReturnValue) || rule[2] != 1)
			return;

		if (item != kEvans || rule[0] != joaat_hash("INV_REQ_TYPE_MISSION_COMPLETE") ||
			rule[1] != kEvansMission || !EvansMissionIncomplete())
			return;
		for (size_t i = 0; i < _countof(kWeapons); ++i)
		{
			if (kWeapons[i] != item || !s_unlocks[i]) continue;
			rule[0] = joaat_hash("INV_REQ_TYPE_WEAPON_UNLOCKED_FOR_PURCHASE");
			rule[1] = item;
			return;
		}
	}

	static bool Restore(scrNativeHandler *liveTable)
	{
		s_active = false;
		bool restored = true;
		for (Hook &hook : s_hooks)
		{
			if (!hook.slot) continue;
			if (liveTable && liveTable == s_table)
			{
				scrNativeHandler current = nullptr;
				if (!Satchel_Read(reinterpret_cast<uintptr_t>(hook.slot), current) ||
					(current == hook.replacement && !ExchangeSlot(hook.slot, hook.replacement, hook.original)))
				{
					restored = false;
					continue;
				}
			}
			hook.slot = nullptr;
		}
		if (restored) s_table = nullptr;
		return restored;
	}

	static bool FindSlots(scrNativeHandler *table, uint32_t count, scrNativeHandler **slots)
	{
		const GetNativeHandlerFn lookup = ResolveNativeHandlerLookup();
		if (!lookup) return false;
		vector<scrNativeHandler> entries(count);
		if (!Satchel_Read(reinterpret_cast<uintptr_t>(table), entries.data(), entries.size() * sizeof(entries[0])))
			return false;

		for (size_t i = 0; i < _countof(s_hooks); ++i)
		{
			Hook &hook = s_hooks[i];
			hook.original = lookup(hook.hash);
			if (!hook.original) return false;
			for (size_t j = 0; j < entries.size(); ++j)
			{
				if (entries[j] != hook.original) continue;
				if (slots[i]) return false;
				slots[i] = &table[j];
			}
			if (!slots[i]) return false;
			for (size_t j = 0; j < i; ++j)
				if (slots[i] == slots[j]) return false;
		}
		return true;
	}

	static void Tick()
	{
		const bool enabled = g_gunsmithUnlocker &&
			!NETWORK::NETWORK_IS_SESSION_ACTIVE() && !NETWORK::NETWORK_IS_GAME_IN_PROGRESS();
		UpdateEditionPrices(enabled);
		if (!g_gunsmithUnlocker && !s_table)
		{
			s_incompatibleTable = nullptr;
			return;
		}
		static DWORD last = 0;
		const DWORD now = GetTickCount();
		if (now - last < 250) return;
		last = now;

		if (enabled && !s_getProgram)
		{
			static const GetScrProgramFn getProgram = StoryHorseRename::ResolveGetProgram();
			s_getProgram = getProgram;
			if (!s_getProgram) return;
		}

		scrNativeHandler *liveTable = nullptr;
		uint32_t count = 0;
		if (!ShopScript::GetLiveTable(s_getProgram, kShopScript, liveTable, count)) liveTable = nullptr;
		if (!enabled || s_incompatibleTable != liveTable) s_incompatibleTable = nullptr;
		if (s_active && enabled && liveTable == s_table) return;
		if (s_table && !Restore(liveTable)) return;
		if (!enabled || !liveTable || liveTable == s_incompatibleTable) return;

		scrNativeHandler *slots[_countof(s_hooks)] = {};
		if (!FindSlots(liveTable, count, slots))
		{
			s_incompatibleTable = liveTable;
			return;
		}
		if (!ReadWeaponUnlocks()) return;
		s_evansMissionStatus = FindEvansMissionStatus();

		s_table = liveTable;
		for (size_t i = 0; i < _countof(s_hooks); ++i)
		{
			Hook &hook = s_hooks[i];
			if (!ExchangeSlot(slots[i], hook.original, hook.replacement))
			{
				Restore(liveTable);
				s_incompatibleTable = liveTable;
				return;
			}
			hook.slot = slots[i];
		}
		s_active = true;
	}

	static void Shutdown()
	{
		RestoreEditionPrices();
		if (!s_table) return;
		scrNativeHandler *liveTable = nullptr;
		uint32_t count = 0;
		Restore(ShopScript::GetLiveTable(s_getProgram, kShopScript, liveTable, count) ? liveTable : nullptr);
	}
}

namespace Tailor
{
	using StoryHorseRename::GetScrProgramFn;

	static constexpr uint32_t kTailorScript = joaat_hash("shop_tailor");
	static constexpr uint32_t kGeneralScript = joaat_hash("shop_general");
	static constexpr uint32_t kClothingStock = joaat_hash("ST_CLOTHING");
	static constexpr uint32_t kInShop = joaat_hash("INV_REQ_TYPE_IN_SHOP");
	static constexpr uint32_t kStoryMode = joaat_hash("INV_REQ_TYPE_SP");
	static constexpr uint32_t kClothing = joaat_hash("CLOTHING");
	static bool IsGarmentCategory(uint32_t category)
	{
		switch (category)
		{
			case joaat_hash("CI_CATEGORY_WARDROBE_HAT"):
			case joaat_hash("CI_CATEGORY_WARDROBE_SHIRT"):
			case joaat_hash("CI_CATEGORY_WARDROBE_VEST"):
			case joaat_hash("CI_CATEGORY_WARDROBE_PANT"):
			case joaat_hash("CI_CATEGORY_WARDROBE_BOOTS"):
			case joaat_hash("CI_CATEGORY_WARDROBE_CHAPS"):
			case joaat_hash("CI_CATEGORY_WARDROBE_NECKWEAR"):
			case joaat_hash("CI_CATEGORY_WARDROBE_SUSPENDERS"):
			case joaat_hash("CI_CATEGORY_WARDROBE_GLOVES"):
			case 0x6F58734F: case 0xC8F18EFC: case 0xEE36E737:
				return true;
			default:
				return false;
		}
	}

	struct ColourPage
	{
		uint32_t layout, page, count;
		initializer_list<uint32_t> extra;
	};

	static const ColourPage kColours[] = {
		{ 0x00D9F2BA, 0x29E6B4B3, 11, { 0xB4B8EF9C } },
		{ 0x00D9F2BA, 0x80500251, 9, { 0x673A0749 } },
		{ 0x00D9F2BA, 0xB636149B, 9, { 0xFA1FAD0B } },
		{ 0x00D9F2BA, 0xCE5A9FCD, 8, { 0x6D6D5755, 0x97ABABD1 } },
		{ 0x10E69C7C, 0x60CF96F7, 14, { 0xFFF64C8A, 0x95270C53, 0x169F8F4A, 0x2126A458 } },
		{ 0x10E69C7C, 0x8C5A87B4, 20, { 0x19689676 } },
		{ 0x10E69C7C, 0x96E2D34D, 20, { 0x451BD071, 0x96D20478 } },
		{ 0x10E69C7C, 0xAE0D023C, 8, { 0x7EF7B514, 0x93DD9007 } },
		{ 0x10E69C7C, 0xB733B5FD, 6, { 0xE24FE499, 0x318D40B7, 0xF2E9C5B1 } },
		{ 0x10E69C7C, 0xBEB7656A, 14, { 0x4356E44A, 0x6FDABD55 } },
		{ 0x10E69C7C, 0xC6619EB8, 9, { 0xD00D4014, 0x888DF417 } },
		{ 0x11964EA9, 0x26699425, 6, { 0x94F7AE6E, 0x4EC52AA0, 0x21194F45, 0x6AB8E287 } },
		{ 0x11964EA9, 0x9BE2366D, 16, { 0x2D3C090C, 0x24B42FE4, 0x2EE54446, 0x13508D1D } },
		{ 0x11964EA9, 0xE9B03FCE, 9, { 0x14AD04A8, 0x50A2F964 } },
		{ 0x3344CA48, 0x41D8B2AB, 9, { 0x11E173FA } },
		{ 0x3344CA48, 0x5661B9B3, 7, { 0xBCCF1686, 0xE17ADFDD, 0x265AE99C } },
		{ 0x3344CA48, 0x5E35328F, 6, { 0x550183EF } },
		{ 0x3344CA48, 0x883A51A9, 8, { 0x7370DF5A } },
		{ 0x3344CA48, 0xA78DD31F, 7, { 0x7445D866, 0xD9C90527, 0x7CB74B05 } },
		{ 0x3344CA48, 0xAF2A354E, 5, { 0x258D6A24 } },
		{ 0x3344CA48, 0xD8EACFCE, 6, { 0xDE9B6D84, 0xC8054058 } },
		{ 0x34299EB8, 0x0C373873, 8, { 0xA57BC291, 0x565FD039 } },
		{ 0x34299EB8, 0x0FEE95DD, 5, { 0x26FEB3EF, 0xCB07100F, 0x815AE8A6, 0x50B98764 } },
		{ 0x34299EB8, 0x18A1373E, 9, { 0x00498AA3 } },
		{ 0x34299EB8, 0x3795F172, 9, { 0xE7DE9EEB } },
		{ 0x34299EB8, 0x436CF1C9, 8, { 0x0EBF63B6 } },
		{ 0x34299EB8, 0x49F9CCF5, 7, { 0x47922DD6 } },
		{ 0x34299EB8, 0x6BF32EC9, 7, { 0x2D207906 } },
		{ 0x34299EB8, 0xD5B89A3C, 9, { 0x2F6418EC } },
		{ 0x34299EB8, 0xE21E69CC, 8, { 0xA3CDE76F, 0xF2F4863E } },
		{ 0x34299EB8, 0xF7705B9A, 7, { 0x2E74CFDE, 0x6BC9CA5B } },
		{ 0x60F31DC3, 0x3027C65B, 8, { 0x77B6A0D8, 0x8E1BCDA2, 0xD6D6DF1B } },
		{ 0x60F31DC3, 0x5C4E3AED, 8, { 0x00DAF6E9, 0x0F1E930C } },
		{ 0x60F31DC3, 0x75304105, 8, { 0xC2AD4C0C, 0xD166D2F9, 0x67F696AC, 0x8B3E5D3B } },
		{ 0x60F31DC3, 0x8D54B95F, 10, { 0xCB1F62EF, 0xB444C132 } },
		{ 0x60F31DC3, 0xC4C8DF08, 8, { 0x36B8E374, 0x70CA0AB7, 0x92454DAD, 0x33FA9119, 0x47103744 } },
		{ 0x60F31DC3, 0xFCAA0570, 8, { 0x257A356C } },
		{ 0x6D4672C0, 0x801B36E0, 6, { 0x5C164AB0, 0x5F29D0DF, 0x3A9D87C7, 0x48D0242C } },
		{ 0x6D4672C0, 0x97BA59D7, 9, { 0x874181F3, 0xBCACECC9 } },
		{ 0x6D4672C0, 0xC4C69927, 3, { 0x5D5D9122 } },
		{ 0x6D4672C0, 0xE98B6369, 14, { 0x541721EE, 0x63CA4AEF } },
		{ 0x6D4672C0, 0xF1695D52, 6, { 0x5B26883F, 0x6A38A663, 0x928F7714, 0x9D6E8CD2 } },
		{ 0x868C09F3, 0x89460927, 7, { 0x71B6D9F2, 0x6E7153A2, 0x0AA10BCC } },
		{ 0x868C09F3, 0x9F743D96, 6, { 0xD8B5F741, 0x90E0E798 } },
		{ 0x914C798B, 0x1419D79A, 7, { 0x454BD427, 0x99D2C74F, 0x49C95D2A } },
		{ 0x914C798B, 0x2813E05E, 8, { 0x65869B8F } },
		{ 0x914C798B, 0x4C1BA3F1, 4, { 0x84DBD793 } },
		{ 0x914C798B, 0x56F1AAB6, 5, { 0x6E03ADEE } },
		{ 0x914C798B, 0x6BEFE8E1, 3, { 0x93795C24 } },
		{ 0x914C798B, 0x6F962E7C, 4, { 0x0EB13E05 } },
		{ 0x914C798B, 0x86314398, 4, { 0x81C675FE } },
		{ 0x914C798B, 0xB33F56D6, 9, { 0x3450EF27 } },
		{ 0x914C798B, 0xCEFF1473, 6, { 0xB5397EC9 } },
		{ 0x914C798B, 0xED6D3FFA, 5, { 0x2242A5B3, 0x90688205, 0xC5A4EC7D } },
		{ 0x914C798B, 0xF81B3E85, 6, { 0xE9232350 } },
		{ 0xFDAEE957, 0xB35ACE0E, 10, { 0x955C3152 } },
	};

	static constexpr uint32_t kBlackwater = joaat_hash("SHOP_BLK_TAILOR");
	static constexpr uint32_t kSaintDenis = joaat_hash("SHOP_SDN_TAILOR");
	static constexpr uint32_t kValentine = joaat_hash("SHOP_VAL_GENERAL_STORE");
	static constexpr uint32_t kHats = 0xC1404AA2, kAccessories = 0xAD6A9874;
	static constexpr uint32_t kHatPage = 0xE7071298, kAccessoryPage = 0x6949C39D;
	static constexpr uint32_t kVestPage = 0xA64B1E60, kPantsPage = 0x25F01B6F, kBootPage = 0xD29E0DA8;
	static constexpr uint32_t kGloveLayout = 0x4FC4FA7C, kGlovePage = 0xED89A37D;
	static constexpr uint32_t kGloveStyle = 0x73EAB710, kFieldGloves = 0x431BF28B;
	static constexpr uint32_t kGlovesAndTies = 0x6B86D454, kSuspenders = 0x79BA70BB, kSpurs = 0x4FE41D0F;

	static bool IsStoreStyle(uint32_t item)
	{
		switch (item)
		{
			case joaat_hash("CLOTHING_STYLE_HAT_002"):
			case joaat_hash("CLOTHING_STYLE_HAT_003"):
			case joaat_hash("CLOTHING_STYLE_HAT_004"):
			case joaat_hash("CLOTHING_STYLE_HAT_005"):
			case joaat_hash("CLOTHING_STYLE_HAT_006"):
			case joaat_hash("CLOTHING_STYLE_HAT_007"):
			case joaat_hash("CLOTHING_STYLE_HAT_008"):
			case joaat_hash("CLOTHING_STYLE_HAT_009"):
			case joaat_hash("CLOTHING_STYLE_HAT_010"):
			case joaat_hash("CLOTHING_STYLE_HAT_011"):
			case joaat_hash("CLOTHING_STYLE_HAT_012"):
			case joaat_hash("CLOTHING_STYLE_HAT_013"):
			case joaat_hash("CLOTHING_STYLE_HAT_027"):
			case joaat_hash("CLOTHING_STYLE_HAT_028"):
			case joaat_hash("CLOTHING_STYLE_HAT_029"):
			case joaat_hash("CLOTHING_STYLE_HAT_030"):
			case joaat_hash("CLOTHING_STYLE_HAT_031"):
			case joaat_hash("CLOTHING_STYLE_HAT_032"):
			case joaat_hash("CLOTHING_STYLE_HAT_033"):
			case joaat_hash("CLOTHING_STYLE_HAT_034"):
			case joaat_hash("CLOTHING_STYLE_HAT_015"):
			case joaat_hash("CLOTHING_STYLE_HAT_016"):
			case joaat_hash("CLOTHING_STYLE_HAT_038"):
			case joaat_hash("CLOTHING_STYLE_COAT_001"):
			case joaat_hash("CLOTHING_STYLE_COAT_009"):
			case joaat_hash("CLOTHING_STYLE_COAT_011"):
			case joaat_hash("CLOTHING_STYLE_COAT_012"):
			case joaat_hash("CLOTHING_STYLE_COAT_013"):
			case joaat_hash("CLOTHING_STYLE_COAT_014"):
			case joaat_hash("CLOTHING_STYLE_COAT_016"):
			case joaat_hash("CLOTHING_STYLE_SHIRT_000"):
			case joaat_hash("CLOTHING_STYLE_SHIRT_005"):
			case joaat_hash("CLOTHING_STYLE_SHIRT_006"):
			case joaat_hash("CLOTHING_STYLE_SHIRT_009"):
			case joaat_hash("CLOTHING_STYLE_SHIRT_010"):
			case joaat_hash("CLOTHING_STYLE_UST_000"):
			case joaat_hash("CLOTHING_STYLE_VEST_000"):
			case joaat_hash("CLOTHING_STYLE_VEST_004"):
			case joaat_hash("CLOTHING_STYLE_VEST_009"):
			case joaat_hash("CLOTHING_STYLE_VEST_010"):
			case joaat_hash("CLOTHING_STYLE_VEST_011"):
			case joaat_hash("CLOTHING_STYLE_PANTS_000_CHINO"):
			case joaat_hash("CLOTHING_STYLE_PANTS_000_JEAN"):
			case joaat_hash("CLOTHING_STYLE_PANTS_000_PADDED_SADDLE_CHINO"):
			case joaat_hash("CLOTHING_STYLE_PANTS_000_SADDLE_CHINO"):
			case joaat_hash("CLOTHING_STYLE_PANTS_000_SADDLE_JEAN"):
			case joaat_hash("CLOTHING_STYLE_PANTS_006"):
			case joaat_hash("CLOTHING_STYLE_PANTS_007"):
			case joaat_hash("CLOTHING_STYLE_PANTS_011"):
			case joaat_hash("CLOTHING_STYLE_PANTS_012"):
			case joaat_hash("CLOTHING_STYLE_PANTS_013"):
			case joaat_hash("CLOTHING_STYLE_BOOT_003"):
			case joaat_hash("CLOTHING_STYLE_BOOT_004"):
			case joaat_hash("CLOTHING_STYLE_BOOT_005"):
			case joaat_hash("CLOTHING_STYLE_BOOT_006"):
			case joaat_hash("CLOTHING_STYLE_BOOT_007"):
			case joaat_hash("CLOTHING_STYLE_BOOT_008"):
			case joaat_hash("CLOTHING_STYLE_BOOT_009"):
			case joaat_hash("CLOTHING_STYLE_BOOT_010"):
			case joaat_hash("CLOTHING_STYLE_BOOT_012"):
			case joaat_hash("CLOTHING_STYLE_BOOT_015"):
			case joaat_hash("CLOTHING_STYLE_BOOT_016"):
			case joaat_hash("CLOTHING_STYLE_BOOT_017"):
			case joaat_hash("CLOTHING_STYLE_BOOT_025"):
			case joaat_hash("CLOTHING_STYLE_BOOT_026"):
			case joaat_hash("CLOTHING_STYLE_BOOT_027"):
			case joaat_hash("CLOTHING_STYLE_BOOT_028"):
			case joaat_hash("CLOTHING_STYLE_BOOT_032"):
			case joaat_hash("CLOTHING_STYLE_BOOT_033"):
			case joaat_hash("CLOTHING_STYLE_BOOT_034"):
			case joaat_hash("CLOTHING_STYLE_BOOT_036"):
			case joaat_hash("CLOTHING_STYLE_BOOT_037"):
			case joaat_hash("CLOTHING_STYLE_BOOT_000"):
			case joaat_hash("CLOTHING_STYLE_GLOVES_001"):
			case joaat_hash("CLOTHING_STYLE_GLOVES_002"):
			case joaat_hash("CLOTHING_STYLE_GLOVES_004"):
			case joaat_hash("CLOTHING_STYLE_NECKTIE_002"):
			case joaat_hash("CLOTHING_STYLE_NECKTIE_003"):
			case joaat_hash("CLOTHING_STYLE_SUSPENDERS_000"):
			case joaat_hash("CLOTHING_STYLE_SUSPENDERS_005"):
			case joaat_hash("CLOTHING_STYLE_SUSPENDERS_006"):
			case joaat_hash("CLOTHING_STYLE_SUSPENDERS_007"):
			case joaat_hash("CLOTHING_STYLE_SPATS_000"):
			case joaat_hash("CLOTHING_STYLE_SPATS_001"):
			case joaat_hash("CLOTHING_STYLE_SPURS_000"):
			case joaat_hash("CLOTHING_STYLE_SPURS_001"):
			case joaat_hash("CLOTHING_STYLE_SPURS_002"):
			case joaat_hash("CLOTHING_STYLE_SPURS_003"):
			case joaat_hash("CLOTHING_STYLE_SPURS_004"):
			case joaat_hash("CLOTHING_STYLE_SPURS_005"):
			case joaat_hash("CLOTHING_STYLE_SPURS_006"):
			case joaat_hash("CLOTHING_STYLE_SPURS_013"):
			case joaat_hash("CLOTHING_STYLE_SPURS_014"):
			case joaat_hash("CLOTHING_STYLE_SPURS_022"):
			case joaat_hash("CLOTHING_STYLE_CHAPS_000"):
			case joaat_hash("CLOTHING_STYLE_CHAPS_002"):
			case joaat_hash("CLOTHING_STYLE_GLOVES_000"):
				return true;
			default:
				return false;
		}
	}

	static uint32_t ExtraPage(uint32_t layout, uint32_t menu, uint32_t index)
	{
		if (layout != kBlackwater && layout != kSaintDenis) return 0;
		if (menu == kHats && index == 6) return kHatPage;
		if (menu == kAccessories && layout == kSaintDenis && index == 6) return kAccessoryPage;
		return 0;
	}

	static const ColourPage *Colours(uint32_t layout, uint32_t page)
	{
		for (const auto &row : kColours)
			if (row.layout == layout && row.page == page) return &row;
		return nullptr;
	}

	struct StoreOutfit
	{
		uint32_t item;
		uint32_t style;
		int minimumHonor;
		uint32_t shop;
	};

	static constexpr StoreOutfit kStoreOutfits[] = {
		{ joaat_hash("CLOTHING_OUTFIT_NEW_RHDSHOP_001_H"), joaat_hash("CLOTHING_STYLE_OUTFIT_NEW_RHDSHOP_001_H"), 120, 28 },
		{ joaat_hash("CLOTHING_OUTFIT_NEW_RHDSHOP_002_H"), joaat_hash("CLOTHING_STYLE_OUTFIT_NEW_RHDSHOP_002_H"), 240, 28 },
		{ joaat_hash("CLOTHING_OUTFIT_AMDSHOP_001_H"), joaat_hash("CLOTHING_STYLE_OUTFIT_AMDSHOP_001_H"), 120, 95 },
		{ joaat_hash("CLOTHING_OUTFIT_AMDSHOP_002_H"), joaat_hash("CLOTHING_STYLE_OUTFIT_AMDSHOP_002_H"), 240, 95 },
		{ joaat_hash("CLOTHING_OUTFIT_NEW_VALSHOP_001_H"), joaat_hash("CLOTHING_STYLE_OUTFIT_NEW_VALSHOP_001_H"), 120, 74 },
		{ joaat_hash("CLOTHING_OUTFIT_NEW_VALSHOP_002_H"), joaat_hash("CLOTHING_STYLE_OUTFIT_NEW_VALSHOP_002_H"), 240, 74 },
		{ joaat_hash("CLOTHING_OUTFIT_NEW_WALSHOP_001_H"), joaat_hash("CLOTHING_STYLE_OUTFIT_NEW_WALSHOP_001_H"), 120, 87 },
		{ joaat_hash("CLOTHING_OUTFIT_NEW_WALSHOP_002_H"), joaat_hash("CLOTHING_STYLE_OUTFIT_NEW_WALSHOP_002_H"), 240, 87 },
		{ joaat_hash("CLOTHING_OUTFIT_NEW_TBLSHOP_001_H"), joaat_hash("CLOTHING_STYLE_OUTFIT_NEW_TBLSHOP_001_H"), 120, 90 },
		{ joaat_hash("CLOTHING_OUTFIT_NEW_TBLSHOP_002_H"), joaat_hash("CLOTHING_STYLE_OUTFIT_NEW_TBLSHOP_002_H"), 240, 90 },
		{ joaat_hash("CLOTHING_OUTFIT_NEW_STRSHOP_001_H"), joaat_hash("CLOTHING_STYLE_OUTFIT_NEW_STRSHOP_001_H"), 120, 61 },
		{ joaat_hash("CLOTHING_OUTFIT_NEW_STRSHOP_002_H"), joaat_hash("CLOTHING_STYLE_OUTFIT_NEW_STRSHOP_002_H"), 240, 61 },
		{ joaat_hash("CLOTHING_OUTFIT_NEW_SDSHOP_001_H"), joaat_hash("CLOTHING_STYLE_OUTFIT_NEW_SDSHOP_001_H"), 120, 47 },
		{ joaat_hash("CLOTHING_OUTFIT_NEW_SDSHOP_002_H"), joaat_hash("CLOTHING_STYLE_OUTFIT_NEW_SDSHOP_002_H"), 240, 47 },
		{ joaat_hash("CLOTHING_OUTFIT_NEW_BLCKSHOP_001_H"), joaat_hash("CLOTHING_STYLE_OUTFIT_NEW_BLCKSHOP_001_H"), 120, 17 },
		{ joaat_hash("CLOTHING_OUTFIT_NEW_BLCKSHOP_002_H"), joaat_hash("CLOTHING_STYLE_OUTFIT_NEW_BLCKSHOP_002_H"), 240, 17 },
	};

	static bool IsShopOutfit(uint32_t item)
	{
		for (const auto &outfit : kStoreOutfits)
			if (outfit.item == item) return true;
		return false;
	}

	template<uint32_t Script>
	struct OutfitShop
	{
		static constexpr bool kIsTailor = Script == kTailorScript;

		static OutfitShop &Instance()
		{
			static OutfitShop instance;
			return instance;
		}

		static void RoundOutfitPrice(scrNativeCallContext *ctx)
		{
			Instance().HandleRoundPrice(ctx);
		}

		static void FillStockRequirement(scrNativeCallContext *ctx)
		{
			Instance().HandleStockRequirement(ctx);
		}

		GetScrProgramFn s_getProgram = nullptr;
		uint32_t s_programHash = Script;
		scrNativeHandler s_isUnlocked = nullptr;
		ShopScript::PriceHook s_pricing;
		scrNativeHandler s_itemInfo = nullptr;
		scrNativeHandler s_itemCost = nullptr;
		scrNativeHandler *s_table = nullptr;
		scrNativeHandler *s_incompatible = nullptr;
		bool s_active = false;

		enum ShopCall { Stock, StockItem, MenuId, MenuIndex, MenuPage, PageInfo, PageItem, ItemUI, CallCount };
		struct Binding
		{
			scrNativeHandler *slot;
			scrNativeHandler original, replacement;
		};

		scrNativeHandler original[CallCount] = {};
		vector<Binding> bindings;

		static void Forward(scrNativeHandler fn, scrNativeCallContext *ctx, uint32_t layout, uint32_t page, uint32_t index)
		{
			uint64_t args[6] = { layout, page, index };
			for (uint32_t i = 3; i < ctx->m_ArgCount; ++i) args[i] = ctx->m_Args[i];
			auto *saved = ctx->m_Args;
			ctx->m_Args = args;
			fn(ctx);
			ctx->m_Args = saved;
		}

		static void FillItemUI(scrNativeCallContext *ctx)
		{
			auto &shop = Instance();
			auto fn = shop.original[ItemUI];
			if (!kIsTailor || !g_tailorUnlocker || !shop.s_active || !ctx->m_Args || ctx->m_ArgCount != 2 ||
				!ctx->m_ReturnValue || ctx->GetArg<uint32_t>(0) != kGloveStyle || !ActiveShop()) return fn(ctx);

			auto *ui = ctx->GetArg<uint64_t *>(1);
			fn(ctx);
			if (!ui || !*static_cast<const uint32_t *>(ctx->m_ReturnValue)) return;

			static constexpr char fieldGloveArt[] = "ui_clothing_style_gloves_005";
			uint64_t fields[18] = {};
			if (!Satchel_Read(reinterpret_cast<uintptr_t>(ui), fields)) return;
			for (size_t i = 3; i + 2 < _countof(fields); i += 3)
			{
				if (uint32_t(fields[i + 2]) != joaat_hash("grid_of_4_layout_0")) continue;
				ui[i] = reinterpret_cast<uintptr_t>(fieldGloveArt);
				break;
			}
		}

		template<ShopCall call>
		static void Catalogue(scrNativeCallContext *ctx)
		{
			auto &shop = Instance();
			auto fn = shop.original[call];
			constexpr uint32_t count = call == PageItem ? 6 : (call == MenuIndex || call == MenuPage ? 4 : 3);
			if (!g_tailorUnlocker || !shop.s_active || ctx->m_ArgCount != count || !ctx->m_Args ||
				!ctx->m_ReturnValue || !shop.ActiveShop()) return fn(ctx);
			const uint32_t layout = ctx->GetArg<uint32_t>(0);
			const uint32_t key = ctx->GetArg<uint32_t>(1);
			auto *out = ctx->GetArg<uint64_t *>(call == PageItem ? 3 : count - 1);
			auto *ok = static_cast<uint32_t *>(ctx->m_ReturnValue);
			if (!out) return fn(ctx);

			if (call == StockItem)
			{
				fn(ctx);
				if (!*ok && layout == joaat_hash("ST_TAILOR") && (key == 0x1DE06143 || key == 0xFCE79F5E))
				{
					uint64_t args[] = { kClothingStock, key, ctx->m_Args[2] };
					*ok = Query(fn, args, 3) && uint32_t(out[0]) == key;
					if (*ok) out[2] = 0;
				}
				return;
			}
			if (call == MenuId || call == MenuIndex)
			{
				fn(ctx);
				if (*ok && ExtraPage(layout, uint32_t(out[0]), uint32_t(out[5]))) ++out[5];
				return;
			}
			if (call == MenuPage)
			{
				const uint32_t index = ctx->GetArg<uint32_t>(2);
				if ((layout == kBlackwater || layout == kSaintDenis) && key == kAccessories && index >= 3)
				{
					if (index >= 7) { *ok = 0; return; }
					if (index > 3) return Forward(fn, ctx, layout, key, index - 1);
					*out = kAccessoryPage;
				}
				else
				{
					const auto page = ExtraPage(layout, key, index);
					if (!page) return fn(ctx);
					*out = page;
				}
				*ok = 1;
				return;
			}

			const bool book = layout == kBlackwater || layout == kSaintDenis;
			const bool gloves = layout == kGloveLayout && key == kGlovePage;
			if (call == PageInfo)
			{
				if (book && (key == kHatPage || key == kAccessoryPage || key == kVestPage))
				{
					uint64_t args[] = { kValentine, key == kVestPage ? 0x4DCF09B1u : key, ctx->m_Args[2] };
					*ok = Query(fn, args, 3);
					if (*ok) out[0] = key;
					return;
				}
				fn(ctx);
				if (!*ok || uint32_t(out[0]) != key) return;
				if (gloves) out[3] = 1;
				else if (const auto *row = Colours(layout, key))
					if (uint32_t(out[3]) == row->count) out[3] = row->count + row->extra.size();
				return;
			}

			const uint32_t index = ctx->GetArg<uint32_t>(2);
			if (book && index < 4)
			{
				if (key == kHatPage)
				{
					if (index < 2) return Forward(fn, ctx, kValentine, key, index + 2);
					if (index == 2) return Forward(fn, ctx, kValentine, 0x4254C936, 0);
					return Forward(fn, ctx, layout, kPantsPage, 3);
				}
				if (key == kGlovesAndTies)
				{
					if (index == 0) return fn(ctx);
					if (index == 1) return Forward(fn, ctx, kGloveLayout, 0x0C7F4278, 1);
					if (index == 2) return Forward(fn, ctx, layout, key, 3);
					return Forward(fn, ctx, layout, kSuspenders, 0);
				}
				if (key == kSuspenders)
				{
					if (index < 2) return Forward(fn, ctx, layout, key, index + 1);
					return Forward(fn, ctx, kValentine, kAccessoryPage, index - 1);
				}
				if (key == kAccessoryPage)
				{
					if (index == 0) return Forward(fn, ctx, layout, kSuspenders, 3);
					if (index == 1) return Forward(fn, ctx, layout, kSpurs, 0);
					return Forward(fn, ctx, layout, kGlovesAndTies, index - 1);
				}
				if (key == kSpurs)
				{
					if (index < 3) return Forward(fn, ctx, layout, key, index + 1);
					return Forward(fn, ctx, layout, kBootPage, 3);
				}
				if (key == kVestPage) return Forward(fn, ctx, kValentine, 0x4DCF09B1, index);
				if (key == kPantsPage && index == 3) return Forward(fn, ctx, kValentine, 0x134A289C, index);
				if (key == kBootPage && index == 3) return Forward(fn, ctx, kValentine, 0x509A9F45, 1);
			}
			if (gloves)
			{
				if (index != 0) { *ok = 0; return; }
				Forward(fn, ctx, layout, key, 2);
				if (*ok && uint32_t(*out) != kFieldGloves) *ok = 0;
				return;
			}
			const auto *row = Colours(layout, key);
			if (!row || index < row->count || index - row->count >= row->extra.size()) return fn(ctx);
			Forward(fn, ctx, layout, key, 0);
			if (*ok) *out = row->extra.begin()[index - row->count];
		}

		static bool IsTailor(uint32_t shop)
		{
			return shop == 17 || shop == 47;
		}

		static uint32_t ActiveShop()
		{
			uint32_t shop = 0;
			if (!RdG(1914319 + 16855 + 1, shop) || IsTailor(shop) != kIsTailor) return 0;
			return shop;
		}

		static const StoreOutfit *FindStoreOutfit(uint32_t item, uint32_t shop)
		{
			for (const auto &outfit : kStoreOutfits)
				if (outfit.shop == shop && (outfit.item == item || outfit.style == item)) return &outfit;
			return nullptr;
		}

		static bool Query(scrNativeHandler handler, uint64_t *args, uint32_t count)
		{
			uint64_t result = 0;
			scrNativeCallContext ctx = {};
			ctx.m_ReturnValue = &result;
			ctx.m_ArgCount = count;
			ctx.m_Args = args;
			handler(&ctx);
			return static_cast<uint32_t>(result) != 0;
		}

		bool NeedsHonorPremium(const StoreOutfit &outfit, bool &required)
		{
			required = false;
			if (!s_isUnlocked) return false;

			uint64_t arg = outfit.item;
			if (Query(s_isUnlocked, &arg, 1)) return true;

			uint32_t honor = 0;
			if (!RdG(40 + 11095 + 35, honor)) return false;
			required = static_cast<int32_t>(honor) < outfit.minimumHonor;
			return true;
		}

		void HandleRoundPrice(scrNativeCallContext *ctx)
		{
			uint32_t item = 0;
			if (!s_pricing.Round(ctx, item)) return;

			if (!g_tailorUnlocker || !s_active || !s_pricing.s_price.address) return;
			const StoreOutfit *outfit = FindStoreOutfit(item, ActiveShop());
			bool premium = false;
			if (!outfit || !NeedsHonorPremium(*outfit, premium) || !premium) return;
			auto *amount = static_cast<int32_t *>(ctx->m_ReturnValue);
			if (*amount > 0 && *amount <= INT32_MAX / 2) *amount *= 2;
		}

		bool IsRetailGarment(uint32_t item)
		{
			uint64_t info[6] = {};
			uint64_t itemArgs[] = { item, reinterpret_cast<uintptr_t>(info) };
			if (!Query(s_itemInfo, itemArgs, _countof(itemArgs)) ||
				uint32_t(info[2]) != kClothing || !IsGarmentCategory(uint32_t(info[1])))
				return false;

			ShopScript::AcquireCost cost = {};
			cost.capacity = ShopScript::kMaxCosts;
			cost.additionalCapacity = 10;
			uint64_t costArgs[] = { item, ShopScript::kShopCost, reinterpret_cast<uintptr_t>(&cost) };
			if (!Query(s_itemCost, costArgs, _countof(costArgs))) return false;
			const auto *cash = ShopScript::FindCashEntry(cost);
			return cash && uint32_t(cost.count) == 1 && static_cast<int32_t>(cash->amount) > 0;
		}

		void HandleStockRequirement(scrNativeCallContext *ctx)
		{
			if (ctx->m_ArgCount != 5)
			{
				original[Stock](ctx);
				return;
			}
			const uint32_t stock = ctx->GetArg<uint32_t>(0);
			const uint32_t item = ctx->GetArg<uint32_t>(1);
			auto *rule = ctx->GetArg<uint64_t *>(4);
			original[Stock](ctx);

			constexpr uint32_t mainStock = kIsTailor ? joaat_hash("ST_TAILOR") : joaat_hash("ST_GENERAL");
			if (!g_tailorUnlocker || !s_active || (stock != kClothingStock && stock != mainStock) ||
				!item || !rule || !*static_cast<const uint32_t *>(ctx->m_ReturnValue) || rule[2] != 1)
				return;
			const uint32_t shop = ActiveShop();
			if (!shop) return;

			const uint32_t type = uint32_t(rule[0]), value = uint32_t(rule[1]);
			if (type == kInShop || type == joaat_hash("INV_REQ_TYPE_PLAYER_HAS_ITEM"))
			{
				if (!kIsTailor || stock != kClothingStock) return;
				if (type == kInShop && value == (shop == 17 ? kBlackwater : kSaintDenis)) return;
				if (type != kInShop && !IsShopOutfit(value)) return;
				if (!IsStoreStyle(item) && !IsRetailGarment(item)) return;
			}
			else
			{
				const StoreOutfit *outfit = FindStoreOutfit(item, shop);
				if (!s_pricing.s_price.address || !outfit) return;
				const uint32_t expectedHonor = outfit->minimumHonor == 120 ?
					joaat_hash("SHOP_HONOR_LOW") : joaat_hash("SHOP_HONOR_HIGH");
				constexpr uint32_t honorRule = joaat_hash("INV_REQ_TYPE_HONOR_LEVEL_UNLOCKED");
				constexpr uint32_t ownUnlockRule = joaat_hash("INV_REQ_TYPE_UNLOCK");
				if ((rule[0] != honorRule || rule[1] != expectedHonor) &&
					(rule[0] != ownUnlockRule || rule[1] != outfit->item))
					return;
				bool premium = false;
				if (!NeedsHonorPremium(*outfit, premium) || !premium) return;
			}

			rule[0] = kStoryMode;
			rule[1] = 0;
		}

		bool Restore(scrNativeHandler *liveTable)
		{
			s_active = false;
			if (liveTable && liveTable == s_table)
			{
				for (const auto &binding : bindings)
				{
					scrNativeHandler current = nullptr;
					if (!Satchel_Read(reinterpret_cast<uintptr_t>(binding.slot), current) ||
						(current == binding.replacement && !ShopScript::ExchangeSlot(binding.slot, current, binding.original)))
						return false;
				}
			}
			if (!s_pricing.Restore(liveTable && liveTable == s_table, RoundOutfitPrice)) return false;
			s_table = nullptr;
			bindings.clear();
			return true;
		}

		bool Install(uintptr_t program, scrNativeHandler *table, uint32_t count)
		{
			const GetNativeHandlerFn lookup = ResolveNativeHandlerLookup();
			if (!lookup) return false;
			s_pricing.s_round = lookup(0xF2DB717A73826179ull);
			s_isUnlocked = lookup(0xC4B660C7B6040E75ull);
			if (kIsTailor)
			{
				s_itemInfo = lookup(0xFE90ABBCBFDC13B2ull);
				s_itemCost = lookup(0x74F7928816E4E181ull);
				if (!s_itemInfo || !s_itemCost) return false;
			}

			vector<scrNativeHandler> entries(count);
			if (!Satchel_Read(reinterpret_cast<uintptr_t>(table), entries.data(), entries.size() * sizeof(entries[0])))
				return false;
			constexpr uint64_t hashes[CallCount] = {
				0xE0EA5C031AE5539Full, 0xCFB06801F5099B25ull, 0xD66114469978B55Bull,
				0xF04247092F193B75ull, 0x9A60570657A7B635ull, 0xB347C100DF0C9B7Full, 0xF32BEF578B3DBAE8ull,
				0xB86F7CC2DC67AC60ull
			};
			const scrNativeHandler handlers[CallCount] = {
				FillStockRequirement, Catalogue<StockItem>, Catalogue<MenuId>, Catalogue<MenuIndex>,
				Catalogue<MenuPage>, Catalogue<PageInfo>, Catalogue<PageItem>, FillItemUI
			};
			vector<Binding> pending;
			for (int j = 0; j < (kIsTailor ? CallCount : 1); ++j)
			{
				original[j] = lookup(hashes[j]);
				if (!original[j] && j == ItemUI) continue;
				if (!original[j]) return false;
				const auto start = pending.size();
				for (size_t i = 0; i < entries.size(); ++i)
					if (entries[i] == original[j]) pending.push_back({ table + i, original[j], handlers[j] });
				if (pending.size() == start && j != ItemUI) return false;
			}

			bindings.reserve(pending.size());
			s_table = table;
			for (const auto &binding : pending)
			{
				if (!ShopScript::ExchangeSlot(binding.slot, binding.original, binding.replacement))
				{
					Restore(table);
					return false;
				}
				bindings.push_back(binding);
			}
			s_pricing.Install(program, table, entries, RoundOutfitPrice, kIsTailor);
			s_active = true;
			return true;
		}

		static uint32_t GeneralStoreProgram()
		{
			const uint32_t shop = ActiveShop();
			bool sellsOutfits = false;
			for (const auto &outfit : kStoreOutfits)
			{
				if (outfit.shop != shop) continue;
				sellsOutfits = true;
				break;
			}
			if (!sellsOutfits) return kGeneralScript;

			uint32_t thread = 0;
			if (!RdG(1914319 + 16855 + 2, thread) || !thread || thread == UINT32_MAX)
				return kGeneralScript;
			const uint32_t script = SCRIPT::_0x724CB89D35B283D0(thread);
			return script && script != UINT32_MAX && script != kTailorScript && script != joaat_hash("shop_gunsmith") ?
				script : kGeneralScript;
		}

		void Tick()
		{
			if (!g_tailorUnlocker && !s_table)
			{
				s_incompatible = nullptr;
				return;
			}

			static DWORD last = 0;
			const DWORD now = GetTickCount();
			if (now - last < 100) return;
			last = now;

			const bool enabled = g_tailorUnlocker &&
				!NETWORK::NETWORK_IS_SESSION_ACTIVE() && !NETWORK::NETWORK_IS_GAME_IN_PROGRESS();
			if (enabled && !s_getProgram)
			{
				static const auto getProgram = StoryHorseRename::ResolveGetProgram();
				s_getProgram = getProgram;
				if (!s_getProgram) return;
			}

			scrNativeHandler *table = nullptr;
			uint32_t count = 0;
			uintptr_t program = 0;
			const uint32_t script = enabled && !kIsTailor ? GeneralStoreProgram() : s_programHash;
			if (script != s_programHash)
			{
				if (s_table)
				{
					if (!ShopScript::GetLiveTable(s_getProgram, s_programHash, table, count)) table = nullptr;
					if (!Restore(table)) return;
				}
				s_incompatible = nullptr;
				s_programHash = script;
			}
			if (!ShopScript::GetLiveTable(s_getProgram, s_programHash, table, count, &program)) table = nullptr;
			if (!enabled || s_incompatible != table) s_incompatible = nullptr;
			if (s_active && enabled && s_table == table) return;
			if (s_table && !Restore(table)) return;
			if (!enabled || !table || table == s_incompatible) return;

			if (!Install(program, table, count))
				s_incompatible = table;
		}

		void Shutdown()
		{
			if (!s_table) return;
			scrNativeHandler *table = nullptr;
			uint32_t count = 0;
			if (!ShopScript::GetLiveTable(s_getProgram, s_programHash, table, count)) table = nullptr;
			Restore(table);
		}
	};

	static void Tick()
	{
		OutfitShop<kTailorScript>::Instance().Tick();
		OutfitShop<kGeneralScript>::Instance().Tick();
	}

	static void Shutdown()
	{
		OutfitShop<kTailorScript>::Instance().Shutdown();
		OutfitShop<kGeneralScript>::Instance().Shutdown();
	}
}

namespace StableUnlocker
{
	using ShopScript::GetScrProgramFn;

	static constexpr uint32_t kAlternateScript = joaat_hash("shop_horse_shop");
	static constexpr uint32_t kScript = joaat_hash("shop_horse_shop_sp");
	static constexpr uint32_t kStockScript = joaat_hash("short_update");
	static constexpr uint32_t kStock = joaat_hash("ST_HORSE_SHOP");
	static constexpr bool gateNuevoSaddle = OutfitOptions::NuevoParaiso == OutfitOptions::YES;
	static constexpr uint32_t kHorse = joaat_hash("HORSE");
	static constexpr uint32_t kMissionComplete = joaat_hash("INV_REQ_TYPE_MISSION_COMPLETE");
	static constexpr uint32_t kMissionRunning = joaat_hash("INV_REQ_TYPE_MISSION_RUNNING");
	static constexpr uint32_t kStoryStage = joaat_hash("INV_REQ_TYPE_RCM_STAGE_COMPLETE");
	static constexpr uint32_t kInRegion = joaat_hash("INV_REQ_TYPE_IN_REGION");
	static constexpr uint32_t kStoryMode = joaat_hash("INV_REQ_TYPE_SP");
	static constexpr int32_t kBonusPrice = 45000;
	static constexpr uint32_t kBonusThoroughbred = joaat_hash("HORSE_BREED_THOROUGHBRED_REVERSEDAPPLEBLACK");
	static constexpr uint32_t kBonusArdennes = joaat_hash("HORSE_BREED_ARDENNES_IRONGREYROAN");

	struct StableScript
	{
		scrNativeHandler *table = nullptr;
		scrNativeHandler *incompatible = nullptr;
		ShopScript::PriceHook pricing;
		vector<scrNativeHandler *> stockSlots;
		vector<scrNativeHandler *> requirementSlots;
		vector<scrNativeHandler *> costSlots;
		bool active = false;
		bool unlocker = false;
	};

	static GetScrProgramFn s_getProgram = nullptr;
	static scrNativeHandler s_requirement = nullptr;
	static scrNativeHandler s_inventoryItem = nullptr;
	static scrNativeHandler s_group = nullptr;
	static scrNativeHandler s_itemInfo = nullptr;
	static scrNativeHandler s_cashCost = nullptr;
	static StableScript s_shop;
	static StableScript s_alternateShop;
	static StableScript s_stock;

	template<uint32_t Script>
	static StableScript &ScriptState()
	{
		if (Script == kStockScript) return s_stock;
		if (Script == kAlternateScript) return s_alternateShop;
		return s_shop;
	}

	struct ProgressionRule
	{
		uint32_t item;
		uint32_t type;
		uint32_t target;
	};
	struct StockRule
	{
		uint32_t item;
		uint32_t region;
		uint32_t type;
		uint32_t target;
	};

	static constexpr StockRule kKnownStock[] = {
		{0x10CCB8F7, 0x0D912E67, kMissionComplete, 0xEF83412D},
		{0x1489173F, 0x5647E155, kMissionComplete, 0xEF83412D},
		{0x41719E1E, 0x2A8A710C, kStoryStage, 0xF2C1A174},
		{0x441BEFFA, 0x2A6CBBA2, kStoryStage, 0xF2C1A174},
		{0x647EDFA4, 0x507B5360, kStoryStage, 0x9BB2F488},
		{0x690D383F, 0x507B5360, kStoryStage, 0x9BB2F488},
		{0x724ABABB, 0x0D912E67, kMissionComplete, 0xEF83412D},
		{0x73B86237, 0x0D912E67, kMissionComplete, 0xEF83412D},
		{0x7757D820, 0x0D912E67, kMissionComplete, 0xEF83412D},
		{0x79D87BF4, 0x4663EEB9, kStoryStage, 0xFD19B500},
		{0x80A50B53, 0x5647E155, kMissionComplete, 0xEF83412D},
		{0x8C3D4706, 0x0D912E67, kMissionComplete, 0xEF83412D},
		{0x97F01E31, 0x2A8A710C, kStoryStage, 0xFD19B500},
		{0x9C2B743B, 0x2A6CBBA2, kStoryStage, 0xF2C1A174},
		{0x9EDEA759, 0x2A6CBBA2, kStoryStage, 0xF2C1A174},
		{0xAE92FB4B, 0x4663EEB9, kStoryStage, 0xFD19B500},
		{0xBD3AB0BC, 0x507B5360, kStoryStage, 0x9BB2F488},
		{0xCC776E67, 0x5647E155, kMissionComplete, 0xEF83412D},
	};

	static const StockRule *KnownStockRule(uint32_t item)
	{
		for (const auto &rule : kKnownStock)
			if (rule.item == item) return &rule;
		return nullptr;
	}

	static bool IsBonusHorse(uint32_t item)
	{
		return item == kBonusThoroughbred || item == kBonusArdennes;
	}

	static int BonusResaleCents(uint32_t item)
	{
		return g_stableUnlocker && IsBonusHorse(item) ? kBonusPrice : 0;
	}

	static uint32_t KnownStockRegion(uint32_t item)
	{
		if (IsBonusHorse(item)) return joaat_hash("REGION_HRT_VALENTINE");
		const auto *rule = KnownStockRule(item);
		return rule ? rule->region : 0;
	}

	static vector<ProgressionRule> s_allowedRules;
	static unordered_map<uint64_t, uint32_t> s_missionRecords;

	static uint32_t ActiveRegion()
	{
		uint32_t shop = 0;
		if (!RdG(1914319 + 16855 + 1, shop)) return 0;
		switch (shop)
		{
			case 13: return joaat_hash("REGION_GRT_BLACKWATER");
			case 35: return joaat_hash("REGION_SCM_HORSE_SHOP");
			case 44: return joaat_hash("REGION_BAY_SAINT_DENIS");
			case 63: return joaat_hash("REGION_BGV_STRAWBERRY");
			case 76: return joaat_hash("REGION_HRT_VALENTINE");
			case 84: return joaat_hash("REGION_ROA_VANHORNPOST");
			case 94: return joaat_hash("REGION_GAP_TUMBLEWEED");
			default: return 0;
		}
	}

	static bool Query(scrNativeHandler handler, uint64_t *args, uint32_t count)
	{
		uint64_t result = 0;
		scrNativeCallContext ctx = {};
		ctx.m_ReturnValue = &result;
		ctx.m_Args = args;
		ctx.m_ArgCount = count;
		handler(&ctx);
		return static_cast<uint32_t>(result) != 0;
	}

	static bool MissionRequirementMet(uint32_t type, uint32_t target, bool &met)
	{
		const bool storyStage = type == kStoryStage;
		const uint64_t key = (uint64_t(storyStage) << 32) | target;
		auto record = s_missionRecords.find(key);
		uint32_t mission = 0;
		if (record != s_missionRecords.end())
		{
			mission = record->second;
		}
		else
		{
			const int table = storyStage ? 1347702 : 1835011;
			const int stride = storyStage ? 49 : 74;
			const int nameOffset = storyStage ? 1 : 8;
			const int missionOffset = storyStage ? 15 : 1;
			uint32_t count = 0;
			if (!target || !RdG(table, count) || count == 0) return false;
			const uint32_t maxEntries = storyStage ? 200 : 81;
			const uint32_t limit = count < maxEntries ? count : maxEntries;
			for (uint32_t i = 0; i < limit; ++i)
			{
				const int entry = table + 1 + static_cast<int>(i) * stride;
				char name[32] = {};
				if (!Satchel_Read(reinterpret_cast<uintptr_t>(getGlobalPtr(entry + nameOffset)), name, sizeof(name)) ||
					!memchr(name, 0, sizeof(name)) || joaat_hash(name) != target)
					continue;
				if (!RdG(entry + missionOffset, mission) || mission == 0 || mission >= 771) return false;
				s_missionRecords.emplace(key, mission);
				break;
			}
			if (mission == 0) return false;
		}
		uint32_t state = 0;
		if (!RdG(12106 + 1 + static_cast<int>(mission) * 7 + 1, state)) return false;
		met = type == kMissionRunning ? (state == 3 || state == 4) : (state == 5 || state == 6);
		return true;
	}

	static bool IsHorse(uint32_t item)
	{
		uint64_t info[6] = {};
		uint64_t args[] = {item, reinterpret_cast<uintptr_t>(info)};
		return item && s_itemInfo && Query(s_itemInfo, args, _countof(args)) &&
			static_cast<uint32_t>(info[2]) == kHorse;
	}

	static bool HasCashPrice(uint32_t item)
	{
		ShopScript::AcquireCost cost = {};
		cost.capacity = ShopScript::kMaxCosts;
		cost.additionalCapacity = 10;
		uint64_t args[] = {item, ShopScript::kShopCost, reinterpret_cast<uintptr_t>(&cost)};
		if (!Query(s_cashCost, args, _countof(args))) return false;
		const auto *cash = ShopScript::FindCashEntry(cost);
		if (!cash) return false;
		const auto amount = static_cast<int32_t>(cash->amount);
		return amount > 0 && amount <= INT32_MAX / 2;
	}

	static bool ReadEarlyPurchase(uint32_t item, uint32_t region, bool &known)
	{
		known = false;
		if (!region || IsBonusHorse(item) || !IsHorse(item)) return false;

		uint64_t entry[3] = {};
		uint64_t entryArgs[] = {kStock, item, reinterpret_cast<uintptr_t>(entry)};
		if (!Query(s_inventoryItem, entryArgs, _countof(entryArgs)) || static_cast<uint32_t>(entry[0]) != item ||
			entry[2] > 32)
			return false;

		bool earlyOffer = false;
		for (uint32_t group = 0; group < entry[2]; ++group)
		{
			uint64_t details[2] = {};
			uint64_t groupArgs[] = {kStock, item, group, reinterpret_cast<uintptr_t>(details)};
			if (!Query(s_group, groupArgs, _countof(groupArgs)) || details[1] > 32) return false;
			bool here = true, eligible = true, waiting = false, recognized = true;
			for (uint32_t i = 0; i < details[1]; ++i)
			{
				uint64_t rule[4] = {};
				uint64_t args[] = {kStock, item, group, i, reinterpret_cast<uintptr_t>(rule)};
				if (!Query(s_requirement, args, _countof(args))) return false;
				const auto type = static_cast<uint32_t>(rule[0]);
				const auto target = static_cast<uint32_t>(rule[1]);
				if (type == kInRegion)
				{
					here = here && ((region == target) == (rule[2] > 0));
				}
				else if (rule[2] != 1)
				{
					recognized = false;
				}
				else if (type == kMissionComplete || type == kStoryStage || type == kMissionRunning)
				{
					bool met = false;
					if (!MissionRequirementMet(type, target, met)) recognized = false;
					else if (!met && type == kMissionRunning) eligible = false;
					else if (!met) waiting = true;
				}
				else if (type != kStoryMode)
				{
					recognized = false;
				}
			}
			if (!here || !eligible) continue;
			if (!recognized) return false;
			if (!waiting)
			{
				known = true;
				return false;
			}
			earlyOffer = true;
		}
		known = true;
		return earlyOffer;
	}

	static bool IsDonorItem(uint32_t item)
	{
		for (const auto &donor : kDonors)
			if (item == donor.breed || item == donor.model || item == donor.item) return true;
		return false;
	}

	static bool IsEarlyPurchase(uint32_t item, uint32_t region)
	{
		if (!item || !region || IsDonorItem(item)) return false;
		const auto *stock = KnownStockRule(item);
		if (stock && stock->region == region)
		{
			bool met = false;
			if (MissionRequirementMet(stock->type, stock->target, met)) return !met;
		}
		if (!stock && std::none_of(s_allowedRules.begin(), s_allowedRules.end(),
			[=](const ProgressionRule &rule) { return rule.item == item; })) return false;
		bool known = false;
		const bool early = ReadEarlyPurchase(item, region, known);
		if (known || !region || IsBonusHorse(item)) return early;

		for (const auto &rule : s_allowedRules)
		{
			if (rule.item != item) continue;
			bool met = false;
			if (!MissionRequirementMet(rule.type, rule.target, met) || met) continue;
			bool running = false;
			if (rule.type == kMissionComplete && rule.target == 0x38E0C39B &&
				MissionRequirementMet(kMissionRunning, rule.target, running) && running) continue;
			return true;
		}
		return false;
	}

	static uint32_t PurchaseRegion(uint32_t item)
	{
		const auto region = ActiveRegion();
		return region ? region : KnownStockRegion(item);
	}

	template<uint32_t Script>
	static void RoundHorsePrice(scrNativeCallContext *ctx)
	{
		auto &script = ScriptState<Script>();
		uint32_t item = 0;
		if (!script.pricing.Round(ctx, item) || !script.active || !g_stableUnlocker ||
			!script.pricing.s_price.address) return;
		const uint32_t region = PurchaseRegion(item);
		auto *price = static_cast<int32_t *>(ctx->m_ReturnValue);
		if (IsBonusHorse(item) && region == joaat_hash("REGION_HRT_VALENTINE"))
			*price = kBonusPrice;
		else if (*price > 0 && *price <= INT32_MAX / 2 && region && IsEarlyPurchase(item, region))
			*price *= 2;
	}

	template<uint32_t Script>
	static void FillCashCost(scrNativeCallContext *ctx)
	{
		const bool hasArgs = ctx->m_ArgCount == 3 && ctx->m_Args;
		const uint32_t item = hasArgs ? ctx->GetArg<uint32_t>(0) : 0;
		const uint32_t costType = hasArgs ? ctx->GetArg<uint32_t>(1) : 0;
		auto *cost = hasArgs ? ctx->GetArg<ShopScript::AcquireCost *>(2) : nullptr;
		s_cashCost(ctx);
		const auto &script = ScriptState<Script>();
		if (!script.active || !g_stableUnlocker || script.pricing.s_price.address ||
			costType != ShopScript::kShopCost || !cost || !ctx->m_ReturnValue ||
			!*static_cast<const uint32_t *>(ctx->m_ReturnValue))
			return;
		auto *cash = ShopScript::FindCashEntry(*cost);
		if (!cash) return;
		const auto amount = static_cast<int32_t>(cash->amount);
		const uint32_t region = PurchaseRegion(item);
		if (amount > 0 && amount <= INT32_MAX / 2 && region && IsEarlyPurchase(item, region))
			cash->amount = (cash->amount & 0xFFFFFFFF00000000ull) | static_cast<uint32_t>(amount * 2);
	}

	template<uint32_t Script>
	static void StockItem(scrNativeCallContext *ctx)
	{
		if (gateNuevoSaddle && ScriptState<Script>().active && ctx->m_ArgCount == 3 &&
			ctx->m_Args && ctx->m_ReturnValue && ctx->GetArg<uint32_t>(0) == kStock &&
			ctx->GetArg<uint32_t>(1) == OutfitOptions::NuevoParaisoSaddle && !OutfitOptions::HasVanity())
		{
			*static_cast<uint32_t *>(ctx->m_ReturnValue) = FALSE;
			return;
		}
		s_inventoryItem(ctx);
	}

	static bool IsBonusEditionRule(uint32_t item, uint32_t type)
	{
		if (item == kBonusArdennes) return type == joaat_hash("INV_REQ_GAME_EDITION_PREORDER");
		return item == kBonusThoroughbred &&
			(type == joaat_hash("INV_REQ_GAME_EDITION_SPECIAL") || type == joaat_hash("INV_REQ_GAME_EDITION_ULTIMATE"));
	}

	template<uint32_t Script>
	static void FillRequirement(scrNativeCallContext *ctx)
	{
		const bool hasArgs = ctx->m_ArgCount == 5 && ctx->m_Args;
		const uint32_t stock = hasArgs ? ctx->GetArg<uint32_t>(0) : 0;
		const uint32_t item = hasArgs ? ctx->GetArg<uint32_t>(1) : 0;
		auto *rule = hasArgs ? ctx->GetArg<uint64_t *>(4) : nullptr;
		s_requirement(ctx);
		const auto &script = ScriptState<Script>();
		if (!script.active) return;
		const bool returned = ctx->m_ReturnValue && *static_cast<const uint32_t *>(ctx->m_ReturnValue);
		if (!returned || !rule || !item || static_cast<int32_t>(rule[2]) != 1) return;

		const auto type = static_cast<uint32_t>(rule[0]);
		const auto target = static_cast<uint32_t>(rule[1]);
		if (gateNuevoSaddle && stock == kStock && item == OutfitOptions::NuevoParaisoSaddle &&
			target == 0x614094ED && (type == joaat_hash("INV_REQ_GAME_EDITION_ULTIMATE") ||
				type == joaat_hash("INV_REQ_GAME_EDITION_SPECIAL")))
		{
			rule[0] = OutfitOptions::HasVanity() ? kStoryMode : joaat_hash("INV_REQ_TYPE_PLAYER_HAS_ITEM");
			rule[1] = 0;
			return;
		}
		if (!g_stableUnlocker || IsDonorItem(item)) return;
		const auto *known = KnownStockRule(item);
		const bool editionRule = IsBonusEditionRule(item, type);
		const bool stockRule = known && known->type == type && known->target == target;
		if (stock != kStock && !editionRule && !stockRule) return;

		if (editionRule)
		{
			if (Script != kStockScript && !script.pricing.s_price.address) return;
		}
		else
		{
			if (type != kMissionComplete && type != kStoryStage) return;
			bool met = false;
			if (IsBonusHorse(item) || (!stockRule && (!IsHorse(item) || !HasCashPrice(item))) ||
				!MissionRequirementMet(type, target, met) || met)
				return;
			const auto tracked = std::find_if(s_allowedRules.begin(), s_allowedRules.end(),
				[=](const ProgressionRule &r) { return r.item == item && r.type == type && r.target == target; });
			if (tracked == s_allowedRules.end()) s_allowedRules.push_back({item, type, target});
		}
		rule[0] = kStoryMode;
		rule[1] = 0;
	}

	static bool RestoreSlots(const vector<scrNativeHandler *> &slots, scrNativeHandler hook, scrNativeHandler original)
	{
		for (auto *slot : slots)
		{
			scrNativeHandler current = nullptr;
			if (!Satchel_Read(reinterpret_cast<uintptr_t>(slot), current) ||
				(current == hook && !ShopScript::ExchangeSlot(slot, current, original)))
				return false;
		}
		return true;
	}

	template<uint32_t Script>
	static bool Restore(StableScript &script, scrNativeHandler *liveTable)
	{
		script.active = false;
		const bool live = liveTable && liveTable == script.table;
		if (live && (!RestoreSlots(script.stockSlots, StockItem<Script>, s_inventoryItem) ||
			!RestoreSlots(script.requirementSlots, FillRequirement<Script>, s_requirement) ||
			!RestoreSlots(script.costSlots, FillCashCost<Script>, s_cashCost)))
			return false;
		if (Script != kStockScript && !script.pricing.Restore(live, RoundHorsePrice<Script>)) return false;
		script.stockSlots.clear();
		script.requirementSlots.clear();
		script.costSlots.clear();
		script.table = nullptr;
		return true;
	}

	template<uint32_t Script>
	static bool Install(StableScript &script, uintptr_t program, scrNativeHandler *table, uint32_t count)
	{
		const auto lookup = ResolveNativeHandlerLookup();
		if (!lookup) return false;
		s_requirement = lookup(0xE0EA5C031AE5539Full);
		s_inventoryItem = lookup(0xCFB06801F5099B25ull);
		s_group = lookup(0x76C752D788A76813ull);
		s_itemInfo = lookup(0xFE90ABBCBFDC13B2ull);
		s_cashCost = lookup(0x74F7928816E4E181ull);
		if (!s_requirement || (g_stableUnlocker && (!s_inventoryItem || !s_group || !s_itemInfo || !s_cashCost)))
			return false;

		vector<scrNativeHandler> entries(count);
		if (!Satchel_Read(reinterpret_cast<uintptr_t>(table), entries.data(), entries.size() * sizeof(entries[0])))
			return false;
		script.requirementSlots.reserve(count);
		script.costSlots.reserve(count);
		script.table = table;
		script.unlocker = g_stableUnlocker;
		const bool priceHooks = script.unlocker && Script != kStockScript;
		if (priceHooks)
		{
			script.pricing.s_round = lookup(0xF2DB717A73826179ull);
			script.pricing.Install(program, table, entries, RoundHorsePrice<Script>, false);
		}
		const bool useCashHook = priceHooks && !script.pricing.s_price.address;
		for (size_t i = 0; i < entries.size(); ++i)
		{
			if (gateNuevoSaddle && s_inventoryItem && entries[i] == s_inventoryItem)
			{
				if (!ShopScript::ExchangeSlot(&table[i], s_inventoryItem, StockItem<Script>))
				{
					Restore<Script>(script, table);
					return false;
				}
				script.stockSlots.push_back(&table[i]);
			}
			else if (entries[i] == s_requirement)
			{
				if (!ShopScript::ExchangeSlot(&table[i], s_requirement, FillRequirement<Script>))
				{
					Restore<Script>(script, table);
					return false;
				}
				script.requirementSlots.push_back(&table[i]);
			}
			else if (useCashHook && entries[i] == s_cashCost)
			{
				if (!ShopScript::ExchangeSlot(&table[i], s_cashCost, FillCashCost<Script>))
				{
					Restore<Script>(script, table);
					return false;
				}
				script.costSlots.push_back(&table[i]);
			}
		}
		if (script.requirementSlots.empty() || (useCashHook && script.costSlots.empty()))
		{
			Restore<Script>(script, table);
			return false;
		}
		script.active = true;
		return true;
	}

	template<uint32_t Script>
	static void UpdateScript(bool enabled)
	{
		auto &script = ScriptState<Script>();
		scrNativeHandler *table = nullptr;
		uint32_t count = 0;
		uintptr_t program = 0;
		if (!ShopScript::GetLiveTable(s_getProgram, Script, table, count, &program)) table = nullptr;
		if (!enabled || script.incompatible != table) script.incompatible = nullptr;
		if (script.active && enabled && script.table == table && script.unlocker == g_stableUnlocker) return;
		if (script.table && !Restore<Script>(script, table)) return;
		if (!enabled || !table || table == script.incompatible) return;
		if (!Install<Script>(script, program, table, count))
			script.incompatible = table;
	}

	static void Tick()
	{
		const bool needed = g_stableUnlocker || gateNuevoSaddle;
		if (!needed && !s_shop.table && !s_alternateShop.table && !s_stock.table)
		{
			s_shop.incompatible = nullptr;
			s_alternateShop.incompatible = nullptr;
			s_stock.incompatible = nullptr;
			return;
		}
		static DWORD last = 0;
		const DWORD now = GetTickCount();
		if (now - last < 100) return;
		last = now;
		const bool enabled = needed &&
			!NETWORK::NETWORK_IS_SESSION_ACTIVE() && !NETWORK::NETWORK_IS_GAME_IN_PROGRESS();
		if (enabled && !s_getProgram)
		{
			static const auto getProgram = StoryHorseRename::ResolveGetProgram();
			s_getProgram = getProgram;
			if (!s_getProgram) return;
		}
		UpdateScript<kStockScript>(enabled);
		UpdateScript<kScript>(enabled);
		UpdateScript<kAlternateScript>(enabled);
		if (!enabled)
		{
			s_missionRecords.clear();
			s_allowedRules.clear();
		}
	}

	static void Shutdown()
	{
		if (s_stock.table) UpdateScript<kStockScript>(false);
		if (s_shop.table) UpdateScript<kScript>(false);
		if (s_alternateShop.table) UpdateScript<kAlternateScript>(false);
		s_missionRecords.clear();
		s_allowedRules.clear();
	}
}

namespace WorldMarkers
{
	struct HorseSite
	{
		const char *label, *fallback;
		uint32_t model;
		int x, y;
	};

	static constexpr HorseSite horses[] = {
		{ "BREED_ANDALUSIAN_PERLINO", "Perlino Andalusian", joaat_hash("A_C_HORSE_ANDALUSIAN_PERLINO"), 2680, 1930 },
		{ "BREED_ARABIAN_REDCHESTNUT_PC", "Red Chestnut Arabian", joaat_hash("A_C_HORSE_ARABIAN_REDCHESTNUT_PC"), -2829, -422 },
		{ "BREED_ARABIAN_WARPEDBRINDLE_PC", "Warped Brindle Arabian", joaat_hash("A_C_HORSE_ARABIAN_WARPEDBRINDLE_PC"), 288, 2293 },
		{ "BREED_ARABIAN_WHITE", "White Arabian", joaat_hash("A_C_HORSE_ARABIAN_WHITE"), -1940, 1743 },
		{ "BREED_MUSTANG_TIGERSTRIPEDBAY", "Tiger Striped Bay Mustang", joaat_hash("A_C_HORSE_MUSTANG_TIGERSTRIPEDBAY"), -3914, -3664 }
	};

	static constexpr int legendarySprite = 0x0DE7D05B;
	static constexpr int clueSprite = 0x28437426;

	struct Clue { float x, y, z; };

	struct Hunt
	{
		const char *label, *title, *fallback;
		uint32_t model, outfit;
		int start;
		const char *script;
		Hash firstObject, scenario;
		Clue center;
	};

	static constexpr Hunt hunts[] = {
		{ "AT_BEAR_LEGENDARY", "CMPNDM_LEGENDARY_BEAR", "Legendary Bharati Grizzly Bear", joaat_hash("A_C_BEAR_01"), joaat_hash("BEAR_LEGENDARY"), 0, "hunting_zone_bear_legendary", joaat_hash("BROKENSTICKS_AA"), 0x33365F9Eu, { 1527.3517f, 1677.0431f, 139.962f } },
		{ "AT_BEAVER_LEGENDARY", "CMPNDM_LEGENDARY_BEAVER", "Legendary Beaver", joaat_hash("A_C_BEAVER_01"), joaat_hash("META_OUTFIT_ANIMAL_ALBINO_BEAVER"), 1, "hunting_zone_beaver", joaat_hash("BROKENSTICKS_AA"), 0x110FB227u, { 2430.609f, 515.41394f, 73.861374f } },
		{ "AT_RAM_LEGENDARY", "CMPNDM_LEGENDARY_RAM", "Legendary Bighorn Ram", joaat_hash("A_C_BIGHORNRAM_01"), joaat_hash("META_OUTFIT_ANIMAL_ALBINO_BIGHORNRAM"), 0, "hunting_zone_big_horn_ram", joaat_hash("P_BIGHORNRAMSCAT_01X"), 0xD74C1E0Au, { -1004.7229f, 837.5749f, 118.753265f } },
		{ "AT_BUFFALO_LEGENDARY", "CMPNDM_LEGENDARY_WHITEBUFFALO", "Legendary White Bison", joaat_hash("A_C_BUFFALO_01"), joaat_hash("DISCOVERABLES_WHITE_BUFFALO"), 0, "hunting_zone_bison", joaat_hash("P_BISONTUFTSFUR01X"), 0xEEB8BB74u, { -1791.3763f, 1706.635f, 238.01125f } },
		{ "AT_BOAR_LEGENDARY", "CMPNDM_LEGENDARY_BOAR", "Legendary Boar", joaat_hash("A_C_BOAR_01"), joaat_hash("META_OUTFIT_ANIMAL_ALBINO_BOAR"), 0, "hunting_zone_boar", joaat_hash("P_BOARSCAT01X"), 0xEC552CE8u, { 2401.472f, -255.47527f, 40.931503f } },
		{ "AT_BUCK_LEGENDARY", "CMPNDM_LEGENDARY_BUCK", "Legendary Buck", joaat_hash("A_C_BUCK_01"), joaat_hash("META_OUTFIT_ANIMAL_ALBINO_BUCK"), 2, "hunting_zone_buck", joaat_hash("P_BUCKTUFTS01X"), 0x3F13FE4Du, { -2564.2363f, 37.49322f, 167.42665f } },
		{ "AT_BUFFALO_TATANKA", "CMPNDM_LEGENDARY_TBUFFALO", "Legendary Tatanka Bison", joaat_hash("A_C_BUFFALO_TATANKA_01"), 0, 1, "hunting_zone_buffalo_tatanka", joaat_hash("P_BISONSCAT01X"), 0xFAEF7596u, { -1950.7169f, -2696.6626f, 66.23487f } },
		{ "AT_GATOR_BULL", "CMPNDM_LEGENDARY_ALLIGATOR", "Legendary Bullgator", joaat_hash("A_C_ALLIGATOR_02"), 0, 0, "hunting_zone_bullgator", joaat_hash("BROKENSTICKS_AB"), 0x5F842B50u, { 2152.3945f, -796.77936f, 40.541782f } },
		{ "AT_COUGAR_LEGENDARY", "CMPNDM_LEGENDARY_COUGAR", "Legendary Cougar", joaat_hash("A_C_COUGAR_01"), joaat_hash("COUGAR_LEGENDARY"), 2, "hunting_zone_cougar", joaat_hash("P_COUGARSCAT01X"), 0x733C0E17u, { -5923.7285f, -2994.9214f, -5.584616f } },
		{ "AT_COYOTE_LEGENDARY", "CMPNDM_LEGENDARY_COYOTE", "Legendary Coyote", joaat_hash("A_C_COYOTE_01"), joaat_hash("COYOTE_LEGENDARY"), 3, "hunting_zone_coyote", joaat_hash("P_COYOTESCAT01X"), 0xBBA14047u, { 813.35205f, -482.54025f, 82.588455f } },
		{ "AT_ELK_LEGENDARY", "CMPNDM_LEGENDARY_ELK", "Legendary Elk", joaat_hash("A_C_ELK_01"), joaat_hash("META_OUTFIT_ANIMAL_ALBINO_ELK"), 0, "hunting_zone_elk", joaat_hash("P_ELKSCAT01X"), 0x672C1AD6u, { 743.28644f, 1682.3197f, 222.12613f } },
		{ "AT_FOX_LEGENDARY", "CMPNDM_LEGENDARY_FOX", "Legendary Fox", joaat_hash("A_C_FOX_01"), joaat_hash("META_OUTFIT_ANIMAL_ALBINO_FOX"), 2, "hunting_zone_fox", joaat_hash("P_FOXSCAT01X"), 0x9149E833u, { 1317.1707f, -1001.0898f, 68.89341f } },
		{ "AT_MOOSE_LEGENDARY", "CMPNDM_LEGENDARY_MOOSE", "Legendary Moose", joaat_hash("A_C_MOOSE_01"), joaat_hash("META_OUTFIT_ANIMAL_ALBINO_MOOSE"), 1, "hunting_zone_moose", joaat_hash("EAG_EYE_TRCK_MOOSE_AA"), 0x48213AA8u, { 2757.778f, 2245.8699f, 156.7025f } },
		{ "AT_PANTHER_LEGENDARY", "CMPNDM_LEGENDARY_PANTHER", "Legendary Giaguaro Panther", joaat_hash("A_C_PANTHER_01"), joaat_hash("PANTHER_LEGENDARY"), 2, "hunting_zone_panther_legendary", joaat_hash("P_PANTHESCAT01X"), 0x86A4D9C6u, { 1686.575f, -1973.8682f, 45.093746f } },
		{ "AT_PRONGHORN_LEGENDARY", "CMPNDM_LEGENDARY_PRONGHORN", "Legendary Pronghorn", joaat_hash("A_C_PRONGHORN_01"), joaat_hash("META_OUTFIT_ANIMAL_ALBINO_PRONGHORN"), 0, "hunting_zone_pronghorn", joaat_hash("P_PRONGHORNTUFTSFUR01X"), 0xDCEDBA0Du, { -3855.711f, -3600.1743f, 46.326954f } },
		{ "AT_WOLF_LEGENDARY", "CMPNDM_LEGENDARY_WOLF", "Legendary Wolf", joaat_hash("A_C_WOLF"), joaat_hash("META_OUTFIT_ANIMAL_LEGENDARY_WOLF"), 2, "hunting_zone_wolf", joaat_hash("P_WOLFSCAT01X"), 0xB231054Bu, { 201.04892f, 1875.0583f, 203.60744f } },
	};

	static constexpr Clue trails[][3][4] = {
		{
			{ { 1496.182f, 1691.789f, 139.896f } },
			{ { 1466.084f, 1719.992f, 146.583f } }
		},
		{
			{ { 2504.876f, 539.345f, 67.068f }, { 2434.036f, 599.167f, 66.884f }, { 2426.634f, 447.858f, 80.805f } },
			{ { 2427.003f, 526.239f, 73.172f }, { 2479.031f, 587.511f, 67.573f }, { 2423.946f, 499.920f, 77.553f } },
			{ { 2401.630f, 484.087f, 87.013f }, { 2510.779f, 560.117f, 69.708f }, { 2423.642f, 537.479f, 70.821f } }
		},
		{
			{ { -945.620f, 851.603f, 129.286f }, { -1084.208f, 835.419f, 116.153f }, { -1054.102f, 867.267f, 121.991f } },
			{ { -959.266f, 818.441f, 120.111f }, { -1025.412f, 850.984f, 117.683f }, { -1009.462f, 864.066f, 119.961f } },
			{ { -1002.504f, 798.879f, 117.501f }, { -996.907f, 884.131f, 124.106f }, { -1010.108f, 820.017f, 117.197f } }
		},
		{
			{ { -1784.117f, 1758.255f, 234.525f }, { -1795.752f, 1672.417f, 234.281f }, { -1814.928f, 1779.967f, 234.768f } },
			{ { -1782.719f, 1705.608f, 238.449f }, { -1803.550f, 1709.577f, 236.291f }, { -1773.520f, 1768.746f, 239.968f } },
			{ { -1820.111f, 1660.451f, 235.543f }, { -1776.996f, 1762.623f, 237.298f }, { -1743.529f, 1753.779f, 234.322f } }
		},
		{
			{ { 2435.007f, -231.337f, 40.775f }, { 2433.500f, -273.397f, 41.203f }, { 2373.288f, -290.537f, 40.522f } },
			{ { 2392.101f, -216.588f, 40.658f }, { 2405.278f, -303.848f, 41.370f }, { 2372.459f, -253.984f, 40.745f } },
			{ { 2362.197f, -227.164f, 40.491f }, { 2363.996f, -280.791f, 40.551f }, { 2416.042f, -257.274f, 41.876f } }
		},
		{
			{ { -2588.639f, 109.972f, 163.920f }, { -2636.783f, 67.090f, 161.489f }, { -2653.483f, 18.084f, 160.357f } },
			{ { -2560.919f, 88.831f, 172.306f }, { -2630.401f, 4.957f, 159.204f }, { -2612.791f, 34.446f, 161.828f } },
			{ { -2592.408f, 33.291f, 164.913f }, { -2580.027f, 0.224f, 162.049f }, { -2597.761f, 85.377f, 165.799f } }
		},
		{
			{ { -2017.036f, -2738.402f, 69.047f }, { -1873.564f, -2703.457f, 65.652f }, { -2005.143f, -2649.597f, 66.199f } },
			{ { -1990.382f, -2699.347f, 66.308f }, { -1910.401f, -2637.600f, 64.192f }, { -1972.138f, -2676.273f, 65.269f } },
			{ { -1954.561f, -2696.500f, 66.237f }, { -1956.372f, -2642.887f, 65.195f }, { -1969.956f, -2716.733f, 67.201f } }
		},
		{
			{ { 2114.940f, -726.495f, 40.565f }, { 2129.346f, -859.898f, 40.641f }, { 2228.658f, -820.907f, 40.634f } },
			{ { 2116.437f, -764.708f, 40.583f }, { 2160.590f, -850.282f, 40.540f }, { 2187.157f, -819.414f, 40.638f } },
			{ { 2122.984f, -796.656f, 40.687f }, { 2167.422f, -827.317f, 40.639f }, { 2150.882f, -809.578f, 40.520f } }
		},
		{
			{ { -5864.640f, -3044.665f, 1.488f }, { -5929.088f, -2913.887f, -9.259f }, { -5900.400f, -3070.092f, 2.917f }, { -5978.562f, -3055.332f, 1.198f } },
			{ { -5878.279f, -2993.169f, -1.380f }, { -5923.116f, -2955.673f, -6.553f }, { -5874.387f, -3020.011f, 0.047f }, { -5983.962f, -2993.239f, -2.536f } },
			{ { -5927.580f, -2993.242f, -5.325f }, { -5928.657f, -2996.074f, -5.528f }, { -5894.690f, -2973.816f, -1.836f }, { -5944.325f, -2964.139f, -5.583f } }
		},
		{
			{ { 801.100f, -532.305f, 83.842f }, { 748.208f, -465.059f, 78.014f }, { 789.540f, -418.950f, 80.750f }, { 884.940f, -494.225f, 84.851f } },
			{ { 762.240f, -474.345f, 80.682f }, { 753.547f, -431.908f, 79.468f }, { 741.303f, -461.668f, 77.277f }, { 814.492f, -445.070f, 82.161f } },
			{ { 808.729f, -460.920f, 83.545f }, { 822.611f, -422.494f, 81.073f }, { 787.809f, -489.387f, 81.066f }, { 779.813f, -444.001f, 80.688f } }
		},
		{
			{ { 750.888f, 1620.882f, 209.443f }, { 685.803f, 1660.674f, 204.474f }, { 732.700f, 1724.175f, 224.050f } },
			{ { 754.349f, 1644.338f, 214.330f }, { 714.128f, 1680.967f, 214.600f }, { 745.912f, 1681.867f, 222.813f } },
			{ { 728.815f, 1671.792f, 217.123f }, { 753.950f, 1699.531f, 228.809f }, { 712.725f, 1653.926f, 212.128f } }
		},
		{
			{ { 1265.750f, -1001.624f, 66.085f }, { 1334.535f, -1051.431f, 66.456f }, { 1345.735f, -960.056f, 52.212f } },
			{ { 1295.772f, -1028.154f, 79.204f }, { 1347.425f, -999.254f, 58.364f }, { 1323.649f, -932.965f, 53.886f } },
			{ { 1364.911f, -1010.959f, 55.618f }, { 1377.098f, -957.198f, 50.371f }, { 1297.409f, -962.699f, 64.242f } }
		},
		{
			{ { 2829.791f, 2216.657f, 156.692f }, { 2703.875f, 2282.570f, 158.608f }, { 2706.429f, 2187.776f, 157.739f } },
			{ { 2763.556f, 2268.943f, 157.373f }, { 2709.607f, 2206.442f, 156.364f }, { 2744.499f, 2205.549f, 156.539f } },
			{ { 2737.672f, 2169.843f, 156.081f }, { 2760.128f, 2198.124f, 155.971f }, { 2718.780f, 2279.259f, 156.853f } }
		},
		{
			{ { 1669.679f, -1924.351f, 49.364f }, { 1725.326f, -2005.162f, 44.886f }, { 1735.008f, -1957.868f, 46.236f }, { 1662.093f, -2009.445f, 46.027f } },
			{ { 1648.609f, -1937.568f, 51.147f }, { 1695.925f, -2006.409f, 43.618f }, { 1716.024f, -1986.073f, 45.992f }, { 1667.511f, -1975.518f, 45.496f } },
			{ { 1648.067f, -1972.571f, 47.102f }, { 1655.629f, -1994.532f, 46.279f }, { 1691.658f, -1984.159f, 44.161f }, { 1679.622f, -1943.409f, 47.086f } }
		},
		{
			{ { -3791.538f, -3588.952f, 45.888f }, { -3931.341f, -3602.614f, 52.859f }, { -3863.263f, -3523.039f, 55.300f }, { -3861.089f, -3673.926f, 40.741f } },
			{ { -3846.066f, -3542.332f, 52.000f }, { -3886.203f, -3649.990f, 43.989f }, { -3809.473f, -3562.398f, 49.992f }, { -3785.587f, -3632.509f, 39.925f } },
			{ { -3889.806f, -3592.100f, 50.837f }, { -3859.016f, -3680.142f, 39.953f }, { -3836.116f, -3606.811f, 44.159f }, { -3799.886f, -3588.556f, 46.021f } }
		},
		{
			{ { 225.384f, 1919.657f, 204.467f }, { 137.192f, 1897.371f, 201.473f }, { 242.483f, 1830.810f, 199.637f } },
			{ { 235.378f, 1869.217f, 203.850f }, { 157.931f, 1864.147f, 200.574f }, { 193.867f, 1832.833f, 201.079f } },
			{ { 206.524f, 1831.741f, 201.080f }, { 182.085f, 1916.186f, 204.755f }, { 153.379f, 1873.394f, 200.401f } }
		},
	};
	static_assert(_countof(trails) == _countof(hunts), "Hunt trails");

	struct HuntVisit
	{
		int next = -1, waiting = -1, held = 0;
		unsigned tried = 0;
		uint32_t elapsed = 0, previous = 0;
		bool opened = false, launch = false;

		void CancelWait()
		{
			elapsed = 0;
			waiting = -1;
			launch = false;
		}
	};
	static HuntVisit huntVisits[_countof(hunts)] = {};

	static int ActiveClues(Vector3 (&positions)[10])
	{
		constexpr int volumes = 36581;
		uint32_t count = 0;
		if (!RdG(volumes, count) || count != _countof(positions)) return 0;
		int n = 0;
		for (int i = 0; i < int(_countof(positions)); ++i)
		{
			const int slot = volumes + 1 + 2 * i;
			uint32_t state = 0, volume = 0;
			if (!RdG(slot + 1, state) || state != 1 || !RdG(slot, volume) || !volume) continue;
			if (invoke<BOOL>(0x92A78D0BEDB332A3ull, volume))
				positions[n++] = invoke<Vector3>(0xF70F00013A62F866ull, volume);
		}
		return n;
	}

	static const Clue *NextClue(int index, const Vector3 &player, const Vector3 *positions, int n, int &tracking)
	{
		for (int stage = 2; n && stage > 0; --stage)
		{
			const Clue *best = nullptr;
			float distance = 0.0f;
			for (const auto &clue : trails[index][stage])
			{
				if (!clue.x && !clue.y) break;
				for (int i = 0; i < n; ++i)
				{
					const float x = positions[i].x - clue.x, y = positions[i].y - clue.y, z = positions[i].z - clue.z;
					if (!(x * x + y * y + z * z < 1.0f)) continue;
					const float dx = player.x - clue.x, dy = player.y - clue.y, dz = player.z - clue.z;
					const float d = dx * dx + dy * dy + dz * dz;
					if (!best || d < distance) { best = &clue; distance = d; }
					break;
				}
			}
			if (best)
			{
				tracking = index;
				return best;
			}
		}
		return nullptr;
	}

	enum TrophyId
	{
		GoldEarring, SilverEarring, GoldBracelet, SilverBracelet,
		CobaltWood, Abalone, Handcuffs, Quartz, Compass, LionPaw,
		CatEye, HawkTalon, SharkTooth, TurtleShell, CrowBeak, TrophyCount
	};

	struct TrophySite
	{
		const char *item, *title, *part, *material;
		float x, y;
	};

	static constexpr TrophySite trophies[] = {
		{"PROVISION_TALISMAN_BOAR_TUSK", "Boar Tusk Talisman", "PROVISION_EARRING_GOLD", "Gold Earring", -2936.589f, -138.6445f},
		{"PROVISION_TALISMAN_BUFFALO_HORN", "Bison Horn Talisman", "PROVISION_EARRING_SILVER", "Silver Earring", 2415.474f, -738.765f},
		{"PROVISION_TALISMAN_ALLIGATOR_TOOTH", "Alligator Tooth Talisman", "PROVISION_BRACELET_GOLD", "Gold Jointed Bracelet", 745.325f, 1819.233f},
		{"PROVISION_TALISMAN_BEAR_CLAW", "Bear Claw Talisman", "PROVISION_BRACELET_SILVER", "Silver Chain Bracelet", 1499.408f, -1836.724f},
		{"PROVISION_TALISMAN_BOAR_TUSK", "Boar Tusk Talisman", "PROVISION_RF_WOOD_COBALT", "Cobalt Petrified Wood", -1954, 1872},
		{"PROVISION_TALISMAN_BUFFALO_HORN", "Bison Horn Talisman", "PROVISION_RS_ABALONE_SHELL_FRAGMENT", "Abalone Shell Fragment", 1356, -1249},
		{"PROVISION_TALISMAN_ALLIGATOR_TOOTH", "Alligator Tooth Talisman", "PROVISION_CC_VINTAGE_HANDCUFFS", "Vintage Civil War Handcuffs", -343.562f, -369.267f},
		{"PROVISION_TALISMAN_BEAR_CLAW", "Bear Claw Talisman", "PROVISION_RC_QUARTZ_CHUNK", "Quartz Chunk", 122.776f, -185.498f},
		{"PROVISION_TALISMAN_RAVEN_CLAW", "Raven Claw Talisman", "PROVISION_OLD_BRASS_COMPASS", "Old Brass Compass", -2173.926f, -247.408f},
		{"PROVISION_TRINKET_LION_PAW", "Lion's Paw Trinket", "PROVISION_LIONS_PAW", "Lion's Paw", 1408.014f, 280.699f},
		{"PROVISION_TRINKET_CAT_EYE", "Cat Eye Trinket", nullptr, nullptr, 662, -1830},
		{"PROVISION_TRINKET_HAWK_TALON", "Hawk Talon Trinket", nullptr, nullptr, -1853, 2314},
		{"PROVISION_TRINKET_SHARK_TOOTH", "Shark Tooth Trinket", nullptr, nullptr, 3586, 1415},
		{"PROVISION_TRINKET_TURTLE_SHELL", "Turtle Shell Trinket", nullptr, nullptr, -5995, -3222},
		{"PROVISION_TRINKET_CROW_BEAK", "Crow Beak Trinket", nullptr, nullptr, -3309.31f, -2840.246f}
	};
	static_assert(_countof(trophies) == TrophyCount, "Trophy sites");

	using HorseRaceProgress::rivals;
	using HorseRaceProgress::riderAtPoint;
	static constexpr Hash raceOverlays[] = { 0x508D5857u, 0x7B482DD0u, 0xDD10F160u, 0x99B56AAAu };

	struct EncounterTarget
	{
		int point = -1;
		Ped ped = 0;
	};
	static EncounterTarget activeRace;
	static Ped activeEscort = 0;

	struct SiteVisit
	{
		uint32_t elapsed = 0, previous = 0;
		bool waiting = false, removed = false;

		void CancelWait()
		{
			elapsed = 0;
			waiting = false;
		}

		bool Hide(float distance2, uint32_t now, bool check)
		{
			if (removed) return true;
			if (!(distance2 <= RoadEncounters::visitRadius2)) CancelWait();
			else if (!check) waiting = false;
			else
			{
				if (waiting && now - previous <= 1500u) elapsed += now - previous;
				previous = now;
				waiting = true;
				removed = elapsed >= 5000u;
			}
			return removed;
		}
	};

	static SiteVisit horseVisits[_countof(horses)] = {};
	static ULONGLONG nextScan = 0;

	static bool ValidText(const string &s)
	{
		return !s.empty() && s != "NULL" && s != "STRING" && s != "~NULL~";
	}

	static string Label(const string &key, const string &fallback)
	{
		const bool hex = key.size() == 10 && key.compare(0, 2, "0x") == 0 &&
			key.find_first_not_of("0123456789abcdefABCDEF", 2) == string::npos;
		if (!hex)
		{
			const string text = LocalizedMenuTitle(key.c_str(), "");
			if (ValidText(text) && text != key) return text;
		}
		const uint32_t hash = hex ? static_cast<uint32_t>(strtoul(key.c_str(), nullptr, 16)) : Joaat(key.c_str());
		const string text = TrimText(invoke<const char *>(0xBD5DD5EAE2B6CE14ull, hash));
		return ValidText(text) && text != key ? text : fallback;
	}

	static string Literal(const string &key)
	{
		static const char *const phrases[][3] = {
			{ "Abandoned Mine", "Horse Spawn Point", "Horse Race" },
			{ u8"Mine abandonnée", u8"Point d'apparition des chevaux", u8"Course de chevaux" },
			{ u8"Verlassene Mine", u8"Pferde-Fundort", u8"Pferderennen" },
			{ u8"Miniera abbandonata", u8"Punto di comparsa dei cavalli", u8"Corsa di cavalli" },
			{ u8"Mina abandonada", u8"Punto de aparición de caballos", u8"Carrera de caballos" },
			{ u8"Mina abandonada", u8"Ponto de aparecimento de cavalos", u8"Corrida de cavalos" },
			{ u8"Opuszczona kopalnia", u8"Miejsce pojawiania się koni", u8"Wyścig konny" },
			{ u8"Заброшенная шахта", u8"Место появления лошадей", u8"Скачки" },
			{ u8"버려진 광산", u8"말 출현 지점", u8"경마" },
			{ u8"廢棄礦坑", u8"馬匹出現地點", u8"賽馬" },
			{ u8"廃坑", u8"馬の出現地点", u8"競馬" },
			{ u8"Mina abandonada", u8"Punto de aparición de caballos", u8"Carrera de caballos" },
			{ u8"废弃矿井", u8"马匹出现地点", u8"赛马" }
		};
		const unsigned lang = invoke<unsigned>(0xDB917DA5C6835FCCull);
		for (int j = 0; j < 3; ++j)
			if (key == phrases[0][j]) return phrases[lang < _countof(phrases) ? lang : 0][j];
		return key;
	}

	static constexpr float earringSites[][2] = {{1371, -873}, {-1816, 658}, {2254, -787}};
	static constexpr int hillHaven = 0;
	static constexpr int otherEarring = int(_countof(earringSites));

	struct PamphletSite
	{
		const char *label, *fallback;
		Hash chest;
		Clue point;
		Hash item = joaat_hash(label);
	};

	static constexpr PamphletSite pamphlets[] = {
		{ "DOCUMENT_PAMPHLET_DYNAMITE_ARROW", "Dynamite Arrow Pamphlet", joaat_hash("wilderness_chest_54"), { 448.369f, 2153.928f, 240.872f } },
		{ "DOCUMENT_PAMPHLET_HOMING_TOMAHAWK", "Homing Tomahawk Pamphlet", joaat_hash("wilderness_chest_60"), { 1249.9709f, 1154.597f, 150.249f } },
		{ "DOCUMENT_PAMPHLET_INCENDIARY_BUCKSHOT", "Incendiary Buckshot Pamphlet", joaat_hash("wilderness_chest_61"), { 2887.4819f, -252.161f, 41.911f } },
		{ "DOCUMENT_PAMPHLET_POISON_ARROW", "Poison Arrow Pamphlet", joaat_hash("wilderness_chest_55"), { 741.367f, 1820.153f, 236.139f } },
		{ "DOCUMENT_PAMPHLET_POISON_THROWING_KNIFE", "Poison Throwing Knife Pamphlet", joaat_hash("wilderness_chest_24"), { 2800.614f, -1014.401f, 43.758f } },
		{ "DOCUMENT_PAMPHLET_SLUG_EXPLOSIVE", "Explosive Slug Pamphlet", joaat_hash("wilderness_chest_66"), { -5086.71f, -2522.6909f, -12.228f } },
		{ "DOCUMENT_PAMPHLET_SPECIAL_HORSE_MEDICINE", "Special Horse Medicine Pamphlet", joaat_hash("wilderness_chest_04"), { 2464.7f, 283.704f, 70.008f } },
		{ "DOCUMENT_PAMPHLET_SPECIAL_HORSE_REVIVER", "Special Horse Reviver Pamphlet", joaat_hash("wilderness_chest_51"), { 1334.137f, -912.142f, 61.269f } },
		{ "DOCUMENT_PAMPHLET_SPECIAL_HORSE_STIMULANT", "Special Horse Stimulant Pamphlet", joaat_hash("wilderness_chest_33"), { -342.274f, -153.155f, 49.626f } },
		{ "DOCUMENT_PAMPHLET_SPECIAL_MEDICINE", "Special Health Cure Pamphlet", joaat_hash("wilderness_chest_49"), { 1261.485f, 1296.033f, 216.101f } },
		{ "DOCUMENT_PAMPHLET_SPECIAL_RESTORATIVE", "Special Bitters Pamphlet", joaat_hash("wilderness_chest_26"), { -2259.0181f, -624.219f, 162.016f } },
		{ "DOCUMENT_PAMPHLET_SPECIAL_SNAKE_OIL", "Special Snake Oil Pamphlet", joaat_hash("wilderness_chest_74"), { 1460.1949f, -477.877f, 73.383f } },
		{ "DOCUMENT_PAMPHLET_SPECIAL_TONIC", "Special Miracle Tonic Pamphlet", joaat_hash("wilderness_chest_53"), { -2264.2759f, 380.875f, 176.049f } },
		{ "DOCUMENT_PAMPHLET_VOLATILE_DYNAMITE", "Volatile Dynamite Pamphlet", joaat_hash("wilderness_chest_50"), { 1474.093f, 809.983f, 99.261f } },
		{ "DOCUMENT_PAMPHLET_VOLATILE_MOLOTOV", "Volatile Fire Bottle Pamphlet", joaat_hash("wilderness_chest_56"), { -257.081f, 106.407f, 61.312f } },
	};

	static constexpr Clue dreamcatchers[] = {
		{ -941.5482f, 1011.4495f, 198.416f },
		{ -490.2726f, 1355.5359f, 205.7345f },
		{ 299.3675f, 1795.3009f, 197.5344f },
		{ 1884.7041f, 1927.3337f, 249.5903f },
		{ 2549.5059f, 1624.2812f, 93.5729f },
		{ 2489.881f, 1375.1556f, 107.1609f },
		{ 2657.0615f, 1286.7151f, 117.8777f },
		{ 2577.3848f, 1161.8445f, 158.058f },
		{ 2342.9253f, 844.4003f, 82.3675f },
		{ 1698.3235f, 719.6797f, 125.0664f },
		{ 1986.1445f, -208.0823f, 51.4904f },
		{ 1263.5956f, 528.7397f, 88.8471f },
		{ 1626.3717f, -0.4718f, 87.7166f },
		{ 1562.5807f, -219.7309f, 84.4919f },
		{ 111.1142f, 639.3316f, 125.9073f },
		{ -20.3564f, 217.8298f, 109.194f },
		{ 714.7566f, 22.1708f, 154.0224f },
		{ -547.9435f, 557.9953f, 104.2689f },
		{ -540.1378f, 256.6357f, 44.7136f },
		{ -525.3924f, -277.1231f, 62.9066f },
	};

	static bool PcContent()
	{
		return invoke<BOOL>(0xC4B660C7B6040E75ull, joaat_hash("SP_GAME_CONTENT_PC_TIMED_EXCLUSIVE")) != 0;
	}

	namespace GangPins
	{
		struct Hideout { int region, gang; Clue point; Hash key; };
		static constexpr Hideout bases[] = {
			{9, 2, {1897.0f, -1864.0f, 43.0f}, joaat_hash("SHADY_BELLE")},
			{16, 0, {-2209.862f, 721.401f, 126.677f}, joaat_hash("HANGING_DOG_RANCH")},
			{36, 0, {-54.0f, 1233.0f, 170.0f}, joaat_hash("SIX_POINT_CABIN")},
			{79, 1, {2358.009f, 1385.962f, 95.184f}, joaat_hash("BEAVER_HOLLOW")},
			{125, 5, {-3959.88f, -2132.15f, -5.32f}, joaat_hash("TWIN_ROCKS")},
			{127, 5, {-1399.0f, -2316.64f, 54.39f}, joaat_hash("THIEVES_LANDING")},
			{118, 5, {-4218.855f, -3453.422f, 39.444f}, joaat_hash("FORT_MERCER")},
			{129, 5, {-5423.8f, -3668.253f, -17.529f}, joaat_hash("SOLOMONS_FOLLY")},
			{114, 5, {-6015.963f, -3221.075f, 5.477f}, joaat_hash("GAPTOOTH_BREACH")},
		};
		static void Add()
		{
			static const char *const titles[] = {"0x0353BAEA", "0xF41CC6F9", "0xE9D0547B",
				"0x1F88355B", "0x82CB60DD", "0x3D9A1AE6"};
			static const char *const names[] = {"O'Driscolls", "Murfree Brood", "Lemoyne Raiders",
				"Skinner Brothers", "Laramie Gang", "Del Lobos"};
			const string hideout = Label("0xE66E67CE", "Gang Hideout");
			for (int i = 0; i < int(_countof(bases)); ++i)
			{
				const auto &b = bases[i];
				MarkerEntry m;
				m.hideout = i;
				m.sprite = static_cast<int>(0xA73D2720u);
				m.x = b.point.x;
				m.y = b.point.y;
				m.z = b.point.z;
				m.name = hideout + " - " + Label(titles[b.gang], names[b.gang]);
				g_markers.push_back(m);
				if (b.region == 16)
				{
					m.laramie = true;
					m.name = hideout + " - " + Label(titles[4], names[4]);
					g_markers.push_back(m);
				}
			}
		}
	}

	namespace CollectionPins
	{
		using Find = MarkerEntry::Find;
		static constexpr Hash lockedCards = joaat_hash("CIG_CARDS_LOCKED");
		struct Card { Hash id, item; Clue point; Hash group; };
		static constexpr Card cards[] = {
			{0xD6931DD1u, 0x3C902D6Du, {-240.3196f, 819.2515f, 122.735f}, 0},
			{0x695AF668u, 0x62B8F9BEu, {-15.990334f, 1232.4862f, 173.3893f}, 0xDC55005Fu},
			{0x2378F558u, 0x54C45DD5u, {-423.9328f, 1733.049f, 216.595f}, 0},
			{0x75CC390Bu, 0xFF91B371u, {2557.743f, 768.0f, 78.261f}, 0},
			{0x295FD097u, 0xF04814DEu, {1289.4086f, -1295.7235f, 81.698f}, 0},
			{0xA33D8F7Cu, 0x1ADD6A08u, {1588.5717f, 2195.5583f, 323.858f}, 0},
			{0x14F3D0E5u, 0x0D66CF1Bu, {-3648.004f, -2632.5857f, -13.850948f}, 0},
			{0x91377FF2u, 0xBC71AD2Eu, {-724.1599f, -1254.8683f, 44.732f}, lockedCards},
			{0x9816ED56u, 0xA9028650u, {-5422.9966f, -2972.8877f, 12.277999f}, 0},
			{0x2D7D2AE9u, 0xFA56FC85u, {2497.087f, -421.6299f, 44.185f}, 0},
			{0xF4454B5Eu, 0xE8A75926u, {2701.9807f, -1060.2524f, 47.780746f}, 0},
			{0x2D893339u, 0x1FB24793u, {-2175.7422f, 715.5305f, 122.66003f}, 0},
			{0x2464D03Au, 0xC3E29916u, {1042.6864f, -1826.4219f, 47.580334f}, 0},
			{0x601CCED6u, 0x24B9DAC7u, {-1819.0607f, -371.55676f, 165.94708f}, lockedCards},
			{0x42607646u, 0x34007954u, {1464.4905f, 813.32635f, 100.37286f}, 0},
			{0xEBFC5CC3u, 0x023615C0u, {-804.1473f, -1497.7615f, 62.936203f}, 0},
			{0xE204F27Cu, 0x0F7DB04Fu, {2919.614f, 1379.0331f, 56.01168f}, 0},
			{0x0ADB94EFu, 0x5DCB4CE9u, {-972.6717f, -1266.055f, 52.136f}, 0},
			{0xBA7A375Du, 0x6D07EB62u, {2827.831f, 279.805f, 50.85f}, 0},
			{0x8B6162D7u, 0x3B5187F6u, {2838.6401f, -1249.7817f, 47.358112f}, 0},
			{0x23A4FFB4u, 0x48932279u, {2311.7612f, -330.62973f, 44.168583f}, 0},
			{0x339A6255u, 0xA4CEEFC4u, {-384.033f, 919.4535f, 117.95345f}, 0},
			{0xE927C226u, 0x23366C8Du, {1123.1641f, 489.29968f, 96.753555f}, 0},
			{0xB31801DCu, 0x16A85371u, {2607.845f, -1035.577f, 44.576f}, 0},
			{0xC2AB34BBu, 0x3177BE9Au, {1833.3877f, -1423.4885f, 43.59935f}, 0},
			{0xB595E3BEu, 0x8127DDF9u, {2764.8816f, -1393.2405f, 46.083f}, 0},
			{0x6A55F51Cu, 0x0515E5D7u, {-833.24646f, -1285.8499f, 53.745365f}, 0},
			{0x8D12AB19u, 0xD2BA0120u, {-3740.4695f, -2587.8223f, -14.205f}, 0},
			{0xC70ABC5Fu, 0xE8802CACu, {-321.97446f, -331.33582f, 101.453f}, 0},
			{0x6E6DCB9Du, 0x381E4BE7u, {-3551.8274f, -3009.5378f, 11.598259f}, lockedCards},
			{0xD7FF4616u, 0x97968AD6u, {2466.0925f, 276.8906f, 78.515f}, 0},
			{0x5DD159F3u, 0xAD68B67Au, {-331.8681f, -365.9198f, 87.85f}, 0},
			{0x9D8EBF92u, 0xFD27D5FFu, {-181.8507f, 632.6164f, 113.885f}, 0},
			{0x01F6BAE4u, 0x70252A1Bu, {1452.957f, 288.1868f, 103.55f}, 0},
			{0xDDA54C64u, 0x7C26421Du, {1302.1187f, -1212.3994f, 80.185f}, 0},
			{0x3FE059D4u, 0x2AE69F9Fu, {2847.1482f, 1373.5847f, 68.75571f}, 0},
			{0x123D9B9Au, 0x9BAB6FD3u, {777.168f, 842.64636f, 118.90887f}, 0},
			{0xE8FE3DEFu, 0x84E64249u, {2452.7122f, 2096.16f, 173.75177f}, 0},
			{0x55E87015u, 0x38EFAA5Du, {2472.7568f, 1998.7056f, 167.84277f}, 0},
			{0xD88A054Cu, 0x2B320EE2u, {2747.856f, 1321.1814f, 69.72014f}, 0},
			{0xA8F40117u, 0x6273FD65u, {499.17267f, 626.8838f, 111.483f}, 0},
			{0x00CADA37u, 0x4BFCD077u, {-830.2917f, -1348.689f, 43.413f}, 0},
			{0xAE4B8B08u, 0xE54C8314u, {-2224.341f, 739.2531f, 127.805f}, 0},
			{0x1B70C8A7u, 0x57A4E7C3u, {-1384.2484f, 1154.2568f, 224.82434f}, 0},
			{0x16C21D1Du, 0x08EA4A4Fu, {2950.05f, 569.9252f, 44.506f}, 0},
			{0xCD2E92B1u, 0x0AD60BB8u, {2734.3484f, -1222.1803f, 49.463f}, lockedCards},
			{0xE76318C8u, 0x180D2626u, {-254.17534f, 639.5365f, 117.74441f}, 0},
			{0x8F98F176u, 0x264BC2A3u, {573.1738f, 1689.496f, 187.438f}, 0},
			{0xBCD42949u, 0x30A4B1D8u, {2261.3071f, -762.9205f, 43.36f}, 0},
			{0x1476CF31u, 0x425F554Du, {2714.77f, 711.4367f, 78.485f}, 0},
			{0xC66D6659u, 0x9A51852Cu, {2731.027f, -1183.4358f, 52.96f}, 0},
			{0xB6D7FA0Fu, 0xB3E4B852u, {2372.8503f, -863.50336f, 43.021f}, 0},
			{0x4360E025u, 0x790CC2A3u, {2366.793f, -863.6158f, 41.581f}, 0},
			{0xD450C136u, 0x8B52672Eu, {1520.3367f, 436.2429f, 89.688896f}, 0},
			{0xB1DEFCA3u, 0xBFCB5023u, {2721.996f, 1308.964f, 73.77101f}, 0},
			{0x163F17DFu, 0xD210F4AEu, {-5621.5073f, -2941.5405f, 6.193289f}, 0},
			{0x2304B46Cu, 0xA467995Cu, {-1764.8513f, -435.84152f, 154.99414f}, lockedCards},
			{0xD81A9DCFu, 0x991E634Cu, {1824.801f, -1244.729f, 42.144f}, 0},
			{0x39487187u, 0x23CA7896u, {-2370.173f, 477.3042f, 131.94f}, 0},
			{0x67B70C11u, 0x127B55F8u, {-5530.5195f, -2950.1296f, 2.267496f}, 0},
			{0xEF16D3D9u, 0xA01720A9u, {1138.0168f, -981.5149f, 69.874f}, 0},
			{0xEE5881D8u, 0xB6684D4Bu, {2792.9404f, 526.32294f, 68.183f}, 0},
			{0x8B18F931u, 0xC4ADE9D6u, {-5512.8804f, -2882.4487f, -4.586625f}, 0},
			{0x05F75559u, 0x46946D9Du, {-2237.721f, 733.1034f, 135.32f}, 0},
			{0xA84F8BFDu, 0x54AE09D8u, {2533.382f, -1288.7423f, 49.006355f}, 0},
			{0xAC7120BFu, 0x692E32D8u, {2554.494f, -1313.121f, 49.015f}, 0x9676CE58u},
			{0xE9F7E62Du, 0x7F005E7Cu, {-379.41263f, 723.19464f, 116.298f}, 0},
			{0xBC6DCD51u, 0xFD48DB07u, {-2493.829f, -2429.82f, 60.053f}, 0},
			{0x34D200A7u, 0x12000475u, {-349.3431f, 701.2345f, 117.021f}, 0xBCC0F216u},
			{0xFB83AC57u, 0xF1FC5283u, {1260.6051f, -404.0308f, 97.042274f}, 0},
			{0x185F1AF9u, 0x05BA79FFu, {897.704f, 267.7689f, 116.086f}, 0},
			{0xECB925CCu, 0x16731B6Cu, {1293.065f, -1142.703f, 80.951f}, lockedCards},
			{0xC38B3C1Fu, 0xD7DDF9F7u, {-2368.58f, 474.1063f, 132.036f}, 0},
			{0x15D4B717u, 0xC9985D6Cu, {1465.4333f, -1722.4242f, 61.526f}, 0},
			{0x24965E9Cu, 0xB35630E8u, {2017.7262f, 603.5066f, 160.511f}, 0},
			{0x2777CBEAu, 0xA4ED9417u, {2264.641f, -1216.958f, 42.159f}, 0},
			{0x213F56A3u, 0x5D17846Cu, {2249.0874f, -786.92957f, 44.233444f}, 0},
			{0xABB1AD81u, 0x6B24A086u, {2092.136f, -610.6182f, 41.675f}, lockedCards},
			{0x0C23AC84u, 0x817ACD32u, {343.94406f, -664.83746f, 41.81849f}, 0},
			{0x0D8938EAu, 0x8E0FE65Cu, {2443.83f, 292.3813f, 70.086f}, 0},
			{0xD4C427FFu, 0x260E965Bu, {1882.1376f, -774.1274f, 42.552f}, 0},
			{0xE39BE9C7u, 0xFD2BCC61u, {2017.882f, 603.4677f, 160.513f}, 0},
			{0x0426EFDDu, 0x543FFA88u, {218.07047f, 984.11304f, 190.18138f}, 0},
			{0x03FE7448u, 0x22B1976Cu, {2971.585f, 495.1253f, 48.924f}, 0},
			{0xAD37E1A8u, 0x8B185569u, {3022.134f, 1353.473f, 42.765f}, 0},
			{0xC4B6C07Fu, 0x6035FFA5u, {3005.4167f, 481.0203f, 43.84535f}, 0},
			{0x89B67869u, 0x6E629BFEu, {1346.19f, -1336.252f, 77.584f}, 0},
			{0x780FFB0Fu, 0x32732420u, {-1766.7922f, -370.1341f, 163.13321f}, 0},
			{0x1BA629B8u, 0x40CEC0D7u, {1374.716f, 357.7572f, 87.527f}, 0},
			{0x8917C41Au, 0x16F86D2Bu, {2797.623f, -1160.57f, 47.972f}, 0},
			{0x4DA59814u, 0x254709C8u, {900.43274f, -1793.2081f, 42.88563f}, 0},
			{0x7D167E62u, 0xE27A8430u, {2680.114f, -1563.405f, 45.77f}, lockedCards},
			{0xAEC25773u, 0xF0AA208Fu, {2844.052f, -1429.415f, 45.465f}, 0},
			{0xCF5541BFu, 0x10C70350u, {-1095.973f, -578.56335f, 81.86386f}, 0},
			{0x8A07873Eu, 0x3F085FD2u, {756.44556f, -976.17596f, 48.708668f}, 0},
			{0x72EEAF81u, 0x4B63F889u, {2481.248f, -1102.3859f, 50.097f}, 0},
			{0x2B49E327u, 0xE17D39A4u, {2536.224f, 712.8621f, 77.564f}, 0},
			{0xF00BAC35u, 0xE7BC4622u, {-686.29175f, 1041.7072f, 134.979f}, 0},
			{0xE932D3BFu, 0xF5FBE2A1u, {1444.5529f, 371.65817f, 90.551f}, 0},
			{0xD75BE035u, 0x8C9F0FE5u, {2498.144f, -416.3022f, 41.604f}, 0},
			{0xD62F510Au, 0x0C328F0Eu, {2239.033f, -147.8545f, 46.736f}, 0},
			{0x075735B0u, 0x1A752B93u, {1180.233f, -102.4457f, 94.51f}, 0},
			{0x4D192CBCu, 0x3CB77017u, {2807.532f, -1064.2872f, 46.529034f}, 0},
			{0x137DC7D4u, 0xD3649D73u, {499.3431f, 626.9069f, 111.484f}, 0},
			{0x4936B502u, 0x53561D58u, {2883.431f, 1386.364f, 83.02f}, 0},
			{0x3054AA02u, 0xDB6E7699u, {-1019.73895f, 1692.807f, 244.10503f}, 0},
			{0xE6CB5587u, 0x0DFDDBB7u, {-686.1614f, 1041.8195f, 134.98f}, 0},
			{0x7EE3DAE9u, 0xF83BB033u, {2647.061f, -1246.657f, 52.227f}, lockedCards},
			{0x652DA67Au, 0x8C6733FAu, {1597.9406f, -1840.4847f, 58.676067f}, 0},
			{0xE7B3400Au, 0xE747E9BAu, {2735.601f, -1131.445f, 54.084465f}, 0},
			{0xB7C231CAu, 0xB489843Eu, {-2177.6892f, 723.1006f, 125.20104f}, 0},
			{0x1217512Du, 0xC3AD2285u, {-955.8195f, -1318.86f, 50.565f}, 0},
			{0xF15F6C18u, 0x2104DD33u, {2955.7773f, 1318.6669f, 44.55135f}, lockedCards},
			{0x6DAE597Eu, 0x30617BECu, {2895.3472f, 629.5229f, 57.159115f}, 0},
			{0x6B8B1054u, 0xFD9F1668u, {1885.8202f, -1342.062f, 42.56024f}, 0},
			{0x1C6755ECu, 0x58ADCC84u, {1910.805f, -1863.928f, 43.127f}, 0xA05EB4C2u},
			{0x26DDD421u, 0x69F86F19u, {-312.25717f, 797.13983f, 118.96422f}, 0},
			{0xD179C035u, 0x7CA17641u, {2630.573f, -1232.3499f, 54.23978f}, 0},
			{0xCF5B1BA7u, 0x4A6391C6u, {2520.282f, 2290.358f, 176.585f}, 0},
			{0xE249DB51u, 0x712FDF56u, {1777.888f, -467.9852f, 45.382f}, 0},
			{0x2D762C0Eu, 0xE5A274E9u, {1412.5834f, -1285.7472f, 77.764946f}, lockedCards},
			{0x252DA872u, 0x70448A2Fu, {2549.3857f, -1574.2196f, 45.89f}, 0},
			{0xF33130E3u, 0x7BEDA181u, {-626.60223f, -74.00646f, 83.30023f}, 0},
			{0x1ADC6693u, 0x8CC74334u, {1317.489f, -2278.623f, 50.338f}, 0},
			{0xF95AF899u, 0x9E9CE6DFu, {1310.466f, -1354.747f, 77.753f}, 0},
			{0x5A4B1A17u, 0x4B313FFDu, {-1299.4391f, 408.62317f, 95.99778f}, 0},
			{0xB397B4C8u, 0x5380509Bu, {-821.4546f, 354.60712f, 98.57238f}, 0},
			{0x5BB1A6FFu, 0x66A5F6E6u, {1705.5293f, 1509.2961f, 147.299f}, 0},
			{0xBBD27EDCu, 0xF0C90B2Eu, {-3688.677f, -2562.954f, -14.558f}, 0},
			{0x9C8825B5u, 0xB9E92532u, {-864.9987f, 333.1751f, 99.744f}, 0},
			{0x34A7C628u, 0xC828C1B1u, {1210.3336f, -1282.2515f, 76.466f}, 0},
			{0xC0BB9C86u, 0xA6917E7Fu, {1317.557f, -2278.823f, 50.338f}, 0},
			{0x99B8AA55u, 0x44872B4Eu, {1052.489f, -1119.746f, 67.831f}, 0},
			{0xB92C07EAu, 0x122FC698u, {2144.283f, -630.5722f, 42.566f}, 0},
			{0x3A8BD13Du, 0x1FF66225u, {1704.7958f, -381.77344f, 49.74525f}, 0},
			{0xF051CD84u, 0x7E271E8Du, {-406.2699f, 663.417f, 115.022f}, 0},
			{0x4AAD1073u, 0x8B70B920u, {1415.123f, -1399.677f, 81.949f}, 0},
			{0x9E654F25u, 0x59B355A6u, {2274.719f, -1522.219f, 43.352f}, 0},
			{0x92FCDA4Bu, 0x6745F0CBu, {2367.846f, -1468.147f, 45.9f}, lockedCards},
			{0x42DD99FBu, 0xC0F2241Eu, {2634.167f, -926.4946f, 42.468f}, 0},
			{0x14E18915u, 0x8F4840CBu, {594.8486f, 706.4322f, 117.70962f}, 0},
			{0x32EA8311u, 0x907EB97Au, {1393.947f, -840.518f, 68.165f}, 0},
			{0x889E2180u, 0xDF3D56DEu, {1622.3319f, -362.6046f, 76.4f}, 0},
			{0xCDDF08E7u, 0xEC76F151u, {2090.394f, -1820.205f, 42.975f}, 0},
		};
		struct Alternate { Hash id; Clue point; bool guarma; };
		static constexpr Alternate alternatives[] = {
			{0x2D7D2AE9u, {315.2106f, 1491.739f, 181.095f}, false},
			{0xD450C136u, {1298.2885f, -6931.2275f, 54.608105f}, true},
			{0xD4C427FFu, {1474.2675f, -7162.4556f, 75.82223f}, true},
			{0x8917C41Au, {1317.618f, -6878.364f, 54.854f}, true},
			{0x5BB1A6FFu, {322.8903f, 1510.942f, 183.288f}, false},
			{0x34A7C628u, {1500.3998f, -7148.927f, 72.46616f}, true},
			{0xF051CD84u, {365.4175f, 1477.3065f, 184.54236f}, false},
		};
		struct Site { Hash id; Clue point; };
		static constexpr Site bones[] = {
			{0x460F2E84u, {365.95737f, -15.489285f, 99.159325f}},
			{0x32F18849u, {915.6336f, -240.87979f, 86.42093f}},
			{0x69ABF5BDu, {862.157f, -435.27606f, 81.837654f}},
			{0xCADCB81Du, {285.0005f, -436.2345f, 91.644394f}},
			{0xBC5D1B1Eu, {-2392.8506f, 325.83276f, 200.43872f}},
			{0xCFB441CCu, {-572.901f, 958.15f, 86.249f}},
			{0x04FBAC5Au, {-965.386f, 122.481f, 69.053f}},
			{0x858B2D83u, {1636.0956f, 806.74963f, 142.04263f}},
			{0x734D8908u, {-4436.045f, -2216.539f, 38.71673f}},
			{0xAA78F75Eu, {-4212.1694f, -2885.4182f, 9.825535f}},
			{0x1D515DF1u, {-3045.677f, -2286.4397f, 46.018578f}},
			{0xBFB8A2B5u, {-2693.5776f, -3191.6792f, -9.232497f}},
			{0xAEEA0118u, {-143.638f, 1159.298f, 159.662f}},
			{0xE4676C12u, {730.7349f, 2023.8434f, 258.62292f}},
			{0xD335C9AFu, {148.952f, 1585.2565f, 170.44453f}},
			{0x8A5737FBu, {1593.0f, 2038.0f, 322.683f}},
			{0x768C9066u, {1351.3945f, 1450.2719f, 231.87695f}},
			{0xAD5BFE04u, {2070.6006f, 1707.8423f, 163.06178f}},
			{0x9C165B79u, {442.634f, 1617.397f, 206.314f}},
			{0x35C30EC8u, {2788.887f, 1842.501f, 150.9961f}},
			{0x7E547CE6u, {2343.718f, 1101.5607f, 100.25445f}},
			{0x6C07D84Du, {2803.406f, 729.27783f, 74.33608f}},
			{0x2F84DF44u, {-609.0836f, 853.6255f, 110.82547f}},
			{0x1BF43823u, {-2314.1902f, -15.207871f, 254.28323f}},
			{0x5307A649u, {441.0625f, -163.35333f, 118.991684f}},
			{0x4190035Au, {-1517.8359f, 743.8088f, 125.30164f}},
			{0xE73F4EBAu, {-3571.0417f, -3605.395f, 19.868584f}},
			{0xD4E8AA0Du, {-4439.4297f, -3663.5635f, 55.61619f}},
			{0x0C0B9852u, {-5280.443f, -2692.6404f, 14.475735f}},
			{0xFACA75D0u, {-5393.255f, -3053.1165f, 10.464636f}},
		};
		static constexpr Site carvings[] = {
			{0x2F2182EFu, {-1637.2524f, 1301.6466f, 362.5982f}},
			{0xC349174Cu, {-236.07027f, 1796.1417f, 200.84154f}},
			{0x547B16EFu, {419.02197f, 1637.1975f, 196.06229f}},
			{0xF42F1D17u, {-226.47282f, 1329.2312f, 174.80373f}},
			{0xA24CC13Fu, {-2585.6511f, -444.62125f, 147.72884f}},
			{0x3C61756Fu, {-1897.1229f, -50.89422f, 281.52298f}},
			{0x1F94A04Bu, {-423.55643f, -252.69328f, 80.49623f}},
			{0xCD44EC08u, {1324.2236f, 956.79114f, 157.14847f}},
			{0x1D310B2Bu, {2677.131f, 1696.9546f, 135.2095f}},
			{0x112B65B5u, {2470.7566f, 967.82605f, 86.50235f}},
		};

		static void Add(Find find, int index, const Clue &point, int sprite, const string &name)
		{
			MarkerEntry m;
			m.find = find;
			m.findIndex = index;
			m.sprite = sprite;
			m.name = name;
			m.x = point.x;
			m.y = point.y;
			m.z = point.z;
			g_markers.push_back(m);
		}

		static void AddPins()
		{
			if (g_cigaretteCards)
			{
				const string fallback = Label("0x7216F534", "Cigarette Card");
				for (int i = 0; i < int(_countof(cards)); ++i)
				{
					const auto &card = cards[i];
					const string name = TrimText(invoke<const char *>(0xBD5DD5EAE2B6CE14ull, card.item));
					Add(Find::Card, i, card.point, 0x4A2357A9, ValidText(name) ? name : fallback);
				}
			}
			if (g_dinosaurBones)
			{
				const string name = Label("0x1B843A98", "Dinosaur Bone");
				for (int i = 0; i < int(_countof(bones)); ++i)
					Add(Find::Bone, i, bones[i].point, 0x676D901A, name);
			}
			if (g_rockCarvings)
			{
				const string name = Label("0x23187239", "Rock Carving");
				for (int i = 0; i < int(_countof(carvings)); ++i)
					Add(Find::Carving, i, carvings[i].point, static_cast<int>(0xE61B649Eu), name);
			}
		}
	}

	static void AddCollectibles()
	{
		CollectionPins::AddPins();
		if (g_gangs) GangPins::Add();
		if (g_pamphlets)
		{
			for (int i = 0; i < int(_countof(pamphlets)); ++i)
			{
				const auto &site = pamphlets[i];
				MarkerEntry m;
				m.pamphlet = i;
				m.sprite = 0x23098844;
				m.name = Label(site.label, site.fallback);
				m.x = site.point.x;
				m.y = site.point.y;
				m.z = site.point.z;
				g_markers.push_back(m);
			}
		}
		if (g_dreamcatchers)
		{
			const string name = Label("DISCO_DREAM", "Dreamcatchers");
			for (size_t i = 0; i < _countof(dreamcatchers); ++i)
			{
				MarkerEntry m;
				m.dreamcatcherBit = 2u << i;
				m.sprite = static_cast<int>(0x866B73BEu);
				m.name = name;
				m.x = dreamcatchers[i].x;
				m.y = dreamcatchers[i].y;
				m.z = dreamcatchers[i].z;
				g_markers.push_back(m);
			}
		}
	}

	static void AddTrinkets(const string &path)
	{
		int earringSprite = 0;
		for (int i = 0; i < TrophyCount; ++i)
		{
			const auto &site = trophies[i];
			string key = site.item;
			if (site.part) key += " (" + string(site.part) + ")";
			MarkerEntry m;
			char value[64] = {};
			GetPrivateProfileStringA("Marker", key.c_str(), "", value, sizeof(value), path.c_str());
			const int sprite = static_cast<int>(site.part ? 0xDDFBA6ABu : 0xBC1E4FC8u);
			m.sprite = ParseBlipSprite(value, sprite);
			if (!m.sprite) continue;
			m.trophy = i;
			g_markers.push_back(m);
			if (i == GoldEarring) earringSprite = m.sprite;
		}
		if (earringSprite)
		{
			MarkerEntry m;
			m.sprite = earringSprite;
			m.trophy = GoldEarring;
			for (int location = 0; location <= otherEarring; ++location)
			{
				m.earringSite = location;
				g_markers.push_back(m);
			}
		}
	}

	static bool ParseLocation(MarkerEntry &m)
	{
		const string &key = m.name;
		for (const auto &site : horses)
			if (_stricmp(key.c_str(), site.label) == 0) return false;
		for (const auto &site : trophies)
			if (_stricmp(key.c_str(), site.item) == 0) return false;

		const bool label = key.compare(0, 2, "0x") == 0 || key.find('_') != string::npos;
		m.name = label ? Label(key, key) : Literal(key);
		return true;
	}

	static void AddMarker(MarkerEntry &m, const string &items)
	{
		if (!items.empty())
		{
			size_t start = 0;
			for (;;)
			{
				const size_t end = items.find('|', start);
				const Hash item = Satchel_ItemHash(Trim(items.substr(start, end - start)));
				if (!item) return;
				m.requiredItems.push_back(item);
				if (end == string::npos) break;
				start = end + 1;
			}
		}

		const string &key = m.name;
		if (_stricmp(key.c_str(), "0x3C6D7B9F") == 0) return;
		const auto sep = key.find(" x ");
		if (sep != string::npos && (key.compare(0, sep, "0xFC75184E") == 0 || key.compare(0, sep, "MP_RACE") == 0))
		{
			if (!g_horseRaces || !m.sprite) return;
			const string breed = Trim(key.substr(sep + 3));
			for (const auto &rival : rivals)
				if (breed == rival.breed) return;
			m.name = Label(key.substr(0, sep), Literal("Horse Race")) + " x " + Label(breed, breed);
		}
		else if (!ParseLocation(m)) return;
		g_markers.push_back(m);
	}

	static void AddEncounters()
	{
		if (g_escort)
		{
			MarkerEntry m;
			m.escort = true;
			m.sprite = 0x421F5035;
			m.name = Label("0x3C6D7B9F", invoke<unsigned>(0xDB917DA5C6835FCCull) == 5 ? "Procura-se Ajuda" : "Help Wanted");
			g_markers.push_back(m);
		}
		if (!g_horseRaces) return;
		const string race = Label("MP_RACE", Literal("Horse Race"));
		for (int r = 0; r < int(_countof(rivals)); ++r)
		{
			MarkerEntry m;
			m.sprite = 0x21A4EFD3;
			m.name = race + " x " + Label(rivals[r].breed, rivals[r].fallback);
			for (int i = 0; i < int(_countof(riderAtPoint)); ++i)
			{
				if (riderAtPoint[i] != r) continue;
				m.racePoint = i;
				g_markers.push_back(m);
			}
		}
	}

	static void AddHorseSpawnpoints()
	{
		for (int i = 0; i < int(_countof(horses)); ++i)
		{
			const auto &site = horses[i];
			MarkerEntry m;
			m.horse = i;
			m.x = float(site.x);
			m.y = float(site.y);
			m.sprite = 0x4F8D687A;
			m.name = u8"\u2022 " + Label(site.label, site.fallback) + u8" \u2022";
			g_markers.push_back(m);
		}
	}

	static void AddHunts()
	{
		for (int i = 0; i < int(_countof(hunts)); ++i)
		{
			const auto &site = hunts[i];
			MarkerEntry m;
			m.legend = i;
			const auto &start = trails[i][0][site.start];
			m.x = start.x;
			m.y = start.y;
			m.z = start.z;
			m.sprite = legendarySprite;
			const string title = Label(site.title, "");
			m.name = "* " + (title.empty() ? Label(site.label, site.fallback) : title) + " *";
			g_markers.push_back(m);
		}
	}

	static void Drop(MarkerEntry &m)
	{
		if (m.blip && RADAR::DOES_BLIP_EXIST(m.blip)) RADAR::REMOVE_BLIP(&m.blip);
		m.blip = 0;
	}

	static bool ScriptValue(const char *script, int index, uint32_t &out)
	{
		auto *slot = getStaticPtr(script, index);
		return slot && Satchel_Read(reinterpret_cast<uintptr_t>(slot), out);
	}

	static int CollectPeds(Ped origin, int (&peds)[512])
	{
		int n = SafeWorldGetAllPeds(peds, _countof(peds));
		if (n > 0) return (std::min)(n, int(_countof(peds)));
		int nearby[65] = {64};
		n = (std::min)(64, PED::GET_PED_NEARBY_PEDS(origin, nearby, -1, -1));
		if (n > 0) std::copy_n(nearby + 1, n, peds);
		return n;
	}

	namespace EscortAid
	{
		static constexpr Hash model = joaat_hash("A_C_HORSE_MISSOURIFOXTROTTER_SILVERDAPPLEPINTO");
		static constexpr Hash normal = joaat_hash("CONSUMABLE_HORSE_REVIVER");
		static constexpr Hash special = joaat_hash("CONSUMABLE_SPECIAL_HORSE_REVIVER_CRAFTED");
		static Ped horse = 0, reviver = 0;
		static int prompt = 0, amount = 0, attempts = 0;
		static Hash item = 0;
		static bool handled = false, restoreFlag = false;
		static uint32_t started = 0;

		static void Hide()
		{
			if (prompt && invoke<BOOL>(0x347469FBDD1589A9ull, prompt))
				invoke<Void>(0x00EDE88D4D13CF59ull, prompt);
			prompt = 0;
		}

		static void FinishUse()
		{
			if (reviver && restoreFlag && ENTITY::DOES_ENTITY_EXIST(reviver))
				PED::SET_PED_CONFIG_FLAG(reviver, 176, FALSE);
			reviver = 0;
			restoreFlag = false;
		}

		static void Clear()
		{
			Hide();
			FinishUse();
			horse = 0;
			handled = false;
		}

		static bool Match(Ped ped)
		{
			return ped && ENTITY::DOES_ENTITY_EXIST(ped) && ENTITY::IS_ENTITY_A_PED(ped) &&
				ENTITY::GET_ENTITY_MODEL(ped) == model;
		}

		static Ped FindHorse()
		{
			uint32_t event, actor, mount;
			if (ScriptValue("beat_escort", 28, event) && event == RoadEncounters::escortId &&
				ScriptValue("beat_escort", 299, actor) && Ped(actor) == activeEscort &&
				ScriptValue("beat_escort", 300, mount) && Match(mount)) return mount;

			const auto woman = ENTITY::GET_ENTITY_COORDS(activeEscort, TRUE, TRUE);
			static int peds[512];
			const int n = CollectPeds(activeEscort, peds);
			Ped candidate = 0;
			for (int i = 0; i < n; ++i)
			{
				const Ped ped = peds[i];
				if (!ped || !ENTITY::DOES_ENTITY_EXIST(ped) || !ENTITY::IS_ENTITY_DEAD(ped) || !Match(ped)) continue;
				const auto p = ENTITY::GET_ENTITY_COORDS(ped, TRUE, TRUE);
				if (RoadEncounters::Distance2(woman, p.x, p.y) > 15.0f * 15.0f || fabsf(woman.z - p.z) > 6.0f) continue;
				uint64_t owner[16] = {};
				const Hash script = invoke<Hash>(0x2A08A32B6D49906Full, ped, owner);
				if (script == joaat_hash("beat_escort")) return ped;
				if (script) continue;
				for (int j = 0; j < RoadEncounters::escortCount; ++j)
				{
					Vector3 site;
					if (!Satchel_Read(reinterpret_cast<uintptr_t>(getGlobalPtr(RoadEncounters::coords + 1 +
						(RoadEncounters::escortStart + j) * 3)), site)) continue;
					if (RoadEncounters::Distance2(p, site.x, site.y) > 6.0f * 6.0f || fabsf(p.z - site.z) > 6.0f) continue;
					if (candidate) return 0;
					candidate = ped;
					break;
				}
			}
			return candidate;
		}

		static void Writhe()
		{
			++attempts;
			started = GAMEPLAY::GET_GAME_TIMER();
			invoke<Void>(0x4DB9D03AC4E1FA84ull, horse, 1000.0f, 1000.0f, 0);
			AI::_0x8C038A39C4A4B6D6(horse, 0, TRUE);
		}

		static void Bind(bool running)
		{
			if (!running) { Clear(); return; }
			if (!activeEscort || handled) return;
			const Ped ped = FindHorse();
			if (!ped || !ENTITY::IS_ENTITY_DEAD(ped) || ped == g_saddleHorse ||
				find(g_ownedHorsePeds.begin(), g_ownedHorsePeds.end(), ped) != g_ownedHorsePeds.end() ||
				any_of(g_spawnedPeds.begin(), g_spawnedPeds.end(), [ped](const SpawnedPed &p) { return p.ped == ped; })) return;
			const Player id = PLAYER::PLAYER_ID();
			if (ped == invoke<Ped>(0xB48050D326E9A2F3ull, id) || ped == invoke<Ped>(0xD3F7445CEA2E5035ull, id) ||
				ped == invoke<Ped>(0x46FA0AE18F4C7FA9ull, id)) return;
			handled = true;
			horse = ped;
			attempts = 0;
			PED::RESURRECT_PED(horse);
			AI::CLEAR_PED_TASKS_IMMEDIATELY(horse, TRUE, TRUE);
			ENTITY::SET_ENTITY_HEALTH(horse, (std::max)(1, ENTITY::GET_ENTITY_MAX_HEALTH(horse, FALSE) / 5), 0);
			PED::SET_PED_CAN_BE_TARGETTED(horse, TRUE);
			Writhe();
		}

		static bool Ready(Ped player)
		{
			if (UI::IS_PAUSE_MENU_ACTIVE() || PED::IS_PED_INJURED(player) ||
				PED::IS_PED_ON_MOUNT(player) || PED::IS_PED_IN_ANY_VEHICLE(player, FALSE) ||
				!PLAYER::IS_PLAYER_CONTROL_ON(PLAYER::PLAYER_ID()) || PED::IS_PED_IN_COMBAT(player, 0) ||
				invoke<BOOL>(0x7FC84E85D98F063Dull, player) || invoke<BOOL>(0x756C7B4C43DF0422ull, TRUE)) return false;
			const auto p = ENTITY::GET_ENTITY_COORDS(player, TRUE, TRUE);
			const auto h = ENTITY::GET_ENTITY_COORDS(horse, TRUE, TRUE);
			const float dz = p.z - h.z;
			return RoadEncounters::Distance2(p, h.x, h.y) + dz * dz <= 3.0f * 3.0f &&
				ITEMS::_0x13D234A2A3F66E63(player) == kSatchelStoryInventory && !ITEMS::_0x7C7E4AB748EA3B07();
		}

		static void Offer(Ped player)
		{
			if (!Ready(player)) { Hide(); return; }
			const Hash available = TonicCount(normal) > 0 ? normal : (TonicCount(special) > 0 ? special : 0);
			if (!available || available != item) Hide();
			if (!available) return;
			if (!prompt || !invoke<BOOL>(0x347469FBDD1589A9ull, prompt))
			{
				item = available;
				const auto name = Label(item == normal ? "CONSUMABLE_HORSE_REVIVER" : "CONSUMABLE_SPECIAL_HORSE_REVIVER_CRAFTED",
					invoke<unsigned>(0xDB917DA5C6835FCCull) == 5 ? "Reanimador equino" : "Horse Reviver");
				prompt = invoke<int>(0x04F97DE45A519419ull);
				if (!prompt) return;
				invoke<Void>(0xB5352B7494A08258ull, prompt, joaat_hash("INPUT_CONTEXT_X"));
				invoke<Void>(0x5DD02A8318420DD7ull, prompt, GAMEPLAY::CREATE_STRING(10, "LITERAL_STRING", const_cast<char *>(name.c_str())));
				invoke<Void>(0x94073D5CA3F16B7Bull, prompt, 750);
				invoke<Void>(0xF7AA2696A22AD8B9ull, prompt);
				invoke<Void>(0x71215ACCFDE075EEull, prompt, TRUE);
				invoke<Void>(0x8A0FB4D03A630D21ull, prompt, TRUE);
				return;
			}
			if (!invoke<BOOL>(0xE0F65F0640EF0617ull, prompt)) return;
			Hide();
			amount = TonicCount(item);
			if (amount <= 0) return;
			started = GAMEPLAY::GET_GAME_TIMER();
			reviver = player;
			if (!invoke<BOOL>(0xD543D3A8FDE4F185ull, player, horse))
			{
				AI::CLEAR_PED_TASKS(horse, TRUE, FALSE);
				PED::REVIVE_INJURED_PED(horse);
				return;
			}
			restoreFlag = !PED::GET_PED_CONFIG_FLAG(player, 176, TRUE);
			if (restoreFlag) PED::SET_PED_CONFIG_FLAG(player, 176, TRUE);
			AI::CLEAR_PED_TASKS(player, TRUE, FALSE);
			invoke<Void>(0x356088527D9EBAADull, player, horse, item);
		}

		static void Tick(Ped player)
		{
			if (!horse) return;
			const bool alive = Match(horse) && !ENTITY::IS_ENTITY_DEAD(horse);
			const bool down = alive && (AI::IS_PED_IN_WRITHE(horse) || invoke<BOOL>(0x6C50B9DCCCA70023ull, horse));
			const uint32_t elapsed = uint32_t(GAMEPLAY::GET_GAME_TIMER()) - started;
			if (attempts && alive && !down)
			{
				if (elapsed < 800u) return;
				if (attempts < 3) { Writhe(); return; }
			}
			attempts = 0;
			if (!down)
			{
				if (alive && reviver == player)
				{
					if (elapsed < 1000u || (elapsed < 15000u && invoke<BOOL>(0x7FC84E85D98F063Dull, player))) return;
					auto &route = RoadEncounters::selected.escort;
					if (route.encountered && !route.responded) route.Finish();
					if (ITEMS::_0x13D234A2A3F66E63(player) == kSatchelStoryInventory && !ITEMS::_0x7C7E4AB748EA3B07() &&
						TonicCount(item) == amount)
						ITEMS::_0xB4158C8C9A3B5DCE(kSatchelStoryInventory, item, 1, joaat_hash("REMOVE_REASON_DEFAULT"));
				}
				FinishUse();
				Hide();
				horse = 0;
				return;
			}
			if (reviver && (player != reviver || elapsed >= 15000u)) FinishUse();
			if (!reviver) Offer(player);
		}
	}

	static MarkerEntry escortNumber;
	static ULONGLONG escortNumberUntil = 0;

	namespace HuntArea
	{
		static int watch = -1;
		static void Clear();
		static void Release(int index);
	}

	static void ClearBlips()
	{
		g_markersReady = false;
		RoadEncounters::ReleaseRaceBlock();
		HuntArea::Clear();
		HuntArea::watch = -1;
		for (int i = 0; i < int(_countof(hunts)); ++i)
		{
			HuntArea::Release(i);
			huntVisits[i] = {};
		}
		for (auto &visit : horseVisits) visit.CancelWait();
		Drop(escortNumber);
		EscortAid::Clear();
		for (auto &m : g_markers) Drop(m);
		RamHerbs::Clear();
		nextScan = 0;
	}

	static void Reset(bool newSession)
	{
		ClearBlips();
		for (auto &m : g_markers)
		{
			m.target = 0;
			m.inspected = false;
		}
		InterlockedExchange(&pending, 0);
		if (newSession) for (auto &visit : horseVisits) visit = {};
		activeRace = {};
		activeEscort = 0;
		if (newSession) RoadEncounters::selected.ResetRaces();
		RoadEncounters::ReleaseEscortBlock();
		if (newSession) RoadEncounters::selected.escort = {};
	}

	static bool SetEncounterTarget(MarkerEntry &m, const RoadEncounters::EscortSites &escort, const Vector3 &pos)
	{
		m.target = 0;
		if (m.racePoint >= 0)
		{
			const int i = m.racePoint;
			auto &route = RoadEncounters::selected.races[riderAtPoint[i]];
			int n = route.Number(i);
			const auto &p = HorseRaceProgress::points[i];
			m.x = p[0];
			m.y = p[1];
			m.z = p[2];
			if (activeRace.ped)
			{
				if (activeRace.point != i) return false;
				m.target = activeRace.ped;
				n = route.count;
				if (!route.reachedFinal)
				{
					const auto rider = ENTITY::GET_ENTITY_COORDS(m.target, TRUE, TRUE);
					if (RoadEncounters::Distance2(pos, rider.x, rider.y) <= RoadEncounters::visitRadius2)
						route.reachedFinal = true;
				}
			}
			else if (!n) return false;
			if (n == route.count && RoadEncounters::Distance2(pos, m.x, m.y) <= RoadEncounters::visitRadius2)
				route.reachedFinal = true;
			const bool reached = (route.waiting && route.Point() == i) || (n == route.count && route.reachedFinal);
			m.overlay = !reached && n > 0 && n <= int(_countof(raceOverlays)) ? raceOverlays[n - 1] : 0;
			return true;
		}
		const auto &route = RoadEncounters::selected.escort;
		if (route.Cooling()) return false;
		if (activeEscort)
		{
			m.target = activeEscort;
			return true;
		}
		const int site = route.Target();
		if (route.encountered || !escort.Valid(site)) return false;
		const auto &p = escort.points[site];
		m.x = p.x;
		m.y = p.y;
		m.z = p.z;
		return true;
	}

	static void Show(MarkerEntry &m, float x, float y, float z)
	{
		const int sprite = (m.legend >= 0 && m.target) ? legendarySprite : (m.sprite ? m.sprite : 0x393F91E2);
		if ((m.racePoint >= 0 || m.escort) && !m.target && m.blip && (x != m.lastX || y != m.lastY || z != m.lastZ))
			Drop(m);
		const bool create = !m.blip || !RADAR::DOES_BLIP_EXIST(m.blip);
		if (create)
		{
			m.blip = invoke<Blip>(0x554D9D53F696D002ull, 0x63351D54u, x, y, z);
			if (!m.blip) return;
			if (!g_markersVisible) PositionMarker(m.blip, x, y, z);
			RADAR::SET_BLIP_SCALE(m.blip, 0.8f);
		}
		else if (g_markersVisible && (x != m.lastX || y != m.lastY || z != m.lastZ))
			RADAR::SET_BLIP_COORDS(m.blip, x, y, z);
		if (create || m.currentSprite != sprite)
		{
			RADAR::SET_BLIP_SPRITE(m.blip, sprite, TRUE);
			if (!m.name.empty()) RADAR::_0x9CB1A1623062F402(m.blip, reinterpret_cast<Any *>(const_cast<char *>(m.name.c_str())));
			m.currentSprite = sprite;
		}
		if (m.racePoint >= 0)
		{
			if (create) m.currentOverlay = 0;
			if (m.currentOverlay != m.overlay)
			{
				if (m.currentOverlay && !invoke<BOOL>(0xB059D7BD3D78C16Full, m.blip, m.currentOverlay))
				{
					Drop(m);
					return;
				}
				m.currentOverlay = 0;
				if (m.overlay && invoke<BOOL>(0x662D364ABF16DE2Full, m.blip, m.overlay))
					m.currentOverlay = m.overlay;
			}
		}
		m.lastX = x;
		m.lastY = y;
		m.lastZ = z;
	}

	static bool Legendary(Ped p, int index)
	{
		const auto &hunt = hunts[index];
		if (invoke<int>(0xF8B48A361DC388AEull, p) == 2 ||
			invoke<Hash>(0x964000D355219FC0ull, p) == Joaat(hunt.label)) return true;
		return hunt.outfit && invoke<Hash>(0x30569F348D126A5Aull, p) == hunt.outfit;
	}

	static bool Wild(Ped p)
	{
		return invoke<BOOL>(0x3B005FF0538ED2A9ull, p) != FALSE;
	}

	static constexpr int horseCount = _countof(horses), huntCount = _countof(hunts);

	static int StoryMissionState(int table, int index)
	{
		const bool stage = table == 1347702;
		const int entry = table + 1 + index * (stage ? 49 : 74);
		uint32_t count = 0, mission = 0, state = 0;
		if (!RdG(table, count) || count <= static_cast<uint32_t>(index) ||
			!RdG(entry + (stage ? 15 : 1), mission) || mission >= 771) return -1;
		if (!mission) return 0;
		if (!RdG(12106 + 1 + static_cast<int>(mission) * 7 + 1, state) || state > 6) return -1;
		return static_cast<int>(state);
	}

	namespace GangPins
	{
		struct Compendium
		{
			struct Table
			{
				uintptr_t buckets;
				uint32_t capacity, pad, count, reserved;
			};
			struct Node
			{
				Hash key;
				uint8_t found;
				uintptr_t next;
			};
			struct Array
			{
				uintptr_t data;
				uint16_t count, capacity;
			};
			struct Record
			{
				uintptr_t type;
				Hash name;
				uint8_t fields[0x60 - 12];
				Table hideouts;
			};
			static_assert(sizeof(Node) == 16 && sizeof(Table) == 24 && sizeof(Record) == 0x78, "Gang record");
			Table hideouts[6] = {};

			static int Found(const Table &table, Hash key)
			{
				if (!table.buckets || !table.capacity || table.capacity > 128 || !table.count || table.count > 5) return -1;
				uintptr_t node;
				if (!Satchel_Read(table.buckets + (key % table.capacity) * sizeof(node), node)) return -1;
				for (uint32_t i = 0; node && i < table.count; ++i)
				{
					Node item;
					if (!Satchel_Read(node, item) || item.found > 1) return -1;
					if (item.key == key) return item.found;
					node = item.next;
				}
				return -1;
			}

			void Read()
			{
				const uintptr_t image = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
				uintptr_t manager, type;
				uint32_t stamp, version;
				Array categories;
				if (!image || !Satchel_Read(image + 0x1A8, stamp) || stamp != 0x65EEC92E ||
					!Satchel_Read(image + 0x3EB81A0, manager) || !manager ||
					!Satchel_Read(manager, type) || type != image + 0x33F0A78 ||
					!Satchel_Read(manager + 0x178, version) || version != 4 ||
					!Satchel_Read(manager + 0x180, categories) || !categories.data ||
					!categories.count || categories.count > categories.capacity || categories.capacity > 32) return;

				static constexpr Hash names[] = {
					joaat_hash("GANG_ODRISCOLL"), joaat_hash("GANG_INBRED"), joaat_hash("GANG_EXCONFED"),
					joaat_hash("GANG_SAVAGES"), joaat_hash("GANG_RANCHERS"), joaat_hash("GANG_BANDITOS")
				};
				uintptr_t list[32];
				if (!Satchel_Read(categories.data, list, categories.count * sizeof(uintptr_t))) return;
				for (unsigned i = 0; i < categories.count; ++i)
				{
					Hash title;
					if (!list[i] || !Satchel_Read(list[i], type) || type != image + 0x33F1CE0 ||
						!Satchel_Read(list[i] + 12, title) || title != joaat_hash("PM_SCR_COMP_GANGS")) continue;
					Array entries;
					uintptr_t records[_countof(names)];
					if (!Satchel_Read(list[i] + 0x40, entries) || entries.count != _countof(names) ||
						entries.capacity < entries.count || !entries.data || !Satchel_Read(entries.data, records)) return;
					for (uintptr_t address : records)
					{
						Record r;
						if (!address || !Satchel_Read(address, r) || r.type != image + 0x33F1BD8) continue;
						for (size_t j = 0; j < _countof(names); ++j)
							if (r.name == names[j])
							{
								hideouts[j] = r.hideouts;
								break;
							}
					}
					return;
				}
			}
		};

		struct Progress
		{
			bool john = false, ready = false;
			uint32_t gang[6] = {};
			Compendium book;

			void Read()
			{
				uint32_t hero, size;
				if (!RdG(40 + 39, hero) || (hero != joaat_hash("player_zero") && hero != joaat_hash("player_three")) ||
					!RdG(40 + 9571, size) || size < 6) return;
				john = hero == joaat_hash("player_three");
				for (int i = 0; i < 6; ++i)
					if (!RdG(40 + 9571 + 1 + i * 10 + 1, gang[i])) return;
				book.Read();
				ready = true;
			}

			bool Hideout(const MarkerEntry &m) const
			{
				const auto &b = bases[m.hideout];
				if (!ready || gang[m.laramie ? 4 : b.gang] == 5 || (b.region == 16 && m.laramie != john)) return false;
				uint32_t home, blocked;
				if (!RdG(40 + 4283 + 1, home) ||
					home == uint32_t(b.region) || !RdG(23118 + 1 + b.region * 11, blocked) || (blocked & 256u)) return false;
				const int seen = Compendium::Found(book.hideouts[m.laramie ? 4 : b.gang],
					m.laramie ? joaat_hash("HANGING_DOG_RANCH_LARAMIE") : b.key);
				if (seen == 1) return false;
				if (seen < 0 && !m.laramie)
				{
					uint32_t size, flags;
					if (RdG(40 + 11864, size) && size >= _countof(bases) &&
						RdG(40 + 11864 + 1 + m.hideout * 2 + 1, flags) && (flags & 16u)) return false;
				}
				if (b.region == 36 && (john || StoryMissionState(1347702, 63) < 5 || StoryMissionState(1835011, 76) >= 5)) return false;
				if (b.region == 125 && !invoke<BOOL>(0xC4B660C7B6040E75ull, joaat_hash("SP_GAME_CONTENT_EDITION_SPECIAL"))) return false;
				if ((b.region == 114 || b.region == 129) && !PcContent()) return false;
				return true;
			}
		};
	}

	static bool BeaverHuntAllowed()
	{
		const int state = StoryMissionState(1347702, 123);
		if (state < 0 || (state >= 1 && state <= 4)) return false;
		constexpr int entry = 1347702 + 1 + 123 * 49;
		uint32_t thread = 0, flags = 0;
		if (!RdG(entry + 42, thread) || !RdG(entry + 13, flags)) return false;
		return !thread || (flags & 4u) || !SCRIPT::IS_THREAD_ACTIVE(static_cast<int>(thread), FALSE);
	}

	static void ReadHuntAvailability(bool (&available)[huntCount])
	{
		constexpr int hunting = 40 + 9319;
		uint32_t count = 0, now = 0;
		if (!RdG(hunting, count) || count != huntCount || !RdG(1899515, now)) return;

		for (int i = 0; i < huntCount; ++i)
		{
			const int entry = hunting + 1 + i * 4;
			uint32_t killed = 0, retry = 0;
			if (!RdG(entry + 1, killed) || killed || !RdG(entry + 2, retry) ||
				static_cast<int32_t>(now) < static_cast<int32_t>(retry)) continue;

			switch (i)
			{
			case 0:
			{
				const int state = StoryMissionState(1835011, 58);
				available[i] = state >= 0 && state != 3 && state != 4;
				break;
			}
			case 1:
				available[i] = BeaverHuntAllowed();
				break;
			case 7:
				available[i] = StoryMissionState(1347702, 68) >= 5;
				break;
			case 13:
				available[i] = invoke<BOOL>(0xC4B660C7B6040E75ull, joaat_hash("SP_CHAL_LEGENDARY_PANTHER")) != FALSE;
				break;
			default:
				available[i] = true;
			}
		}
	}

	namespace HuntArea
	{
		static int hunt = -1;
		static Blip area = 0;
		static Vector3 center = {};
		static bool hidden = false;
		static ULONGLONG retry = 0;

		static bool SamePoint(const Vector3 &a, const Vector3 &b)
		{
			const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
			return x * x + y * y + z * z < 0.25f * 0.25f;
		}

		static bool NearTrail(int index, const Vector3 &p)
		{
			for (const auto &clue : trails[index][0])
			{
				if (!clue.x && !clue.y) break;
				const float x = p.x - clue.x, y = p.y - clue.y;
				if (x * x + y * y < 150.0f * 150.0f) return true;
			}
			return false;
		}

		static bool Owned(Blip b)
		{
			if (escortNumber.blip == b) return true;
			for (const auto &m : g_markers) if (m.blip == b) return true;
			for (const auto &pin : RamHerbs::active) if (pin.blip == b) return true;
			return false;
		}

		static unsigned FirstBlips(int index)
		{
			static int blips[1024];
			const int count = worldGetAllBlips(blips, _countof(blips));
			if (count <= 0 || count > int(_countof(blips))) return 0;
			const Blip main = RADAR::GET_MAIN_PLAYER_BLIP_ID();
			const auto &starts = trails[index][0];
			unsigned result = 0;
			for (int i = 0; i < count; ++i)
			{
				const Blip b = blips[i];
				if (!b || b == main || !RADAR::DOES_BLIP_EXIST(b)) continue;
				const Vector3 p = RADAR::GET_BLIP_COORDS(b);
				for (int j = 0; j < int(_countof(starts)); ++j)
				{
					const auto &clue = starts[j];
					if (!clue.x && !clue.y) break;
					const float dx = p.x - clue.x, dy = p.y - clue.y, dz = p.z - clue.z;
					if (!(dx * dx + dy * dy < 0.05f * 0.05f && (p.z == 0.0f || dz * dz < 2.5f * 2.5f))) continue;
					if (!Owned(b) && !invoke<BOOL>(0xE9F676788F8D5E1Eull, b)) result |= 1u << j;
					break;
				}
			}
			return result;
		}

		static bool FirstClue(int index, const Vector3 &player, Vector3 &point)
		{
			const auto &site = hunts[index];
			const unsigned blips = FirstBlips(index);
			const auto &starts = trails[index][0];
			int best = 0;
			float distance = 0.0f;
			for (int j = 0; j < int(_countof(starts)); ++j)
			{
				const auto &clue = starts[j];
				if (!clue.x && !clue.y) break;
				Vector3 p = { clue.x, clue.y, clue.z };
				int rank = (blips & (1u << j)) ? 1 : 0;
				const float dx = player.x - p.x, dy = player.y - p.y;
				if (rank || dx * dx + dy * dy <= 56.0f * 56.0f)
				{
					constexpr float radius = 6.0f;
					const Object object = OBJECT::GET_CLOSEST_OBJECT_OF_TYPE(p.x, p.y, p.z, radius, site.firstObject, FALSE, FALSE, FALSE);
					if (object && ENTITY::DOES_ENTITY_EXIST(object) && ENTITY::GET_ENTITY_MODEL(object) == site.firstObject)
					{
						const Vector3 actual = ENTITY::GET_ENTITY_COORDS(object, TRUE, TRUE);
						const float x = actual.x - p.x, y = actual.y - p.y, z = actual.z - p.z;
						if (x * x + y * y + z * z <= radius * radius)
						{
							p = actual;
							if (PLAYER::_0x0E6846476906C9DD(PLAYER::PLAYER_ID(), object)) rank = 2;
						}
					}
				}
				if (!rank) continue;
				const float x = player.x - p.x, y = player.y - p.y, z = player.z - p.z;
				const float d = x * x + y * y + z * z;
				if (rank > best || (rank == best && d < distance))
				{
					best = rank;
					distance = d;
					point = p;
				}
			}
			return best != 0;
		}

		static bool ValidPoint(const Hunt &site, int id)
		{
			if (!id || !invoke<BOOL>(0x841475AC96E794D1ull, id) ||
				invoke<Hash>(0xA92450B5AE687AAFull, id) != site.scenario) return false;
			const auto p = invoke<Vector3>(0xA8452DD321607029ull, id, TRUE);
			const float x = p.x - site.center.x, y = p.y - site.center.y, z = p.z - site.center.z;
			return x * x + y * y <= 1.0f && z * z <= 2.5f * 2.5f;
		}

		static int Scenario(const Hunt &site)
		{
			const auto &c = site.center;
			int id = invoke<int>(0xF533D68FF970D190ull, c.x, c.y, c.z, site.scenario, 1.0f, 0, FALSE);
			if (ValidPoint(site, id)) return id;
			id = invoke<int>(0xF533D68FF970D190ull, c.x, c.y, c.z, site.scenario, 4.0f, 1, FALSE);
			return ValidPoint(site, id) ? id : 0;
		}

		static void Release(int index)
		{
			auto &id = huntVisits[index].held;
			if (!id) return;
			if (ValidPoint(hunts[index], id) && !invoke<BOOL>(0x0CC36D4156006509ull, id))
				invoke<Void>(0xEEE4829304F93EEEull, id, TRUE);
			id = 0;
		}

		static void Hold(int index)
		{
			const auto &site = hunts[index];
			auto &id = huntVisits[index].held;
			if (!ValidPoint(site, id))
			{
				id = Scenario(site);
				if (id && !invoke<BOOL>(0x0CC36D4156006509ull, id)) id = 0;
			}
			if (id && invoke<BOOL>(0x0CC36D4156006509ull, id))
				invoke<Void>(0xEEE4829304F93EEEull, id, FALSE);
		}

		static bool FreeToHunt(Ped player)
		{
			uint32_t law = 0, mission = 0;
			return !GAMEPLAY::GET_MISSION_FLAG() && !PED::IS_PED_IN_COMBAT(player, 0) &&
				!PLAYER::GET_PLAYER_WANTED_LEVEL(PLAYER::PLAYER_ID()) &&
				RdG(1935630, law) && !(law & (4096u | 131072u)) && RdG(1898164 + 163, mission) && !mission;
		}

		static void RestartHunt(const Hunt &site)
		{
			for (const auto &other : hunts)
				if (SCRIPT::_GET_NUMBER_OF_INSTANCES_OF_SCRIPT_WITH_NAME_HASH(Joaat(other.script)) > 0) return;
			const int id = Scenario(site);
			if (id && invoke<BOOL>(0x0CC36D4156006509ull, id))
				invoke<Void>(0x5A40040BB5AE3EA2ull, id);
		}

		static Vector3 RoutePoint(int index)
		{
			const int next = huntVisits[index].next;
			const auto &p = trails[index][0][next < 0 ? hunts[index].start : next];
			return {p.x, p.y, p.z};
		}

		static bool Visit(int index, Ped player, const Vector3 &pos)
		{
			constexpr uint32_t waitMs = 5000u;
			auto &visit = huntVisits[index];
			const auto &starts = trails[index][0];
			int here = -1, nearest = -1;
			float distance = 0.0f;
			for (int i = 0; i < int(_countof(starts)); ++i)
			{
				const auto &p = starts[i];
				if (!p.x && !p.y) break;
				if (visit.tried & (1u << i)) continue;
				const float dx = pos.x - p.x, dy = pos.y - p.y, dz = pos.z - p.z;
				const float d = dx * dx + dy * dy;
				if (d + dz * dz <= 6.0f * 6.0f) here = i;
				else if (nearest < 0 || d < distance) { nearest = i; distance = d; }
			}
			if (here >= 0 || (nearest >= 0 && distance < 42.0f * 42.0f)) watch = index;
			if (here < 0 || UI::IS_PAUSE_MENU_ACTIVE() || !PLAYER::IS_PLAYER_CONTROL_ON(PLAYER::PLAYER_ID()) ||
				PED::IS_PED_IN_ANY_VEHICLE(player, FALSE) || (nearest >= 0 && PED::IS_PED_ON_MOUNT(player)) ||
				!FreeToHunt(player))
			{
				visit.CancelWait();
				return false;
			}
			const uint32_t now = uint32_t(GAMEPLAY::GET_GAME_TIMER());
			const bool arrived = visit.waiting != here;
			if (!arrived && now - visit.previous <= 1500u) visit.elapsed += now - visit.previous;
			else visit.elapsed = 0;
			visit.previous = now;
			visit.waiting = here;
			if (nearest < 0)
			{
				if (!arrived && visit.elapsed < waitMs) return false;
				visit.elapsed = 0;
				visit.launch = true;
				return true;
			}
			if (visit.elapsed < waitMs) return false;
			visit.tried |= 1u << here;
			visit.next = nearest;
			visit.CancelWait();
			return true;
		}

		static bool Region(MarkerEntry &m, Ped player, const Vector3 &pos, Vector3 &point)
		{
			const int index = m.legend;
			const auto &site = hunts[index];
			auto &visit = huntVisits[index];
			const Hash script = Joaat(site.script);
			const bool running = SCRIPT::_GET_NUMBER_OF_INSTANCES_OF_SCRIPT_WITH_NAME_HASH(script) > 0;
			if (!running) m.inspected = false;
			if (m.inspected || hunt == index)
			{
				Release(index);
				visit.CancelWait();
				return false;
			}
			const bool single = !trails[index][0][1].x && !trails[index][0][1].y;
			if (!running || (!single && !visit.opened)) Visit(index, player, pos);
			else visit.CancelWait();
			point = RoutePoint(index);
			if (visit.launch) visit.opened = true;
			if (!single && !visit.opened)
			{
				if (!running) Hold(index);
				else if (PLAYER::IS_PLAYER_CONTROL_ON(PLAYER::PLAYER_ID()) && !UI::IS_PAUSE_MENU_ACTIVE() &&
					FreeToHunt(player) && FirstBlips(index))
					invoke<Void>(0x7423F7835770F619ull, script);
				return false;
			}
			Release(index);
			const bool launch = visit.launch;
			visit.launch = false;
			if (running) return g_markersVisible && FirstClue(index, pos, point);
			if (launch) RestartHunt(site);
			return false;
		}

		static void Find(int index)
		{
			Vector3 points[16] = {};
			int count = 0;
			uint32_t scenario = 0;
			if (ScriptValue(hunts[index].script, 11, scenario) && scenario && invoke<BOOL>(0x841475AC96E794D1ull, scenario))
			{
				const Vector3 p = invoke<Vector3>(0xA8452DD321607029ull, scenario, TRUE);
				if (NearTrail(index, p)) points[count++] = p;
			}
			if (!count)
			{
				constexpr int locks = 1911670;
				uint32_t size = 0;
				if (!RdG(locks, size) || size > 1024) return;
				for (int i = 0; i < int(size); ++i)
				{
					uint32_t id = 0;
					if (!RdG(locks + 1 + i, id) || !id || !invoke<BOOL>(0xF6A8A652A6B186CDull, id)) continue;
					const Vector3 p = invoke<Vector3>(0xC4019CF9AE8E931Aull, id);
					if (!NearTrail(index, p)) continue;
					if (count == _countof(points)) return;
					points[count++] = p;
				}
			}
			if (!count) return;
			static int blips[1024];
			const int n = worldGetAllBlips(blips, _countof(blips));
			if (n <= 0 || n > int(_countof(blips))) return;
			const Blip player = RADAR::GET_MAIN_PLAYER_BLIP_ID();
			Blip match = 0;
			for (int i = 0; i < n; ++i)
			{
				const Blip b = blips[i];
				if (!b || b == player || !RADAR::DOES_BLIP_EXIST(b)) continue;
				const Vector3 p = RADAR::GET_BLIP_COORDS(b);
				for (int j = 0; j < count; ++j)
				{
					if (!SamePoint(p, points[j])) continue;
					if (Owned(b) || invoke<BOOL>(0xE9F676788F8D5E1Eull, b)) break;
					if (match && match != b) return;
					match = b;
					center = p;
					break;
				}
			}
			area = match;
		}

		static bool Valid()
		{
			return area && RADAR::DOES_BLIP_EXIST(area) && SamePoint(center, RADAR::GET_BLIP_COORDS(area));
		}

		static void SetHidden(bool value)
		{
			if (hidden == value || !Valid()) return;
			constexpr Hash modifier = 0xB946AEF0u;
			if (value ? invoke<BOOL>(0x662D364ABF16DE2Full, area, modifier)
				: invoke<BOOL>(0xB059D7BD3D78C16Full, area, modifier))
				hidden = value;
		}

		static void Clear()
		{
			SetHidden(false);
			area = 0;
			hunt = -1;
			hidden = false;
			retry = 0;
		}

		static void Update(int index, const bool (&available)[huntCount])
		{
			if (index < 0)
			{
				if (hunt < 0) return;
				if (!Valid()) { Clear(); return; }
				index = hunt;
			}
			else if (hunt != index || (area && !Valid())) Clear();
			if (!available[index] || SCRIPT::_GET_NUMBER_OF_INSTANCES_OF_SCRIPT_WITH_NAME_HASH(Joaat(hunts[index].script)) != 1)
			{
				Clear();
				return;
			}
			if (!area)
			{
				const ULONGLONG now = GetTickCount64();
				if (now < retry) return;
				hunt = index;
				retry = now + 1500;
				Find(index);
			}
			SetHidden(g_markersVisible);
		}
	}

	static constexpr Hash raceMale = joaat_hash("RE_HORSERACE_MALES_01");
	static constexpr Hash raceFemale = joaat_hash("RE_HORSERACE_FEMALES_01");
	static constexpr Hash escortFemale = joaat_hash("RE_ESCORT_FEMALES_01");

	static bool Running(int id, Hash script)
	{
		return RoadEncounters::Matches(RoadEncounters::table + 1 + id * 111 + 48, 1) ||
			SCRIPT::_GET_NUMBER_OF_INSTANCES_OF_SCRIPT_WITH_NAME_HASH(script) > 0;
	}

	static bool LiveActor(Ped ped, Hash model)
	{
		return ped && ENTITY::DOES_ENTITY_EXIST(ped) && ENTITY::IS_ENTITY_A_PED(ped) &&
			!ENTITY::IS_ENTITY_DEAD(ped) && ENTITY::GET_ENTITY_MODEL(ped) == model;
	}

	static void ObserveEscort(Ped player, const Vector3 &pos)
	{
		auto &route = RoadEncounters::selected.escort;
		if (!activeEscort || !route.Final() || route.responded) return;
		const auto woman = ENTITY::GET_ENTITY_COORDS(activeEscort, TRUE, TRUE);
		if (!route.encountered)
		{
			route.encountered = true;
			route.origin = woman;
		}
		const Ped mount = PED::GET_MOUNT(activeEscort);
		if (mount && mount == PED::GET_MOUNT(player))
		{
			route.responded = true;
			return;
		}
		if (RoadEncounters::Distance2(pos, woman.x, woman.y) <= 10.0f * 10.0f)
		{
			uint32_t event, actor, choices;
			if (ScriptValue("beat_escort", 28, event) && event == RoadEncounters::escortId &&
				ScriptValue("beat_escort", 299, actor) && Ped(actor) == activeEscort &&
				ScriptValue("beat_escort", 305, choices) && (choices & (1024u | 2048u)))
			{
				route.responded = true;
				return;
			}
		}
		if (RoadEncounters::Distance2(woman, route.origin.x, route.origin.y) >= 15.0f * 15.0f)
			route.Finish();
	}

	static void MatchRider(Ped ped, Hash model)
	{
		if (!PED::IS_PED_ON_MOUNT(ped)) return;
		const Ped horse = PED::GET_MOUNT(ped);
		if (!horse || !ENTITY::DOES_ENTITY_EXIST(horse) || ENTITY::IS_ENTITY_DEAD(horse)) return;
		const Hash mount = ENTITY::GET_ENTITY_MODEL(horse);
		const Vector3 pos = ENTITY::GET_ENTITY_COORDS(ped, TRUE, TRUE);
		float best = 1.0e10f;
		for (int i = 0; i < int(_countof(riderAtPoint)); ++i)
		{
			const int rival = riderAtPoint[i];
			if (mount != rivals[rival].mount || model != (rival == 2 ? raceFemale : raceMale)) continue;
			const auto &p = HorseRaceProgress::points[i];
			const float d2 = RoadEncounters::Distance2(pos, p[0], p[1]);
			if (d2 < best) { best = d2; activeRace = { i, ped }; }
		}
	}

	static bool FindTargets(Ped player, Ped (&animals)[horseCount + huntCount], const bool (&available)[huntCount],
		bool nearby, bool findRace, bool findEscort)
	{
		static int peds[512];
		const int n = CollectPeds(player, peds);
		for (int i = 0; i < n; ++i)
		{
			const Ped ped = peds[i];
			if (!ped || ped == player || !ENTITY::DOES_ENTITY_EXIST(ped) || ENTITY::IS_ENTITY_DEAD(ped)) continue;
			const Hash model = ENTITY::GET_ENTITY_MODEL(ped);
			if (findRace && !activeRace.ped && (model == raceMale || model == raceFemale))
				MatchRider(ped, model);
			if (findEscort && !activeEscort && model == escortFemale)
				activeEscort = ped;
			if (!nearby)
			{
				if ((!findRace || activeRace.ped) && (!findEscort || activeEscort)) break;
				continue;
			}
			for (int j = 0; g_horseSpawnpoints && j < horseCount; ++j)
			{
				const auto &site = horses[j];
				if (site.model != model || animals[j] || !Wild(ped) || !ENTITY::IS_ENTITY_VISIBLE(ped) ||
					!PED::_0xA0BC8FAED8CFEB3C(ped)) continue;
				const Vector3 p = ENTITY::GET_ENTITY_COORDS(ped, TRUE, TRUE);
				const float dx = p.x - site.x, dy = p.y - site.y;
				if (dx * dx + dy * dy > 700.0f * 700.0f) continue;
				if (std::any_of(g_spawnedPeds.begin(), g_spawnedPeds.end(),
					[ped](const SpawnedPed &s) { return s.ped == ped; })) continue;
				animals[j] = ped;
			}
			if (!g_legendaryAnimals) continue;
			for (int j = 0; j < int(_countof(hunts)); ++j)
			{
				if (!available[j] || animals[horseCount + j] || hunts[j].model != model) continue;
				if (ENTITY::IS_ENTITY_VISIBLE(ped) && Legendary(ped, j)) animals[horseCount + j] = ped;
			}
		}
		return n >= 0;
	}

	static void ShowEscortNumber(const Vector3 &p, int number)
	{
		static constexpr Hash sprites[] = {
			0x4AF293E6u, 0x3B48F493u, 0x0D9F9945u, 0xFFE4FDD0u, 0xD40EA624u, 0xC6408A88u,
			0xB883EF0Fu, 0xA92CD061u, 0x9B6134CAu, 0xA30FDA56u, 0xB4B77DA5u
		};
		static_assert(_countof(sprites) == RoadEncounters::escortBeforeStart, "Escort numbers");
		if (!g_markersVisible || number < 1 || number > RoadEncounters::escortBeforeStart) return;
		escortNumber.sprite = static_cast<int>(sprites[number - 1]);
		Show(escortNumber, p.x, p.y, p.z);
		escortNumberUntil = GetTickCount64() + 2000;
	}

	struct TrophyProgress
	{
		bool needed[TrophyCount] = {};
		int riches = 0, trail = 0;
		bool dinoMail = false, cardMail = false;
		bool richesShown = false, goldPins = false, shareFarm = false;
		int earringAt = -1;
		Vector3 earring = {};
	};

	static bool HasItem(Hash item)
	{
		return invoke<int>(0xE787F05DFC977BDEull, kSatchelStoryInventory, item, FALSE) > 0;
	}

	static bool InventoryReady(Ped player)
	{
		return ITEMS::_0x13D234A2A3F66E63(player) == kSatchelStoryInventory && !ITEMS::_0x7C7E4AB748EA3B07();
	}

	static bool AllCollected(Ped player, const MarkerEntry &m)
	{
		if (m.requiredItems.empty()) return false;
		if (!InventoryReady(player)) return !m.blip;
		for (Hash item : m.requiredItems)
		{
			if (WEAPON::IS_WEAPON_VALID(item))
			{
				if (!WEAPON::HAS_PED_GOT_WEAPON(player, item, FALSE, FALSE)) return false;
			}
			else if (!ITEMDATABASE::_0x6D5D51B188333FD1(item, 0) || !HasItem(item)) return false;
		}
		return true;
	}

	template<size_t N>
	static int TrophyMapStage(const Hash (&maps)[N])
	{
		int stage = int(N);
		while (stage && !HasItem(maps[stage - 1])) --stage;
		return stage;
	}

	static void ReadTrophyProgress(Ped player, bool hunting, TrophyProgress &progress)
	{
		if (!InventoryReady(player)) return;
		auto &needed = progress.needed;
		for (int i = CatEye; i <= CrowBeak; ++i)
			needed[i] = !HasItem(Joaat(trophies[i].item));
		if (needed[CrowBeak])
		{
			static constexpr Hash elementalMaps[] = {
				joaat_hash("DOCUMENT_TREASURE_MAP_13"), joaat_hash("DOCUMENT_TREASURE_MAP_14"), joaat_hash("DOCUMENT_TREASURE_MAP_15")
			};
			progress.trail = TrophyMapStage(elementalMaps);
		}

		auto missing = [](int i) { return !HasItem(Joaat(trophies[i].part)); };
		auto unfinished = [](int i) { return !HasItem(Joaat(trophies[i].item)); };
		needed[Compass] = (StoryMissionState(1347702, 50) >= 5 || HasItem(joaat_hash("DOCUMENT_NOTE_ROCK_CARVINGS"))) &&
			unfinished(Compass) && missing(Compass);
		if (StoryMissionState(1347702, 91) >= 5)
		{
			const int lion = StoryMissionState(1347702, 92);
			needed[LionPaw] = lion >= 0 && lion < 5 && unfinished(LionPaw) && missing(LionPaw);
		}
		if (!hunting) return;
		if (unfinished(GoldEarring))
		{
			needed[GoldEarring] = missing(GoldEarring);
			needed[CobaltWood] = missing(CobaltWood);
		}
		if (unfinished(SilverEarring))
		{
			needed[SilverEarring] = missing(SilverEarring);
			needed[Abalone] = missing(Abalone);
		}
		if (StoryMissionState(1347702, 68) >= 5 && unfinished(GoldBracelet))
		{
			needed[GoldBracelet] = missing(GoldBracelet);
			needed[Handcuffs] = missing(Handcuffs);
			progress.cardMail = needed[Handcuffs] && StoryMissionState(1347702, 38) >= 5;
		}
		if (unfinished(SilverBracelet))
		{
			needed[SilverBracelet] = missing(SilverBracelet);
			needed[Quartz] = missing(Quartz);
			progress.dinoMail = needed[Quartz] && StoryMissionState(1347702, 39) >= 5;
		}
		if (needed[GoldEarring] || needed[SilverEarring] || needed[GoldBracelet] || needed[SilverBracelet])
		{
			static constexpr Hash landmarkMaps[] = {
				joaat_hash("DOCUMENT_TREASURE_MAP_16"), joaat_hash("DOCUMENT_TREASURE_MAP_17"),
				joaat_hash("DOCUMENT_TREASURE_MAP_18"), joaat_hash("DOCUMENT_TREASURE_MAP_19")
			};
			progress.riches = TrophyMapStage(landmarkMaps);
		}
	}

	static void FindGoldEarring(const Vector3 &pos, TrophyProgress &progress)
	{
		constexpr Hash model = joaat_hash("s_inv_earring01x");
		const auto object = OBJECT::GET_CLOSEST_OBJECT_OF_TYPE(pos.x, pos.y, pos.z, 100.0f, model, FALSE, FALSE, FALSE);
		if (!object || !ENTITY::DOES_ENTITY_EXIST(object) || ENTITY::GET_ENTITY_MODEL(object) != model) return;
		const auto found = ENTITY::GET_ENTITY_COORDS(object, TRUE, TRUE);
		if (found.x == 0.0f && found.y == 0.0f) return;
		const float dx = found.x - trophies[GoldEarring].x, dy = found.y - trophies[GoldEarring].y;
		if (!progress.riches && dx * dx + dy * dy < 9.0f) return;
		progress.earring = found;
		progress.earringAt = otherEarring;
		for (int j = 0; j < otherEarring; ++j)
		{
			const float x = found.x - earringSites[j][0], y = found.y - earringSites[j][1];
			if (x * x + y * y > 25.0f * 25.0f) continue;
			progress.earringAt = j;
			break;
		}
	}

	static bool SetTrophyTarget(MarkerEntry &m, TrophyProgress &progress, const Vector3 &pos)
	{
		const int i = m.trophy;
		if (!progress.needed[i]) return false;
		const auto &site = trophies[i];
		float x = site.x, y = site.y;
		using Hint = MarkerEntry::TrophyHint;
		Hint hint = Hint::Item;
		if (m.earringSite >= 0)
		{
			if (m.earringSite == progress.earringAt)
			{
				x = progress.earring.x;
				y = progress.earring.y;
				m.z = progress.earring.z;
			}
			else
			{
				if (m.earringSite == otherEarring) return false;
				x = earringSites[m.earringSite][0];
				y = earringSites[m.earringSite][1];
				m.z = 0;
				hint = m.earringSite == hillHaven && progress.shareFarm ? Hint::BothEarrings : Hint::RandomLoot;
			}
		}
		else if (i <= SilverBracelet)
		{
			if (i == GoldEarring)
			{
				progress.goldPins = true;
				FindGoldEarring(pos, progress);
			}
			if (i < progress.riches)
			{
				if (i == GoldEarring) return false;
				if (i == SilverEarring && progress.goldPins)
				{
					progress.shareFarm = true;
					return false;
				}
				static constexpr float loot[][2] = {{earringSites[hillHaven][0], earringSites[hillHaven][1]}, {777, 847}, {1789, -81}};
				x = loot[i - SilverEarring][0];
				y = loot[i - SilverEarring][1];
				hint = Hint::RandomLoot;
			}
			else
			{
				if (progress.richesShown) return false;
				progress.richesShown = true;
				x = trophies[progress.riches].x;
				y = trophies[progress.riches].y;
				if (i > progress.riches) hint = Hint::Landmarks;
			}
		}
		else if (i == CrowBeak)
		{
			static constexpr float steps[][2] = {
				{-6325.941f, -3671.488f}, {-2775.088f, -3209.429f}, {-5216.411f, -3442.451f}
			};
			if (progress.trail < int(_countof(steps)))
			{
				x = steps[progress.trail][0];
				y = steps[progress.trail][1];
			}
		}
		else if (i == Handcuffs && progress.cardMail)
		{
			x = 1231.115f;
			y = -1299.7f;
			hint = Hint::Mail;
		}
		else if (i == Quartz && progress.dinoMail)
		{
			x = -178.679f;
			y = 626.99f;
			hint = Hint::Mail;
		}
		if (m.trophyHint != hint || m.name.empty())
		{
			m.trophyHint = hint;
			m.name = hint == Hint::Landmarks ? Label("COL_TH_SUB_LANDMARKS_OF_RICHES", "Landmarks of Riches") :
				Label(site.item, site.title);
			if (site.part) m.name += " (" + Label(site.part, site.material) + ")";
			if (hint == Hint::BothEarrings)
				m.name = Label(site.part, site.material) + " / " + Label(trophies[SilverEarring].part, trophies[SilverEarring].material) + " (?)";
			else if (hint == Hint::RandomLoot) m.name += " (?)";
			else if (hint == Hint::Mail) m.name += " - " + Label("BLIP_POST_OFFICE",
				invoke<unsigned>(0xDB917DA5C6835FCCull) == 5 ? "Correios" : "Post Office");
			m.currentSprite = 0;
		}
		m.x = x;
		m.y = y;
		return true;
	}

	namespace CollectionPins
	{
		struct Progress
		{
			bool cardsReady, deborah, francis, guarma, wallace;

			Progress(Ped player, const Vector3 &pos)
			{
				cardsReady = g_cigaretteCards && StoryMissionState(1347702, 38) >= 5 && InventoryReady(player);
				deborah = g_dinosaurBones && StoryMissionState(1347702, 39) >= 5 &&
					TEXTURE::HAS_STREAMED_TEXTURE_DICT_LOADED("blips_mp");
				francis = g_rockCarvings && StoryMissionState(1347702, 49) >= 5;
				guarma = pos.y < -5000.0f;
				wallace = RoadEncounters::Distance2(pos, 340.0f, 1490.0f) < 75.0f * 75.0f;
			}

			bool ShowCard(MarkerEntry &m) const
			{
				if (!cardsReady) return false;
				const auto &card = cards[m.findIndex];
				if (card.group && invoke<BOOL>(0x76E98B52369A289Cull, card.group) &&
					!invoke<BOOL>(0xDCC374913DE6AAA6ull, card.group)) return false;
				const Clue *point = &card.point;
				if (guarma || wallace)
					for (const auto &alt : alternatives)
						if (alt.id == card.id && alt.guarma == guarma) { point = &alt.point; break; }
				if (guarma && point == &card.point) return false;
				if (invoke<int>(0xF83D3DDA4D3C8169ull, card.id) > 0 || HasItem(card.item)) return false;
				m.x = point->x;
				m.y = point->y;
				m.z = point->z;
				return true;
			}

			bool Visible(MarkerEntry &m) const
			{
				if (m.find == Find::Card) return ShowCard(m);
				const bool bone = m.find == Find::Bone;
				if (guarma || !(bone ? deborah : francis)) return false;
				const Hash id = (bone ? bones : carvings)[m.findIndex].id;
				return invoke<int>(0xF83D3DDA4D3C8169ull, id) == 0 && invoke<int>(0x9A03F22AD446EEACull, id) == 0;
			}
		};
	}

	static void Scan(Ped player)
	{
		constexpr int exitPursuedByABruisedEgo = 15;
		const bool hoseaHuntComplete = (g_horseSpawnpoints || g_legendaryAnimals || g_talismansTrinkets) &&
			StoryMissionState(1835011, exitPursuedByABruisedEgo) >= 5;
		TrophyProgress progress;
		if (g_talismansTrinkets) ReadTrophyProgress(player, hoseaHuntComplete, progress);
		bool available[huntCount] = {}, owned[horseCount] = {};
		if (g_legendaryAnimals && hoseaHuntComplete) ReadHuntAvailability(available);

		SlotInfo slots[kSlots] = {};
		if (g_horseSpawnpoints && hoseaHuntComplete && ReadOnlineSlots(slots))
			for (const auto &s : slots)
				if (s.state)
					for (size_t i = 0; i < _countof(horses); ++i)
						if (s.model == horses[i].model) owned[i] = true;

		const Vector3 pos = ENTITY::GET_ENTITY_COORDS(player, TRUE, TRUE);
		Ped animals[horseCount + huntCount] = {};
		bool nearby = false, nearHunt = false;
		for (auto &m : g_markers)
		{
			if (m.legend < 0 && m.horse < 0) continue;
			if (!hoseaHuntComplete || (m.legend >= 0 && !available[m.legend])) { m.target = 0; continue; }
			const float dx = m.x - pos.x, dy = m.y - pos.y;
			if (dx * dx + dy * dy < 800.0f * 800.0f)
			{
				nearby = true;
				if (m.legend >= 0) nearHunt = true;
			}
			if (!m.target) continue;
			if (!ENTITY::DOES_ENTITY_EXIST(m.target)) { m.target = 0; continue; }
			const Hash model = ENTITY::GET_ENTITY_MODEL(m.target);
			if (m.horse >= 0 && model == horses[m.horse].model)
			{
				if (ENTITY::IS_ENTITY_DEAD(m.target) || !Wild(m.target)) horseVisits[m.horse].removed = true;
				else if (ENTITY::IS_ENTITY_VISIBLE(m.target) && PED::_0xA0BC8FAED8CFEB3C(m.target)) animals[m.horse] = m.target;
			}
			else if (m.legend >= 0 && model == hunts[m.legend].model && !ENTITY::IS_ENTITY_DEAD(m.target) &&
				ENTITY::IS_ENTITY_VISIBLE(m.target) && Legendary(m.target, m.legend))
				animals[horseCount + m.legend] = m.target;
		}

		RoadEncounters::EscortSites escort;
		auto &route = RoadEncounters::selected.escort;
		if (g_escort) route.UpdateCooldown();
		const bool escortReady = g_escort && !route.Cooling() && escort.Read();
		const bool raceRunning = g_horseRaces && Running(RoadEncounters::raceId, joaat_hash("beat_horse_race"));
		const bool escortRunning = g_escort && Running(RoadEncounters::escortId, joaat_hash("beat_escort"));
		if (g_escort && !escortRunning && (escortReady || (route.Cooling() && RoadEncounters::EscortTableReady())) &&
			!RoadEncounters::Matches(RoadEncounters::pending, RoadEncounters::escortId))
			RoadEncounters::BlockNaturalEscort();
		else RoadEncounters::ReleaseEscortBlock();
		if (!raceRunning || (activeRace.ped &&
			!LiveActor(activeRace.ped, riderAtPoint[activeRace.point] == 2 ? raceFemale : raceMale))) activeRace = {};
		if (!escortRunning || (activeEscort && !LiveActor(activeEscort, escortFemale))) activeEscort = 0;
		uint32_t actor;
		if (raceRunning && !activeRace.ped && ScriptValue("beat_horse_race", 413, actor) && actor &&
			ENTITY::DOES_ENTITY_EXIST(actor) && ENTITY::IS_ENTITY_A_PED(actor) && !ENTITY::IS_ENTITY_DEAD(actor))
		{
			const Hash model = ENTITY::GET_ENTITY_MODEL(actor);
			if (model == raceMale || model == raceFemale) MatchRider(actor, model);
		}
		if (escortRunning && !activeEscort && ScriptValue("beat_escort", 299, actor) && LiveActor(actor, escortFemale))
			activeEscort = actor;
		const bool findRace = raceRunning && !activeRace.ped;
		const bool findEscort = escortRunning && !activeEscort;
		const bool scanned = (nearby || findRace || findEscort) &&
			FindTargets(player, animals, available, nearby, findRace, findEscort);
		const bool checkHorses = g_horseSpawnpoints && hoseaHuntComplete && g_markersVisible &&
			scanned && !UI::IS_PAUSE_MENU_ACTIVE() && PLAYER::IS_PLAYER_CONTROL_ON(PLAYER::PLAYER_ID());
		const uint32_t horseTime = checkHorses ? uint32_t(GAMEPLAY::GET_GAME_TIMER()) : 0;
		EscortAid::Bind(escortRunning);
		if (escortRunning) ObserveEscort(player, pos);
		const int previousSite = route.Point(), step = route.step;
		RoadEncounters::Select(pos, escort, raceRunning, escortRunning);
		if (previousSite >= 0 && route.step > step)
			ShowEscortNumber(escort.points[previousSite], route.step);
		Vector3 positions[10] = {};
		const int clueCount = nearHunt ? ActiveClues(positions) : 0;
		int tracking = -1;
		uint32_t dreamsFound = 0;
		const bool dreamsReady = g_dreamcatchers && RdG(40 + 8863 + 148, dreamsFound);
		const bool pamphletsReady = g_pamphlets && InventoryReady(player);
		const CollectionPins::Progress finds(player, pos);
		GangPins::Progress gangs;
		if (g_gangs) gangs.Read();
		for (auto &m : g_markers)
		{
			bool hidden;
			if (m.find != MarkerEntry::Find::None) hidden = !finds.Visible(m);
			else if (m.hideout >= 0) hidden = !gangs.Hideout(m);
			else if (m.pamphlet >= 0)
			{
				if (!pamphletsReady) continue;
				const auto &site = pamphlets[m.pamphlet];
				hidden = HasItem(site.item) || invoke<int>(0xF83D3DDA4D3C8169ull, site.chest) > 0;
			}
			else if (m.dreamcatcherBit)
			{
				if (!dreamsReady) continue;
				hidden = (dreamsFound & m.dreamcatcherBit) != 0;
			}
			else hidden = m.trophy >= 0 ? !SetTrophyTarget(m, progress, pos) : AllCollected(player, m);
			if (m.racePoint >= 0 || m.escort)
				hidden = !SetEncounterTarget(m, escort, pos);
			else if (m.horse >= 0)
			{
				m.target = animals[m.horse];
				auto &visit = horseVisits[m.horse];
				if (m.target) visit = {};
				else
				{
					const float dx = pos.x - m.x, dy = pos.y - m.y;
					hidden = visit.Hide(dx * dx + dy * dy, horseTime, checkHorses && !owned[m.horse]) ||
						!hoseaHuntComplete || owned[m.horse];
				}
			}
			else if (m.legend >= 0)
			{
				m.target = animals[horseCount + m.legend];
				hidden = !available[m.legend];
				if (hidden || m.target)
				{
					m.inspected = m.target != 0;
					HuntArea::Release(m.legend);
					huntVisits[m.legend] = {};
				}
			}
			if (hidden) Drop(m);
			else if (m.legend >= 0 && !m.target)
			{
				const Clue *clue = NextClue(m.legend, pos, positions, clueCount, tracking);
				Vector3 point = HuntArea::RoutePoint(m.legend);
				bool confirmed = clue != nullptr;
				if (clue)
				{
					m.inspected = true;
					HuntArea::Release(m.legend);
					huntVisits[m.legend] = {};
					point = { clue->x, clue->y, clue->z };
				}
				else if (nearHunt && RoadEncounters::Distance2(pos, hunts[m.legend].center.x,
					hunts[m.legend].center.y) <= 210.0f * 210.0f)
				{
					confirmed = HuntArea::Region(m, player, pos, point);
				}
				else
				{
					m.inspected = false;
					HuntArea::Release(m.legend);
					huntVisits[m.legend].CancelWait();
				}
				m.sprite = confirmed ? clueSprite : legendarySprite;
				Show(m, point.x, point.y, point.z);
			}
			else if (!m.target) Show(m, m.x, m.y, m.z);
		}
		HuntArea::Update(tracking, available);
	}

	static void ApplyToggle()
	{
		if (!g_markersReady || !InterlockedExchange(&pending, 0)) return;
		g_markersVisible = !g_markersVisible;
		HuntArea::SetHidden(g_markersVisible);
		if (!g_markersVisible)
		{
			Drop(escortNumber);
			for (auto &visit : horseVisits) visit.CancelWait();
		}
		for (const auto &m : g_markers)
			if (m.blip && RADAR::DOES_BLIP_EXIST(m.blip))
				PositionMarker(m.blip, m.lastX, m.lastY, m.lastZ);
		for (const auto &pin : RamHerbs::active)
			if (pin.blip && RADAR::DOES_BLIP_EXIST(pin.blip))
				PositionMarker(pin.blip, pin.x, pin.y, 0.0f);

		nextScan = RamHerbs::nextUpdate = 0;
	}

	static void ToggleFromKey()
	{
		InterlockedXor(&pending, 1);
		if (!TryAcquireSRWLockExclusive(&markerLock)) return;
		ApplyToggle();
		ReleaseSRWLockExclusive(&markerLock);
	}

	static void Update()
	{
		const ULONGLONG now = GetTickCount64();
		static ULONGLONG nextIdle = 0, nextMove = 0;
		static bool session = false;
		static uint32_t storyThread = 0;
		if (escortNumber.blip && now >= escortNumberUntil) Drop(escortNumber);
		if (!pending && !EscortAid::horse && HuntArea::watch < 0 &&
			(!g_markersReady || !g_markersVisible) && now < nextIdle && now < nextScan) return;
		nextIdle = now + 400;
		const bool online = NETWORK::NETWORK_IS_SESSION_ACTIVE() || NETWORK::NETWORK_IS_GAME_IN_PROGRESS();
		if (online || DLC2::GET_IS_LOADING_SCREEN_ACTIVE())
		{
			if (session || pending) Reset(online);
			if (online || !storyThread) g_markersVisible = false;
			if (online) storyThread = 0;
			session = false;
			nextScan = now + 400;
			return;
		}
		const Ped player = PLAYER::PLAYER_PED_ID();
		if (!ENTITY::DOES_ENTITY_EXIST(player) || ENTITY::IS_ENTITY_DEAD(player))
		{
			if (g_markersReady) ClearBlips();
			InterlockedExchange(&pending, 0);
			nextScan = now + 400;
			return;
		}
		if (HuntArea::watch >= 0 && now < nextScan &&
			HuntArea::Visit(HuntArea::watch, player, ENTITY::GET_ENTITY_COORDS(player, TRUE, TRUE))) nextScan = 0;
		if (!g_markersReady || now >= nextScan)
		{
			constexpr int mainStoryScript = 23 + 1;
			uint32_t current = 0;
			if (RdG(mainStoryScript, current) && current && current != 0xFFFFFFFFu &&
				current != storyThread && SCRIPT::IS_THREAD_ACTIVE(static_cast<int>(current), FALSE))
			{
				if (storyThread)
				{
					Reset(true);
					g_markersVisible = false;
				}
				storyThread = current;
			}
			constexpr int eastwardBound = 4;
			const int state = StoryMissionState(1835011, eastwardBound);
			if (state < 5)
			{
				if (g_markersReady) ClearBlips();
				if (state >= 0) g_markersVisible = false;
				InterlockedExchange(&pending, 0);
				nextScan = now + 400;
				return;
			}
		}
		session = true;
		if (!g_markersReady)
		{
			TEXTURE::REQUEST_STREAMED_TEXTURE_DICT("blips", FALSE);
			TEXTURE::REQUEST_STREAMED_TEXTURE_DICT("blips_mp", FALSE);
			nextScan = 0;
		}
		const bool scan = now >= nextScan;
		if (scan)
		{
			HuntArea::watch = -1;
			Scan(player);
			nextScan = now + (g_markersVisible ? 500 : 1200);
		}
		EscortAid::Tick(player);
		if (scan || (g_markersVisible && now >= nextMove))
		{
			nextMove = now + 80;
			for (auto &m : g_markers)
			{
				if (!m.target || !ENTITY::DOES_ENTITY_EXIST(m.target)) continue;
				if (ENTITY::IS_ENTITY_DEAD(m.target))
				{
					Drop(m);
					continue;
				}
				if (m.racePoint >= 0)
				{
					const Blip riderBlip = RADAR::GET_BLIP_FROM_ENTITY(m.target);
					if (riderBlip && riderBlip != m.blip && RADAR::DOES_BLIP_EXIST(riderBlip))
					{
						Drop(m);
						continue;
					}
				}
				const Vector3 p = ENTITY::GET_ENTITY_COORDS(m.target, TRUE, TRUE);
				Show(m, p.x, p.y, p.z);
			}
		}
		g_markersReady = true;
	}

	static void Tick()
	{
		if (!TryAcquireSRWLockExclusive(&markerLock)) return;
		Update();
		if (pending) ApplyToggle();
		RamHerbs::Tick();
		ReleaseSRWLockExclusive(&markerLock);
	}
}

namespace Braithwaite
{
	static constexpr uint32_t models[] = {
		joaat_hash("A_C_HORSE_TURKOMAN_DARKBAY"),
		joaat_hash("A_C_HORSE_ARABIAN_BLACK"),
		joaat_hash("A_C_HORSE_ARABIAN_WHITE")
	};

	static bool Allowed(uint32_t model)
	{
		for (auto id : models) if (model == id) return true;
		return shopModels.count(model) != 0;
	}

	static unordered_set<string> saved;
	static bool loaded = false;
	static constexpr DWORD keySize = 8 + 8 * 9;
	static constexpr DWORD rowSize = keySize + 11;
	static const DWORD start = kBrandOffset + DWORD(kBrandHeader.size());

	static bool Load()
	{
		if (loaded) return true;
		StallFile file(StallPath(), GENERIC_READ, OPEN_EXISTING);
		if (file.handle == INVALID_HANDLE_VALUE)
		{
			loaded = GetLastError() == ERROR_FILE_NOT_FOUND;
			return loaded;
		}
		LARGE_INTEGER size{};
		if (!GetFileSizeEx(file.handle, &size)) return false;
		if (size.QuadPart >= start)
		{
			string data;
			if (size.QuadPart - start > 8 * 1024 * 1024 || !file.read(kBrandOffset, DWORD(kBrandHeader.size()), data) ||
				data != kBrandHeader || !file.read(start, DWORD(size.QuadPart - start), data)) return false;
			for (size_t pos = 0; pos + rowSize <= data.size(); pos += rowSize)
			{
				string key = data.substr(pos, keySize);
				if (data.compare(pos + key.size(), 11, " " + HorseHex(StallCRC(key)) + "\r\n") == 0)
					saved.insert(key);
			}
		}
		loaded = true;
		return true;
	}

	static bool Remember(const string &key)
	{
		if (key.size() != keySize || g_donorMode || !LoadOnlineHorseMap()) return false;
		if (g_stallGeneration < 2 && !SaveStallRecords(g_stall, true)) return false;
		StallFile file(StallPath(), GENERIC_READ | GENERIC_WRITE, OPEN_EXISTING);
		LARGE_INTEGER size{};
		if (!GetFileSizeEx(file.handle, &size) || size.QuadPart < kBrandOffset ||
			size.QuadPart - start > 8 * 1024 * 1024 - rowSize) return false;
		string header;
		if (size.QuadPart < start)
		{
			if (!file.write(kBrandOffset, kBrandHeader)) return false;
			size.QuadPart = start;
		}
		else if (!file.read(kBrandOffset, DWORD(kBrandHeader.size()), header) || header != kBrandHeader) return false;
		const DWORD pos = start + DWORD(size.QuadPart - start) / rowSize * rowSize;
		if (!file.write(pos, key + " " + HorseHex(StallCRC(key)) + "\r\n")) return false;
		saved.insert(key);
		return true;
	}

	static constexpr int configFlags[] = {174, 186, 230};
	static constexpr int tuningFlags[] = {46, 48};

	struct Horse
	{
		ShopHorse entity;
		bool active;
		bool changedConfig[_countof(configFlags)] = {};
		bool changedTuning[_countof(tuningFlags)] = {};
		int courageBase = -1;
		DWORD applied = 0;
		unsigned retries = 0;
		HorseGuid bound{};
	};

	struct Observation
	{
		Ped ped = 0;
		HorseGuid id{}, character{};
	};
	static array<Observation, 5> previous{};

	static vector<Horse> horses;
	static Horse *Find(Ped ped, uint32_t model)
	{
		for (auto &h : horses)
			if (h.entity.ped == ped && h.entity.model == model) return &h;
		return nullptr;
	}

	static void Track(Ped horse, uint32_t model, bool active)
	{
		if (Find(horse, model)) return;
		horses.push_back({{horse, model}, active});
		if (active) horses.back().applied = GetTickCount();
	}

	static void ObserveMission()
	{
		uint32_t count = 0;
		if (!WorldMarkers::ScriptValue("grays2", 432, count) || count != _countof(models)) return;
		for (int i = 0; i < int(count); ++i)
		{
			uint32_t ped = 0;
			if (WorldMarkers::ScriptValue("grays2", 433 + i, ped) && ShopHorseExists({Ped(ped), models[i]}))
				Track(Ped(ped), models[i], false);
		}
	}

	static bool HasBrand(Ped horse)
	{
		return invoke<BOOL>(0x98082246107A6ACFull, horse, brand) != 0;
	}

	static void ApplyBrand(Ped horse)
	{
		PED::_0x1902C4CFCC5BE57C(horse, brand);
		PED::_0xCC8CA3E88256E58F(horse, FALSE, TRUE, TRUE, FALSE, FALSE);
	}

	static void ObserveTemporary()
	{
		const Ped ped = invoke<Ped>(0xD3F7445CEA2E5035ull, PLAYER::PLAYER_ID());
		if (!ped || !ENTITY::DOES_ENTITY_EXIST(ped) || ENTITY::IS_ENTITY_DEAD(ped)) return;
		const uint32_t model = ENTITY::GET_ENTITY_MODEL(ped);
		if (!Allowed(model)) return;
		if (Horse *h = Find(ped, model)) h->active = true;
		else if (PED::_0xA0BC8FAED8CFEB3C(ped) && HasBrand(ped)) Track(ped, model, true);
	}

	static void ObserveSlots()
	{
		SlotInfo slots[kSlots];
		if (!ReadOnlineSlots(slots)) { previous = {}; return; }
		SatchelTrimInventory inv;
		HorseGuid ids[5] = {};
		for (int i = 0; i < int(_countof(ids)); ++i)
		{
			auto &slot = slots[i];
			if (!slot.state) continue;
			const int donor = DonorOfPair(slot.breed, slot.model);
			if (donor >= 0 && g_map[donor].valid && g_map[donor].ownerSlot == i)
				slot.model = g_map[donor].realModel;
			if (Allowed(slot.model)) ids[i] = ReadHorseGuid(i, inv);
		}
		const auto character = HorseCharacter(inv);
		array<Observation, 5> current{};
		for (int i = 0; i < 5 && character != HorseGuid{}; ++i)
		{
			if (ids[i] == HorseGuid{} || count(ids, ids + 5, ids[i]) != 1) continue;
			const uint32_t model = slots[i].model;
			const Ped ped = SlotPed(i);
			if (!ShopHorseExists({ped, model}) || ENTITY::IS_ENTITY_DEAD(ped)) continue;
			current[i] = {ped, ids[i], character};
			if (previous[i].ped != ped || previous[i].id != ids[i] || previous[i].character != character) continue;
			Horse *h = Find(ped, model);
			if (h && h->bound == ids[i]) continue;
			string key = HorseHex(model);
			for (auto word : ids[i]) key += " " + HorseHex(word);
			for (auto word : character) key += " " + HorseHex(word);
			if (!saved.count(key))
			{
				if (!h && (!PED::_0xA0BC8FAED8CFEB3C(ped) || !HasBrand(ped))) continue;
				if (h && h->bound != HorseGuid{} && count(ids, ids + 5, h->bound)) continue;
				if (!Remember(key)) continue;
			}
			if (!h)
			{
				horses.push_back({{ped, model}, true});
				h = &horses.back();
			}
			h->active = true;
			h->bound = ids[i];
		}
		previous = current;
	}

	static void Maintain(Horse &h, DWORD now, bool restore)
	{
		const Ped ped = h.entity.ped;
		UpdateHorseCourage(ped, h.courageBase, restore);
		for (size_t i = 0; i < _countof(configFlags); ++i)
		{
			const int flag = configFlags[i];
			if (restore ? h.changedConfig[i] : !PED::GET_PED_CONFIG_FLAG(ped, flag, TRUE))
			{
				PED::SET_PED_CONFIG_FLAG(ped, flag, !restore);
				h.changedConfig[i] = !restore;
			}
		}
		for (size_t i = 0; i < _countof(tuningFlags); ++i)
		{
			const int param = tuningFlags[i];
			if (restore ? h.changedTuning[i] : !invoke<BOOL>(0x1C1993824A396603ull, ped, param))
			{
				invoke<Void>(0x9FF1E042FA597187ull, ped, param, !restore);
				h.changedTuning[i] = !restore;
			}
		}
		if (restore || !PED::_0xA0BC8FAED8CFEB3C(ped)) return;
		if (HasBrand(ped))
		{
			h.retries = 0;
			return;
		}
		if (h.applied && now - h.applied < (h.retries < 2 ? 1500u : 15000u)) return;
		ApplyBrand(ped);
		h.applied = now;
		++h.retries;
	}

	static void Reset()
	{
		previous = {};
		horses.clear();
		saved.clear();
		loaded = false;
	}

	static void Tick(StableShopFrame &stable)
	{
		if (!enabled && horses.empty()) return;
		if (DLC2::GET_IS_LOADING_SCREEN_ACTIVE() || NETWORK::NETWORK_IS_SESSION_ACTIVE() ||
			NETWORK::NETWORK_IS_GAME_IN_PROGRESS())
		{
			if (loaded || !horses.empty()) Reset();
			return;
		}
		static DWORD last = 0;
		const DWORD now = GetTickCount();
		if (now - last < 350) return;
		last = now;
		horses.erase(remove_if(horses.begin(), horses.end(), [](const Horse &h) {
			return !ShopHorseExists(h.entity) || ENTITY::IS_ENTITY_DEAD(h.entity.ped);
		}), horses.end());
		if (!enabled)
		{
			for (auto &h : horses) if (h.active) Maintain(h, now, true);
			Reset();
			return;
		}
		if (!PLAYER::IS_PLAYER_PLAYING(PLAYER::PLAYER_ID())) return;
		const bool mission = SCRIPT::_GET_NUMBER_OF_INSTANCES_OF_SCRIPT_WITH_NAME_HASH(joaat_hash("grays2")) == 1;
		if (mission) ObserveMission();
		const bool ready = Load();
		if (g_donorMode || stable.Active())
		{
			previous = {};
			for (auto &h : horses) h.applied = h.retries = 0;
			return;
		}
		if (!mission) ObserveTemporary();
		if (ready) ObserveSlots();
		if (!mission)
			for (auto &h : horses) if (h.active) Maintain(h, now, false);
	}
}
