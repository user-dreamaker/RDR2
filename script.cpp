#include "script.h"

#include <algorithm>
#include <array>
#include <vector>
#include <string>

#include <Psapi.h>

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
static void Satchel_CancelScan();
static bool Satchel_ReapScan();
static bool SniperHook_Initialize();
static void SniperHook_SetDisguised(bool disguised);
void SniperHook_Shutdown();

void OnlineHorses_Init();
namespace MangyBackup { static void Begin(); static void Tick(); }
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
void StoryHorseRename_Tick();
static void BountyFreeRoam_Tick();
static void NoForcedHolstering_Tick();
static void StableNpcCalm_Tick();
static void BlanketRemover_Tick(StableShopFrame &stable);
static void HorseRaces_Tick();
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

extern HMODULE g_hModule;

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
		break;
	case DLL_PROCESS_DETACH:
		if (!lpReserved)
		{
			Satchel_CancelScan();
			Satchel_ReapScan();
			Satchel_Restore();
			Gunsmith::Shutdown();
			Tailor::Shutdown();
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

extern int g_menuToggle;
extern int g_selectKey;
extern int g_backKey;
extern int g_upKey;
extern int g_downKey;
extern int g_rightKey;
extern int g_leftKey;
extern std::vector<int> g_menuExitKeys;

int g_menuToggle = 113;
int g_refreshKey = 0;
vector<int> g_menuExitKeys;
int g_selectKey  = 13;
int g_backKey    = 8;
int g_upKey      = 38;
int g_downKey    = 40;
int g_rightKey   = 39;
int g_leftKey    = 37;
extern int g_altF4;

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
static bool g_horseMangyBackup = false;
static bool g_stableUnlocker = false;
static bool g_horseRaces = false;

int g_perfectHorses = 1;
int g_perfectHorsesHealth = 6;
int g_perfectHorsesStamina = 6;
int g_perfectHorsesSpeed = 7;
int g_perfectHorsesAcceleration = 7;
int g_apocalypseVisuals = 1;

const int KEYS_SIZE = 255;

struct {
	DWORD time;
	BOOL isWithAlt;
	BOOL wasDownBefore;
	BOOL isUpNow;
	BOOL initialized;
} keyStates[KEYS_SIZE];

const int NOW_PERIOD = 100, MAX_DOWN = 5000;

void ProcessMarkerToggle();

void OnKeyboardMessage(DWORD key, WORD repeats, BYTE scanCode, BOOL isExtended, BOOL isWithAlt, BOOL wasDownBefore, BOOL isUpNow)
{
	if (key == VK_F4 && isWithAlt && !isUpNow && g_altF4)
	{
		ExitProcess(0);
	}
	if (key < KEYS_SIZE)
	{
		keyStates[key].time = GetTickCount();
		keyStates[key].isWithAlt = isWithAlt;
		keyStates[key].wasDownBefore = wasDownBefore;
		keyStates[key].isUpNow = isUpNow;
		keyStates[key].initialized = TRUE;
	}

	if (g_markerToggle != 0 && key == (DWORD)g_markerToggle && isUpNow)
		ProcessMarkerToggle();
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

struct ApocalypseHorseEntry
{
	string name;
	vector<DWORD> models;
	vector<string> requiredNames;

	bool MatchesModel(DWORD modelHash) const
	{
		for (DWORD model : models)
			if (model == modelHash) return true;
		return false;
	}
};
static vector<ApocalypseHorseEntry> g_apocalypseHorses;

struct PerfectHorseOriginalStats
{
	Ped horse;
	DWORD model;
	int baseRanks[4];
	int bonusRanks[4];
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
};

struct StableZone
{
	string name;
	bool isNpcMode;
	DWORD modelHash;
	string modelName;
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
	float x, y, z;
	int sprite;
};
static vector<MarkerEntry> g_markers;
static vector<Blip> g_markerBlips;
static bool g_markersCreated = false;
static bool g_markersVisible = false;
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

static bool ClearHorsesNearPoint(float x, float y, float radius)
{
	Ped playerPed = PLAYER::PLAYER_PED_ID();
	Ped mount = ENTITY::DOES_ENTITY_EXIST(playerPed) ? PED::GET_MOUNT(playerPed) : 0;
	int arr[256];
	int count = SafeWorldGetAllPeds(arr, 256);
	float r2 = radius * radius;
	for (int i = 0; i < count && i < 256; i++)
	{
		Ped p = (Ped)arr[i];
		if (p == 0 || !ENTITY::DOES_ENTITY_EXIST(p) || ENTITY::IS_ENTITY_DEAD(p)) continue;
		if (p == mount || PED::IS_PED_A_PLAYER(p)) continue;
		if (!PED::IS_PED_HUMAN(p) && !invoke<BOOL>(0x772A1969F649E902ull, ENTITY::GET_ENTITY_MODEL(p))) continue;
		Vector3 pos = ENTITY::GET_ENTITY_COORDS(p, TRUE, TRUE);
		float dx = pos.x - x, dy = pos.y - y;
		if (dx * dx + dy * dy > r2) continue;
		ENTITY::SET_ENTITY_AS_MISSION_ENTITY(p, TRUE, TRUE);
		ENTITY::DELETE_ENTITY(&p);
	}
	return true;
}

static const ApocalypseHorseEntry *FindApocalypseHorse(Ped horse, DWORD *resolvedModel = nullptr,
	DWORD *visibleModelOut = nullptr);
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
	bool hasOriginalStats = false;
	for (size_t i = 0; i < g_perfectHorseOriginalStats.size(); i++)
	{
		if (g_perfectHorseOriginalStats[i].horse == horse)
		{
			hasOriginalStats = g_perfectHorseOriginalStats[i].model == model;
			if (!hasOriginalStats) RestorePerfectHorseStats(horse);
			break;
		}
	}

	if (!hasOriginalStats)
	{
		PerfectHorseOriginalStats originalStats;
		originalStats.horse = horse;
		originalStats.model = model;
		for (int i = 0; i < 4; i++)
		{
			originalStats.baseRanks[i] = (int)ATTRIBUTE::_0x147149F2E909323C(horse, attributes[i]);
			originalStats.bonusRanks[i] = (int)ATTRIBUTE::_0x0EFA71F4B4330E04(horse, attributes[i]);
		}
		g_perfectHorseOriginalStats.push_back(originalStats);
	}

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
	WritePrivateProfileStringA("CheatLog", key, date.c_str(), iniPath.c_str());
}

static int GetStableAtPlayerPos()
{
	Ped playerPed = PLAYER::PLAYER_PED_ID();
	if (!ENTITY::DOES_ENTITY_EXIST(playerPed))
		return -1;
	Vector3 coords = ENTITY::GET_ENTITY_COORDS(playerPed, TRUE, TRUE);
	for (int i = 0; i < (int)g_stables.size(); i++)
	{
		auto &z = g_stables[i];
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
	return -1;
}

extern float MenuItemTitle_lineWidth;
extern float MenuItemDefault_lineWidth;
extern float MenuBase_menuTop;
extern float MenuBase_menuLeft;

float MenuItemTitle_lineWidth  = 0.32f;
float MenuItemDefault_lineWidth = 0.32f;
float MenuBase_menuTop         = 0.18f;
float MenuBase_menuLeft        = 0.66f;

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
	g_apocalypseVisuals = GetPrivateProfileIntA("ApocalypseHorses", "CustomVisuals", 1, iniPath.c_str());
	g_apocalypseHorses.clear();

	static const struct
	{
		const char *name;
		DWORD models[7];
		const char *nicknames[4];
	} apocalypseHorses[] = {
		{ "Death", { 0x7E4DF66E }, { "Death", "Death Horse", "Morte" } },
		{ "Famine", { 0xB57D0193, 0x9FA968B5, 0x88D6A59E, 0xF1430568, 0x3C0E4E87, 0x88828382, 0x2FD9844A },
			{ "Famine", "Famine Horse", "Fome", "Faminto" } },
		{ "Pestilence", { 0xC8DA3400, 0xF867D7E4 }, { "Pestilence", "Pestilence Horse", "Peste" } },
		{ "War", { 0xA52D4FC0, 0x9B099788 }, { "War", "War Horse", "Guerra" } },
	};

	for (const auto &horse : apocalypseHorses)
	{
		string horseKey = string(horse.name) + "Horse";
		char modelBuf[2048];
		GetPrivateProfileStringA("ApocalypseHorses", horseKey.c_str(), "*", modelBuf, sizeof(modelBuf), iniPath.c_str());

		ApocalypseHorseEntry entry;
		entry.name = horse.name;
		if (strcmp(modelBuf, "*") == 0)
		{
			for (DWORD model : horse.models)
				if (model != 0) entry.models.push_back(model);
		}
		else
		{
			stringstream modelStream(modelBuf);
			string modelToken;
			while (getline(modelStream, modelToken, '|'))
			{
				string modelStr = Trim(modelToken);
				size_t colon = modelStr.find(':');
				if (colon == string::npos || Trim(modelStr.substr(colon + 1)) != "1") continue;

				string hashStr = Trim(modelStr.substr(0, colon));
				char *end = nullptr;
				DWORD model = (DWORD)strtoul(hashStr.c_str(), &end, 0);
				if (model == 0 || *end != '\0' || entry.MatchesModel(model)) continue;
				for (DWORD allowedModel : horse.models)
					if (allowedModel == model) entry.models.push_back(model);
			}
		}

		for (const char *nickname : horse.nicknames)
			if (nickname) entry.requiredNames.push_back(nickname);
		if (!entry.models.empty()) g_apocalypseHorses.push_back(entry);
	}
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
	DWORD len = GetPrivateProfileSectionA("HorseCustomStats", buf, sizeof(buf), iniPath.c_str());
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
	return 0;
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

static void LoadConfig()
{
	string iniPath = GetIniPath();
	Satchel_LoadConfig(iniPath);
	g_gunsmithUnlocker = GetPrivateProfileIntA("Config", "Gunsmith_Unlocker", 0, iniPath.c_str()) == 1;
	g_tailorUnlocker = GetPrivateProfileIntA("Config", "Tailor_Unlocker", 0, iniPath.c_str()) == 1;
	g_horseMangyBackup = GetPrivateProfileIntA("Config", "Horse_Mangy_Backup", 0, iniPath.c_str()) == 1;
	g_stableUnlocker = GetPrivateProfileIntA("Config", "Stable_Unlocker", 0, iniPath.c_str()) == 1;
	g_horseRaces = GetPrivateProfileIntA("Config", "Random_Encounters|Horse_Races", 0, iniPath.c_str()) == 1;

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
		GetPrivateProfileStringA("CheatLog", key, "", buf, sizeof(buf), iniPath.c_str());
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
	g_startSpawns.clear();
	g_markers.clear();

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

			if (rawDisplayName.size() > 6 && rawDisplayName.compare(0, 6, "BREED_") == 0)
			{
				size_t parenOpen = rawDisplayName.find(" (");
				size_t parenClose = rawDisplayName.find(')', parenOpen);
				if (parenOpen != string::npos && parenClose != string::npos)
				{
					string breedKey = rawDisplayName.substr(6, parenOpen - 6);
					string genderKey = rawDisplayName.substr(parenOpen + 2, parenClose - parenOpen - 2);

					string breedLocalized = LocalizedBreedName(breedKey);
					string genderLocalized = LocalizedGenderName(genderKey);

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

			if (hasCoordMarker)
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
						zone.modelName = sectionName;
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
					zone.modelName = sectionName;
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
				zone.modelName = sectionName;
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

			size_t eq2 = rest.find('=');
			if (eq2 == string::npos) continue;
			string spriteStr = Trim(rest.substr(0, eq2));
			string coordStr = Trim(rest.substr(eq2 + 1));

			MarkerEntry marker;
			marker.name = name;
			marker.x = 0; marker.y = 0; marker.z = 0;
			marker.sprite = atoi(spriteStr.c_str());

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

			g_markers.push_back(marker);
			continue;
		}

		if (!currentStable) continue;

		size_t eq = line.find('=');
		if (eq == string::npos) continue;
		parseHorseLine(Trim(line.substr(0, eq)), Trim(line.substr(eq + 1)));
	}

	file.close();
}

void DrawText(float x, float y, char *str);
void DrawRect(float lineLeft, float lineTop, float lineWidth, float lineHeight, int r, int g, int b, int a);

class MenuBase;
class MenuController;

struct ColorRgba
{
	byte	r, g, b, a;
};

class MenuItemBase
{
	float		m_lineWidth;
	float		m_lineHeight;
	float		m_textLeft;
	ColorRgba	m_colorRect;
	ColorRgba	m_colorText;
	ColorRgba	m_colorRectActive;
	ColorRgba	m_colorTextActive;

	MenuBase *	m_menu;
protected:
	MenuItemBase(
		float lineWidth, float lineHeight, float textLeft,
		ColorRgba colorRect, ColorRgba colorText,
		ColorRgba colorRectActive = {}, ColorRgba colorTextActive = {})
		: m_lineWidth(lineWidth), m_lineHeight(lineHeight), m_textLeft(textLeft),
			m_colorRect(colorRect), m_colorText(colorText),
			m_colorRectActive(colorRectActive), m_colorTextActive(colorTextActive),
			m_menu(nullptr)	{}
	void WaitAndDraw(int ms);
	void SetStatusText(std::string text, int ms = 2500);
public:
	virtual ~MenuItemBase() {}

	virtual void OnDraw(float lineTop, float lineLeft, bool active);
	virtual	void OnSelect() {}
	virtual bool IsSelectable() { return true; }
	virtual	std::string GetCaption() { return ""; }

	float GetLineWidth()  { return m_lineWidth;  }
	float GetLineHeight() { return m_lineHeight; }

	ColorRgba GetColorRect() { return m_colorRect; }
	ColorRgba GetColorText() { return m_colorText; }

	ColorRgba GetColorRectActive() { return m_colorRectActive; }
	ColorRgba GetColorTextActive() { return m_colorTextActive; }

	void SetMenu(MenuBase *menu) { m_menu = menu; };
	MenuBase *GetMenu() { return m_menu; };
};

const float
	MenuItemTitle_lineHeight = 0.06f,
	MenuItemTitle_textLeft	 = 0.01f;
extern float MenuItemTitle_lineWidth;

const ColorRgba
	MenuItemTitle_colorRect { 0, 0, 0, 255 },
	MenuItemTitle_colorText { 255, 255, 255, 255 };

class MenuItemTitle : public MenuItemBase
{
	std::string		m_caption;
public:
	MenuItemTitle(std::string caption)
		: MenuItemBase(
				MenuItemTitle_lineWidth, MenuItemTitle_lineHeight, MenuItemTitle_textLeft,
				MenuItemTitle_colorRect, MenuItemTitle_colorText
		  ),
		  m_caption(caption) {}
	virtual	std::string GetCaption() { return m_caption; }
};

const float
	MenuItemDefault_lineHeight	= 0.05f,
	MenuItemDefault_textLeft	= 0.01f;
extern float MenuItemDefault_lineWidth;

const ColorRgba
	MenuItemDefault_colorRect			{ 60, 60, 60, 180 },
	MenuItemDefault_colorText			{ 255, 255, 255, 150 },
	MenuItemDefault_colorRectActive		{ 140, 140, 140, 220 },
	MenuItemDefault_colorTextActive		{ 0, 0, 0, 200 };

class MenuItemDefault : public MenuItemBase
{
	std::string		m_caption;
public:
	MenuItemDefault(std::string caption)
		: MenuItemBase(
			MenuItemDefault_lineWidth, MenuItemDefault_lineHeight, MenuItemDefault_textLeft,
			MenuItemDefault_colorRect, MenuItemDefault_colorText, MenuItemDefault_colorRectActive, MenuItemDefault_colorTextActive
		  ),
		  m_caption(caption) {}
	virtual	std::string GetCaption() { return m_caption; }
};

const int
	MenuBase_linesPerScreen = 10;

extern float MenuBase_menuTop;
extern float MenuBase_menuLeft;
const float MenuBase_lineOverlap = 1.0f / 40.0f;

class MenuBase
{
	MenuItemTitle *				m_itemTitle;
	std::vector<MenuItemBase *>	m_items;

	int m_activeItemIndex = 0;
	bool m_waitForSelectRelease = false;
	void MoveSelection(int direction);

	MenuController *			m_controller;
public:
	MenuBase(MenuItemTitle *itemTitle)
		: m_itemTitle(itemTitle),
		  m_controller(nullptr) {}
	~MenuBase()
	{
		delete m_itemTitle;
		for (auto *item : m_items)
			delete item;
	}
	void AddItem(MenuItemBase *item) { item->SetMenu(this); m_items.push_back(item); }
	int GetActiveItemIndex() const { return m_activeItemIndex; }
	void OnDraw();
	int OnInput();
	void SetController(MenuController *controller) { m_controller = controller; }
	MenuController *GetController() { return m_controller; }
};

struct MenuInputButtonState
{
	bool a, b, up, down, l, r;
};

extern int g_menuToggle;
extern int g_selectKey;
extern int g_backKey;
extern int g_upKey;
extern int g_downKey;
extern int g_rightKey;
extern int g_leftKey;
extern std::vector<int> g_menuExitKeys;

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

	std::string	m_statusText;
	DWORD	m_statusTextMaxTicks;

	void InputWait(int ms)		{	m_inputTurnOnTime = GetTickCount() + ms; }
	bool InputIsOnWait()		{	return m_inputTurnOnTime > GetTickCount(); }
	MenuBase *GetActiveMenu()	{	return m_menuStack.size() ? m_menuStack[m_menuStack.size() - 1] : nullptr; }
	void DrawStatusText();
	void OnDraw()
	{
		if (auto menu = GetActiveMenu())
			menu->OnDraw();
		DrawStatusText();
	}
	void OnInput()
	{
		if (InputIsOnWait())
			return;
		if (auto menu = GetActiveMenu())
			if (int waitTime = menu->OnInput())
				InputWait(waitTime);
	}
public:
	MenuController()
		: m_inputTurnOnTime(0), m_statusTextMaxTicks(0) {}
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
	void SetStatusText(std::string text, int ms) { m_statusText = text, m_statusTextMaxTicks = GetTickCount() + ms; }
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

static void FadeAndSpawn(const function<void()> &spawnFunc, const function<void()> &onReveal)
{
	DWORD start = GetTickCount();
	const int fadeInMs = 1500;
	const int holdMs = 2000;
	const int fadeOutMs = 1500;
	bool spawned = false;
	bool revealed = false;

	while (true)
	{
		DWORD elapsed = GetTickCount() - start;
		if (elapsed >= (DWORD)(fadeInMs + holdMs + fadeOutMs)) break;

		int alpha;
		if (elapsed < (DWORD)fadeInMs)
			alpha = (int)(255.0f * elapsed / fadeInMs);
		else if (elapsed < (DWORD)(fadeInMs + holdMs))
			alpha = 255;
		else
		{
			float t = (float)(elapsed - fadeInMs - holdMs) / fadeOutMs;
			alpha = (int)(255.0f * (1.0f - t));
		}
		if (alpha < 0) alpha = 0;
		if (alpha > 255) alpha = 255;

		if (!spawned && elapsed >= (DWORD)fadeInMs)
		{
			spawned = true;
			spawnFunc();
		}

		if (!revealed && elapsed >= (DWORD)(fadeInMs + holdMs))
		{
			revealed = true;
			onReveal();
		}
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

class MenuItemHorseRustlerTitle : public MenuItemTitle
{
public:
	MenuItemHorseRustlerTitle(string title) : MenuItemTitle(title) {}

	virtual void OnDraw(float lineTop, float lineLeft, bool active)
	{
		float lw = GetLineWidth();
		float lh = GetLineHeight();
		ColorRgba rectColor = GetColorRect();
		DrawRect(lineLeft, lineTop, lw, lh, rectColor.r, rectColor.g, rectColor.b, rectColor.a);

		ColorRgba textColor = GetColorText();

		UI::SET_TEXT_SCALE(0.0, 0.30f);
		UI::SET_TEXT_COLOR_RGBA(textColor.r, textColor.g, textColor.b, textColor.a);
		UI::SET_TEXT_DROPSHADOW(0, 0, 0, 0, 0);
		UI::SET_TEXT_CENTRE(0);
		DrawText(lineLeft + 0.015f, lineTop + lh / 4.5f, const_cast<char *>(GetCaption().c_str()));

		char cashBuf[48];
		{
			const int cash = ShopCashBalance();
			if (cash < 0)
				sprintf_s(cashBuf, "--");
			else if (cash > 999999999)
				sprintf_s(cashBuf, "$9999999,99+");
			else
				sprintf_s(cashBuf, "$%d,%02d", cash / 100, cash % 100);
		}
		UI::SET_TEXT_SCALE(0.0, 0.30f);
		UI::SET_TEXT_COLOR_RGBA(textColor.r, textColor.g, textColor.b, textColor.a);
		UI::SET_TEXT_DROPSHADOW(0, 0, 0, 0, 0);
		UI::SET_TEXT_CENTRE(0);
		DrawText(lineLeft + lw - strlen(cashBuf) * 0.005f - 0.015f, lineTop + lh / 4.5f, cashBuf);
	}
};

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
			if (mount != horse.ped && !ENTITY::IS_ENTITY_DEAD(horse.ped) && dx * dx + dy * dy < 10000.0f)
			{
				++i;
				continue;
			}
			Ped release = horse.ped;
			ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&release);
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

class MenuItemHorseSpawn : public MenuItemDefault
{
	string m_model;
	int m_price;
	string m_displayName;
	string m_priceDisplay;
	float m_spawnX, m_spawnY, m_spawnZ;
	bool m_hasSpawnPos;
	int m_gender;

	virtual void OnDraw(float lineTop, float lineLeft, bool active)
	{
		ColorRgba rectColor = active ? GetColorRectActive() : GetColorRect();
		float lw = GetLineWidth();
		float lh = GetLineHeight();
		DrawRect(lineLeft, lineTop, lw, lh, rectColor.r, rectColor.g, rectColor.b, rectColor.a);

		ColorRgba textColor = active ? GetColorTextActive() : GetColorText();
		float textY = lineTop + lh / 4.5f;

		UI::SET_TEXT_SCALE(0.0, 0.28f);
		UI::SET_TEXT_COLOR_RGBA(textColor.r, textColor.g, textColor.b, textColor.a);
		UI::SET_TEXT_DROPSHADOW(0, 0, 0, 0, 0);
		UI::SET_TEXT_CENTRE(0);
		DrawText(lineLeft + 0.015f, textY, const_cast<char *>(m_displayName.c_str()));

		UI::SET_TEXT_SCALE(0.0, 0.28f);
		UI::SET_TEXT_COLOR_RGBA(textColor.r, textColor.g, textColor.b, textColor.a);
		UI::SET_TEXT_DROPSHADOW(0, 0, 0, 0, 0);
		UI::SET_TEXT_CENTRE(1);
		DrawText(lineLeft + lw - 0.025f, textY, const_cast<char *>(m_priceDisplay.c_str()));
	}

	virtual void OnSelect()
	{
		if (!ShopCanAfford(m_price)) return;

		Ped playerPed = PLAYER::PLAYER_PED_ID();
		if (!ENTITY::DOES_ENTITY_EXIST(playerPed))
		{
			SetStatusText("Player ped not available");
			return;
		}

		DWORD model = GAMEPLAY::GET_HASH_KEY(const_cast<char *>(m_model.c_str()));
		if (!STREAMING::IS_MODEL_IN_CDIMAGE(model) || !STREAMING::IS_MODEL_VALID(model))
		{
			SetStatusText("Invalid model: " + m_model);
			return;
		}

		STREAMING::REQUEST_MODEL(model, FALSE);
		int tries = 0;
		while (!STREAMING::HAS_MODEL_LOADED(model))
		{
			WaitAndDraw(0);
			tries++;
			if (tries > 500)
			{
				STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(model);
				SetStatusText("Model load timeout");
				return;
			}
		}

		Vector3 coords;
		if (m_hasSpawnPos)
			coords = { m_spawnX, m_spawnY, m_spawnZ };
		else
			coords = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(
				playerPed, 0.0, 3.0, -0.3);

		if (!ShopCanAfford(m_price))
		{
			STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(model);
			return;
		}
		STREAMING::REQUEST_COLLISION_AT_COORD(coords.x, coords.y, coords.z);
		if (auto ctrl = GetMenu()->GetController()) ctrl->PopMenu();

		ShopHorse delivery = {0, model};
		bool paymentAttempted = false, paid = false;
		FadeAndSpawn([this, model, &coords, &delivery]()
		{
			if (!ShopCanAfford(m_price)) return;
			if (m_hasSpawnPos)
				ClearHorsesNearPoint(coords.x, coords.y, 2.0f);
			float groundZ = 0.0f;
			if (GAMEPLAY::GET_GROUND_Z_FOR_3D_COORD(coords.x, coords.y, coords.z + 1.0f, &groundZ, TRUE))
				coords.z = groundZ;

			Ped horse = PED::CREATE_PED(model, coords.x, coords.y, coords.z,
				static_cast<float>(rand() % 360), FALSE, TRUE, FALSE, FALSE);
			delivery.ped = horse;
			if (horse && ENTITY::DOES_ENTITY_EXIST(horse))
			{
				ENTITY::SET_ENTITY_AS_MISSION_ENTITY(horse, TRUE, FALSE);
				PED::SET_PED_VISIBLE(horse, TRUE);
				ENTITY::SET_ENTITY_VISIBLE(horse, TRUE);
				ENTITY::_0x9587913B9E772D29(horse, TRUE);
				int genderToApply = m_gender;
				if (genderToApply == -2)
					genderToApply = (int)(GetTickCount64() & 1);
				if (genderToApply >= 0)
				{
					invoke<Void>(0x5653AB26C82938CF, horse, 0xA28B, (float)(genderToApply == 1 ? 0.0 : 1.0));
				}
				invoke<Void>(0xCC8CA3E88256E58F, horse, false, true, true, false, false);
				ApplyPerfectHorseStats(horse);
				AI::TASK_STAND_STILL(horse, 60000);
			}
		}, [&]()
		{
			if (!ShopHorseDelivered(delivery, coords)) return;
			paymentAttempted = true;
			paid = ShopTakePayment(m_price);
		});
		STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(model);

		const bool delivered = ShopHorseDelivered(delivery, coords);
		if (delivered && !paymentAttempted)
			paid = ShopTakePayment(m_price);
		if (delivered && paid)
		{
			g_shopHorses.push_back(delivery);
			return;
		}
		if (paid && m_price > 0)
			invoke<BOOL>(0xBC3422DC91667621ull, m_price, Joaat("ADD_REASON_DEFAULT"));
		if (ShopHorseExists(delivery) && PED::GET_MOUNT(playerPed) != delivery.ped)
			PED::DELETE_PED(&delivery.ped);
	}

public:
	MenuItemHorseSpawn(string caption, string model, int price,
		string displayName, string priceDisplay, int gender = -1,
		float spawnX = 0, float spawnY = 0, float spawnZ = 0, bool hasSpawnPos = false)
		: MenuItemDefault(caption),
			m_model(model), m_price(price), m_displayName(displayName), m_priceDisplay(priceDisplay),
			m_gender(gender),
			m_spawnX(spawnX), m_spawnY(spawnY), m_spawnZ(spawnZ), m_hasSpawnPos(hasSpawnPos) {}
};

static bool g_menuWidthCalculated = false;
static void CalculateMenuWidth();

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

class MenuItemTonic : public MenuItemDefault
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
		: MenuItemDefault(""), m_itemHash(item.itemHash), m_price(item.price),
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

	void OnDraw(float lineTop, float lineLeft, bool active) override
	{
		const bool available = IsSelectable();
		active = active && available;
		ColorRgba rectColor = active ? GetColorRectActive() : GetColorRect();
		float lw = GetLineWidth();
		float lh = GetLineHeight();
		DrawRect(lineLeft, lineTop, lw, lh, rectColor.r, rectColor.g, rectColor.b, rectColor.a);

		ColorRgba textColor = active ? GetColorTextActive() : GetColorText();
		if (!available)
			textColor = m_state == TonicState::NoMoney ? ColorRgba{235, 115, 110, 230} : ColorRgba{139, 139, 139, 205};
		float textY = lineTop + lh / 4.5f;

		UI::SET_TEXT_SCALE(0.0, 0.28f);
		UI::SET_TEXT_COLOR_RGBA(textColor.r, textColor.g, textColor.b, textColor.a);
		UI::SET_TEXT_DROPSHADOW(0, 0, 0, 0, 0);
		UI::SET_TEXT_CENTRE(0);
		DrawText(lineLeft + 0.015f, textY, const_cast<char *>(m_displayName.c_str()));

		UI::SET_TEXT_SCALE(0.0, 0.28f);
		UI::SET_TEXT_COLOR_RGBA(textColor.r, textColor.g, textColor.b, textColor.a);
		UI::SET_TEXT_DROPSHADOW(0, 0, 0, 0, 0);
		UI::SET_TEXT_CENTRE(1);
		DrawText(lineLeft + lw - 0.025f, textY, const_cast<char *>(m_priceDisplay.c_str()));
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
	if (!g_menuWidthCalculated)
		CalculateMenuWidth();

	auto menu = new MenuBase(new MenuItemHorseRustlerTitle(LocalizedMenuTitle("BUY_DRINK", "Tonics")));
	controller->RegisterMenu(menu);

	for (size_t i = 0; i < g_tonics.size(); i++)
	{
		auto &t = g_tonics[i];
		if (!t.enabled) continue;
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

static void CalculateMenuWidth()
{
	size_t maxNameLen = 0;
	for (size_t s = 0; s < g_stables.size(); s++)
	{
		for (size_t i = 0; i < g_stables[s].horses.size(); i++)
		{
			size_t total = g_stables[s].horses[i].displayName.length()
				+ g_stables[s].horses[i].priceDisplay.length()
				+ 2;
			if (total > maxNameLen) maxNameLen = total;
		}
	}
	for (size_t i = 0; i < g_tonics.size(); i++)
	{
		if (!g_tonics[i].enabled) continue;
		size_t total = g_tonics[i].displayName.length()
			+ g_tonics[i].priceDisplay.length()
			+ 2;
		if (total > maxNameLen) maxNameLen = total;
	}
	if (maxNameLen < 20) maxNameLen = 20;
	float width = maxNameLen * 0.0055f + 0.04f;
	if (width < 0.22f) width = 0.22f;
	if (width > 0.44f) width = 0.44f;

	MenuItemTitle_lineWidth = width;
	MenuItemDefault_lineWidth = width;
	MenuBase_menuLeft = 1.0f - width - 0.02f;
	g_menuWidthCalculated = true;
}

static MenuBase *CreateHorseMenu(MenuController *controller, int stableIdx)
{
	if (stableIdx < 0 || stableIdx >= (int)g_stables.size())
		stableIdx = 0;

	if (!g_menuWidthCalculated)
		CalculateMenuWidth();

	auto &stable = g_stables[stableIdx];
	auto menu = new MenuBase(new MenuItemHorseRustlerTitle(stable.name));
	controller->RegisterMenu(menu);

	for (size_t i = 0; i < stable.horses.size(); i++)
	{
		auto &h = stable.horses[i];
		menu->AddItem(new MenuItemHorseSpawn("", h.model, h.price, h.displayName, h.priceDisplay, h.gender,
			stable.spawnX, stable.spawnY, stable.spawnZ, stable.hasSpawnPos));
	}

	return menu;
}

static void ClearMarkerBlips()
{
	for (size_t i = 0; i < g_markerBlips.size(); i++)
	{
		if (RADAR::DOES_BLIP_EXIST(g_markerBlips[i]))
		{
			Blip b = g_markerBlips[i];
			RADAR::REMOVE_BLIP(&b);
		}
	}
	g_markerBlips.clear();
}

static void CreateMarkerBlips()
{
	ClearMarkerBlips();
	if (g_markers.empty()) return;

	TEXTURE::REQUEST_STREAMED_TEXTURE_DICT("blips", FALSE);
	TEXTURE::REQUEST_STREAMED_TEXTURE_DICT("blips_mp", FALSE);

	for (int w = 0; w < 50; w++)
	{
		if (TEXTURE::HAS_STREAMED_TEXTURE_DICT_LOADED("blips") &&
			TEXTURE::HAS_STREAMED_TEXTURE_DICT_LOADED("blips_mp"))
			break;
		WAIT(0);
	}

	Hash blipStyleHash = 0x63351D54;

	for (size_t i = 0; i < g_markers.size(); i++)
	{
		auto &m = g_markers[i];
		Blip blip = invoke<Blip>(0x554D9D53F696D002, blipStyleHash, m.x, m.y, m.z);
		if (blip != 0)
		{
			RADAR::SET_BLIP_SCALE(blip, 0.8f);

			int spriteId = m.sprite;
			if (spriteId == 0) spriteId = 960467426;
			RADAR::SET_BLIP_SPRITE(blip, spriteId, TRUE);

			if (!m.name.empty())
			{
				Any *namePtr = reinterpret_cast<Any*>(const_cast<char*>(m.name.c_str()));
				RADAR::_0x9CB1A1623062F402(blip, namePtr);
			}
			g_markerBlips.push_back(blip);
		}
	}
}

static void SetMarkerBlipsVisible(bool visible)
{
	for (size_t i = 0; i < g_markerBlips.size() && i < g_markers.size(); i++)
	{
		if (!RADAR::DOES_BLIP_EXIST(g_markerBlips[i])) continue;
		if (visible)
			RADAR::SET_BLIP_COORDS(g_markerBlips[i], g_markers[i].x, g_markers[i].y, g_markers[i].z);
		else
			RADAR::SET_BLIP_COORDS(g_markerBlips[i], -9999.0f, -9999.0f, 0.0f);
	}
}

void ProcessMarkerToggle()
{
	if (!g_markersCreated) return;
	g_markersVisible = !g_markersVisible;
	SetMarkerBlipsVisible(g_markersVisible);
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

	if (pressed(VK_BACK) && g_kbLen > 0)
		g_kbBuffer[--g_kbLen] = '\0';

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
	LoadConfig();
	MangyBackup::Begin();

	OnlineHorses_Init();

	bool prevFreeRoam = (g_clear_All_Bounties_and_Lockdown_Areas != 0);
	if (prevFreeRoam)
		SniperHook_Initialize();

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
				ClearMarkerBlips();

				LoadConfig();
				bankProximity = {};
				outfitProximity = {};

				g_menuWidthCalculated = false;
				g_spawnsDone = false;
				g_markersCreated = false;
				g_markersVisible = false;

				bool curFreeRoam = (g_clear_All_Bounties_and_Lockdown_Areas != 0);
				if (curFreeRoam && !prevFreeRoam)
					SniperHook_Initialize();
				else if (!curFreeRoam && prevFreeRoam)
					SniperHook_Shutdown();
				prevFreeRoam = curFreeRoam;
			}
			refreshHeld = refreshDown;
		}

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

				if (action == PhraseAction::Submit && FindTypedPhrase(g_outfitPhrases) >= 0)
				{
					UnlockAllOutfits();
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
				int stableIdx = GetStableAtPlayerPos();
				if (stableIdx >= 0)
				{
					g_activeStableIndex = stableIdx;
					MenuInput::MenuInputBeep();
					auto menu = CreateHorseMenu(menuController, stableIdx);
					menuController->PushMenu(menu);
				}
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

		{
			if (worldReady && !g_markersCreated && !g_markers.empty())
			{
				CreateMarkerBlips();
				g_markersCreated = true;
				g_markersVisible = false;
				SetMarkerBlipsVisible(false);
			}
			if (!worldReady)
			{
				ClearMarkerBlips();
				g_markersCreated = false;
				g_markersVisible = false;
			}
		}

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

		BountyFreeRoam_Tick();
		NoForcedHolstering_Tick();
		StableNpcCalm_Tick();

		if (g_fog_of_War != 0)
			RADAR::_SET_MINIMAP_REVEALED(TRUE);

		{
			Ped playerPed = PLAYER::PLAYER_PED_ID();
			if (ENTITY::DOES_ENTITY_EXIST(playerPed))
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
		BlanketRemover_Tick(stable);
		StoryHorseRename_Tick();
		Satchel_Tick(stable);
		Gunsmith::Tick();
		Tailor::Tick();
		StableUnlocker::Tick();
		BlackwaterShops::Tick();
		HorseRaces_Tick();

		WAIT(0);
	}
}

static void DrawPhraseKeyboard()
{
	GRAPHICS::DRAW_RECT(0.5f, 0.295f, 0.40f, 0.05f, 200, 20, 20, 200, FALSE, FALSE);
	GRAPHICS::DRAW_RECT(0.5f, 0.345f, 0.40f, 0.05f, 20, 20, 20, 200, FALSE, FALSE);

	UI::SET_TEXT_SCALE(0.0, 0.32f);
	UI::SET_TEXT_COLOR_RGBA(255, 255, 255, 255);
	UI::SET_TEXT_DROPSHADOW(0, 0, 0, 0, 0);
	UI::SET_TEXT_CENTRE(1);
	DrawText(0.5f, 0.29f, "ENTER CHEAT");

	char kbLine[256];
	sprintf_s(kbLine, "%s_", g_kbBuffer);
	UI::SET_TEXT_SCALE(0.0, 0.32f);
	UI::SET_TEXT_COLOR_RGBA(255, 255, 255, 255);
	UI::SET_TEXT_DROPSHADOW(0, 0, 0, 0, 0);
	UI::SET_TEXT_CENTRE(1);
	DrawText(0.5f, 0.34f, kbLine);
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

	if (!havePed) return;
	s_wasActive = true;

	Vector3 lawPos = ENTITY::GET_ENTITY_COORDS(ped, TRUE, TRUE);
	UpdateLawBlips(ped, lawPos);

	DWORD now = GetTickCount();

	bool maskedNow = IsFaceCovered(ped);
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

	hook->target = target;
	hook->detour = detour;
	hook->active = false;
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
		ctx->m_ReturnValue = (void*)0;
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

#include <cstdint>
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

static void HorseRaces_Tick()
{
	if (!g_horseRaces) return;
	static ULONGLONG nextCheck = 0;
	const ULONGLONG now = GetTickCount64();
	if (now < nextCheck) return;
	nextCheck = now + 500;

	if (NETWORK::NETWORK_IS_SESSION_ACTIVE() || NETWORK::NETWORK_IS_GAME_IN_PROGRESS()) return;
	const Player player = PLAYER::PLAYER_ID();
	const Ped ped = PLAYER::PLAYER_PED_ID();
	if (!ENTITY::DOES_ENTITY_EXIST(ped)) return;
	const int hour = TIME::GET_CLOCK_HOURS();
	constexpr int table = 1310750, raceId = 27, race = table + 1 + raceId * 111;
	constexpr int coords = table + 13358, slots = table + 13321, pending = 1327479;
	constexpr int history = 17504 + 42 + 1 + raceId * 8;
	constexpr uint32_t none = 0xFFFFFFFFu;
	constexpr int32_t maxCooldown = 36000;
	uint32_t remaining = 0;
	static int previousClock = -1;
	static int32_t previousCooldown = 0, pendingClockLimit = -1;
	static uint32_t previousHistoryState = 0;
	static Ped previousClockPed = 0;
	static ULONGLONG previousClockSample = 0;
	bool validCooldown = false;
	if (RdG(history + 4, remaining) && static_cast<int32_t>(remaining) > 0)
	{
		auto matches = [](int index, uint32_t expected) {
			uint32_t value = 0;
			return RdG(index, value) && value == expected;
		};
		char scriptName[32] = {};
		uint32_t historyState = 0;
		if (matches(1572887 + 12, none) && matches(table, 120) && matches(coords, 892) &&
			matches(slots, 4) && matches(race + 2, 3) && matches(race + 37, 11) &&
			matches(race + 38, 8192) && matches(race + 44, 0x430C0000u) && matches(race + 62, 5400) &&
			Satchel_Read(reinterpret_cast<uintptr_t>(getGlobalPtr(race + 40)), scriptName, sizeof(scriptName)) &&
			memcmp(scriptName, "beat_horse_race", sizeof("beat_horse_race")) == 0 &&
			matches(history + 6, 0) && matches(history + 7, 1) &&
			RdG(history + 5, historyState) && historyState >= 1 && historyState < 7 &&
			SCRIPT::_GET_NUMBER_OF_INSTANCES_OF_SCRIPT_WITH_NAME_HASH(Joaat("medium_update")) == 1 &&
			SCRIPT::_GET_NUMBER_OF_INSTANCES_OF_SCRIPT_WITH_NAME_HASH(Joaat("beat_horse_race")) == 0 &&
			matches(race + 48, 0))
		{
			validCooldown = true;
			const int day = TIME::GET_CLOCK_DAY_OF_WEEK();
			const int minute = TIME::GET_CLOCK_MINUTES();
			const int second = TIME::GET_CLOCK_SECONDS();
			const bool validClock = day >= 0 && day < 7 && hour >= 0 && hour < 24 &&
				minute >= 0 && minute < 60 && second >= 0 && second < 60;
			const int clock = validClock ? day * 86400 + hour * 3600 + minute * 60 + second : -1;
			int32_t current = static_cast<int32_t>(remaining);
			const bool continuous = validClock && previousClock >= 0 &&
				previousClockPed == ped && previousHistoryState == historyState &&
				now - previousClockSample <= 10000 && current <= previousCooldown;
			if (!continuous) pendingClockLimit = -1;
			else
			{
				int elapsed = clock - previousClock;
				if (elapsed < -5 * 86400) elapsed += 7 * 86400;
				if (elapsed < -300 || elapsed > 2 * 86400) pendingClockLimit = -1;
				else
				{
					if (pendingClockLimit >= 0)
						pendingClockLimit = (std::max<int32_t>)(0, pendingClockLimit - (previousCooldown - current));
					if (elapsed > 300)
					{
						const int32_t limit = (std::max<int32_t>)(0, (std::min)(previousCooldown, maxCooldown) - elapsed);
						pendingClockLimit = pendingClockLimit < 0 ? limit : (std::min)(pendingClockLimit, limit);
					}
				}
			}
			int32_t target = (std::min)(current, maxCooldown);
			if (pendingClockLimit >= 0) target = (std::min)(target, pendingClockLimit);
			if (PLAYER::IS_PLAYER_PLAYING(player) && !GAMEPLAY::GET_MISSION_FLAG() &&
				matches(history + 4, remaining))
			{
				if (target == current || WrG(history + 4, static_cast<uint32_t>(target)))
				{
					current = target;
					pendingClockLimit = -1;
				}
			}
			previousClock = clock;
			previousClockPed = ped;
			previousHistoryState = historyState;
			previousClockSample = now;
			previousCooldown = current;
		}
	}
	if (!validCooldown)
	{
		previousClock = -1;
		pendingClockLimit = -1;
	}

	static const float points[11][3] = {
		{1908.322f, -1583.275f, 42.6331f}, {-1738.734f, 391.4279f, 108.8374f},
		{-1130.605f, 460.2371f, 56.677f}, {-1731.106f, -832.389f, 97.45f},
		{-1555.696f, 153.446f, 104.902f}, {703.0021f, 1421.519f, 177.4066f},
		{1481.706f, 1013.085f, 167.6041f}, {2159.43f, 444.6013f, 83.4389f},
		{1688.494f, -1617.637f, 52.7785f}, {1548.366f, -1415.864f, 61.3286f},
		{860.2926f, -890.3083f, 51.4971f}
	};
	const Vector3 pos = ENTITY::GET_ENTITY_COORDS(ped, TRUE, TRUE);
	static Vector3 previousPos = {};
	static ULONGLONG previousSample = 0;
	const float stepX = pos.x - previousPos.x, stepY = pos.y - previousPos.y;
	const float step2 = stepX * stepX + stepY * stepY;
	const bool validStep = previousSample != 0 && now - previousSample <= 3000 && step2 <= 80.0f * 80.0f;
	const Vector3 lastPos = previousPos;
	previousPos = pos;
	previousSample = now;
	int closest = -1;
	float distance2 = 350.0f * 350.0f;
	static bool requested[11] = {};
	for (int i = 0; i < 11; ++i)
	{
		const float dx = pos.x - points[i][0], dy = pos.y - points[i][1];
		const float d2 = dx * dx + dy * dy;
		if (d2 <= distance2) { closest = i; distance2 = d2; }
		if (d2 > 350.0f * 350.0f) requested[i] = false;
	}
	if (closest < 0) return;

	if (hour < 6 || hour >= 20) return;
	if (!PLAYER::IS_PLAYER_PLAYING(player) || PED::IS_PED_INJURED(ped) ||
		!PED::IS_PED_ON_MOUNT(ped) || PED::IS_PED_IN_COMBAT(ped, 0) || !CAM::IS_SCREEN_FADED_IN() ||
		!PLAYER::IS_PLAYER_CONTROL_ON(player) || PLAYER::GET_PLAYER_WANTED_LEVEL(player) != 0 || GAMEPLAY::GET_MISSION_FLAG())
		return;
	if (SCRIPT::_GET_NUMBER_OF_INSTANCES_OF_SCRIPT_WITH_NAME_HASH(Joaat("beat_horse_race")) != 0)
		return;
	if (distance2 < 60.0f * 60.0f || distance2 > 240.0f * 240.0f)
		return;
	const float oldDx = lastPos.x - points[closest][0], oldDy = lastPos.y - points[closest][1];
	const float oldDistance2 = oldDx * oldDx + oldDy * oldDy;
	if (!validStep || sqrtf(oldDistance2) - sqrtf(distance2) < 0.2f)
		return;
	if (requested[closest]) return;
	auto is = [](int index, uint32_t expected) {
		uint32_t value = 0;
		return RdG(index, value) && value == expected;
	};
	char name[32] = {};
	if (!is(1572887 + 12, none) || !is(table, 120) || !is(coords, 892) || !is(slots, 4) ||
		!is(race + 2, 3) || !is(race + 37, 11) || !is(race + 38, 8192) ||
		!is(race + 44, 0x430C0000u) || !is(race + 62, 5400)) return;
	if (!Satchel_Read(reinterpret_cast<uintptr_t>(getGlobalPtr(race + 40)), name, sizeof(name)) ||
		memcmp(name, "beat_horse_race", sizeof("beat_horse_race")) != 0)
		return;
	for (int i = 0; i < 11; ++i)
		for (int axis = 0; axis < 3; ++axis)
		{
			uint32_t bits = 0;
			float value = 0.0f;
			if (!RdG(coords + 1 + (259 + i) * 3 + axis, bits)) return;
			memcpy(&value, &bits, sizeof(value));
			if (!(fabsf(value - points[i][axis]) < 0.05f)) return;
		}

	const int activeRaceScripts = SCRIPT::_GET_NUMBER_OF_INSTANCES_OF_SCRIPT_WITH_NAME_HASH(Joaat("beat_horse_race"));
	if (activeRaceScripts != 0) return;
	if (!is(16, 0) || !is(18, 0) || !is(pending, none) || !is(pending + 3, 0) || !is(race + 48, 0) ||
		!is(table + 16075, 0) || !is(table + 16076, 0) || !is(table + 16077, 0) ||
		!is(table + 16103, 0) || !is(table + 16104, 0) || !is(table + 16105, 0) ||
		!is(history + 6, 0) || !is(history + 7, 1)) return;
	uint32_t cooldown = 0;
	if (!RdG(history + 4, cooldown)) return;
	if (static_cast<int32_t>(cooldown) > 0) return;
	uint32_t state = 0;
	if (!RdG(history + 5, state) || state < 1 || state >= 7) return;
	uint32_t block = 0, flags = 0, pointFlags = 0;
	if (!RdG(table + 16035, block) || !RdG(race + 1, flags) ||
		!RdG(17504 + 12 + 1 + (259 + closest) / 31, pointFlags))
		return;
	if ((block & 1u) || (flags & 524288u) || (pointFlags & (1u << ((259 + closest) % 31))))
		return;
	const int controllers = SCRIPT::_GET_NUMBER_OF_INSTANCES_OF_SCRIPT_WITH_NAME_HASH(Joaat("medium_update"));
	const int races = SCRIPT::_GET_NUMBER_OF_INSTANCES_OF_SCRIPT_WITH_NAME_HASH(Joaat("beat_horse_race"));
	if (controllers != 1 || races != 0) return;

	int slot = -1, occupied = 0;
	for (int i = 0; i < 4; ++i)
	{
		uint32_t id = 0;
		if (!RdG(slots + 1 + i * 9, id)) return;
		if (id == none) { if (i && slot < 0) slot = i; }
		else { if (id >= 120 || id == raceId) return; ++occupied; }
	}
	if (slot < 0 || occupied >= 3) return;

	uint32_t previous[4] = {};
	const int fields[4] = { pending + 1, pending + 2, pending + 10, table + 16075 };
	const uint32_t values[4] = { static_cast<uint32_t>(player), static_cast<uint32_t>(slot), static_cast<uint32_t>(closest), 1 };
	for (int i = 0; i < 4; ++i) if (!RdG(fields[i], previous[i])) return;
	if (!is(pending, none) || !is(pending + 3, 0) || !is(table + 16075, 0)) return;
	nextCheck = now + 1500;
	int written = 0;
	for (; written < 4; ++written)
		if (!WrG(fields[written], values[written])) break;
	if (written == 4 && WrG(pending, raceId))
	{
		requested[closest] = true;
		return;
	}
	while (written > 0)
	{
		--written;
		WrG(fields[written], previous[written]);
	}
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

static const char *kOnlineModels[] = {
	"A_C_HORSE_AMERICANSTANDARDBRED_LIGHTBUCKSKIN",
	"A_C_HORSE_APPALOOSA_BLACKSNOWFLAKE",
	"A_C_HORSE_ARABIAN_GREY",
	"A_C_HORSE_BRETON_GRULLODUN",
	"A_C_HORSE_BRETON_MEALYDAPPLEBAY",
	"A_C_HORSE_BRETON_REDROAN",
	"A_C_HORSE_BRETON_SEALBROWN",
	"A_C_HORSE_BRETON_SORREL",
	"A_C_HORSE_BRETON_STEELGREY",
	"A_C_HORSE_CRIOLLO_BAYBRINDLE",
	"A_C_HORSE_CRIOLLO_BAYFRAMEOVERO",
	"A_C_HORSE_CRIOLLO_BLUEROANOVERO",
	"A_C_HORSE_CRIOLLO_DUN",
	"A_C_HORSE_CRIOLLO_MARBLESABINO",
	"A_C_HORSE_CRIOLLO_SORRELOVERO",
	"A_C_HORSE_GYPSYCOB_PALOMINOBLAGDON",
	"A_C_HORSE_GYPSYCOB_PIEBALD",
	"A_C_HORSE_GYPSYCOB_SKEWBALD",
	"A_C_HORSE_GYPSYCOB_SPLASHEDBAY",
	"A_C_HORSE_GYPSYCOB_SPLASHEDPIEBALD",
	"A_C_HORSE_GYPSYCOB_WHITEBLAGDON",
	"A_C_HORSE_HUNGARIANHALFBRED_LIVERCHESTNUT",
	"A_C_HORSE_KLADRUBER_BLACK",
	"A_C_HORSE_KLADRUBER_CREMELLO",
	"A_C_HORSE_KLADRUBER_DAPPLEROSEGREY",
	"A_C_HORSE_KLADRUBER_GREY",
	"A_C_HORSE_KLADRUBER_SILVER",
	"A_C_HORSE_KLADRUBER_WHITE",
	"A_C_HORSE_MISSOURIFOXTROTTER_BLACKTOVERO",
	"A_C_HORSE_MISSOURIFOXTROTTER_BLUEROAN",
	"A_C_HORSE_MISSOURIFOXTROTTER_BUCKSKINBRINDLE",
	"A_C_HORSE_MISSOURIFOXTROTTER_DAPPLEGREY",
	"A_C_HORSE_MISSOURIFOXTROTTER_SABLECHAMPAGNE",
	"A_C_HORSE_MUSTANG_BLACKOVERO",
	"A_C_HORSE_MUSTANG_BUCKSKIN",
	"A_C_HORSE_MUSTANG_CHESTNUTTOVERO",
	"A_C_HORSE_MUSTANG_GOLDENDUN",
	"A_C_HORSE_MUSTANG_REDDUNOVERO",
	"A_C_HORSE_NORFOLKROADSTER_BLACK",
	"A_C_HORSE_NORFOLKROADSTER_DAPPLEDBUCKSKIN",
	"A_C_HORSE_NORFOLKROADSTER_PIEBALDROAN",
	"A_C_HORSE_NORFOLKROADSTER_ROSEGREY",
	"A_C_HORSE_NORFOLKROADSTER_SPECKLEDGREY",
	"A_C_HORSE_NORFOLKROADSTER_SPOTTEDTRICOLOR",
	"A_C_HORSE_THOROUGHBRED_BLACKCHESTNUT",
	"A_C_HORSE_TURKOMAN_BLACK",
	"A_C_HORSE_TURKOMAN_CHESTNUT",
	"A_C_HORSE_TURKOMAN_GREY",
	"A_C_HORSE_TURKOMAN_PERLINO",
};

enum { DONOR_1 = 0, DONOR_2, DONOR_3, DONOR_4, F_COUNT };
struct Donor { uint32_t breed, model; };
static const Donor kDonors[F_COUNT] = {
	{ 0xF1F348C6, 0x36AE742C },
	{ 0xFFE664AC, 0xC97A99C6 },
	{ 0xC5B77047, 0xDC4D3F6B },
	{ 0xCC41EF1A, 0x400B3937 },
};

static uint32_t BreedOf(const char *model)
{
	string n(model);
	if (n.size() > 10 && (n.compare(0, 10, "A_C_HORSE_") == 0 || n.compare(0, 10, "a_c_horse_") == 0)) n = n.substr(10);
	n = "BREED_" + n;
	return Joaat(n.c_str());
}

struct OnlineModel { uint32_t hash; uint32_t breed; string name; };
static string BreedKey(const string &modelName)
{
	string n = modelName;
	if (n.size() > 10 && n.compare(0, 10, "A_C_HORSE_") == 0) n = n.substr(10);
	return "BREED_" + n + "_BREED";
}
static vector<OnlineModel> g_online;
static const OnlineModel *FindOnline(uint32_t model)
{
	for (size_t i = 0; i < g_online.size(); i++) if (g_online[i].hash == model) return &g_online[i];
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
	if (!GetFileSizeEx(file.handle, &size) || size.QuadPart > 2 * kStallBytes) return false;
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
static const ApocalypseHorseEntry *FindApocalypseHorse(Ped horse, DWORD *resolvedModel, DWORD *visibleModelOut)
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
	if (horseSlot.gender != 1) return nullptr;

	for (const ApocalypseHorseEntry &entry : g_apocalypseHorses)
	{
		if (!entry.MatchesModel(realModel)) continue;
		const string nickname = TrimNickname(ReadName(slot));
		for (const string &requiredName : entry.requiredNames)
		{
			if (!SameName(nickname, requiredName)) continue;
			if (visibleModelOut) *visibleModelOut = visibleModel;
			return &entry;
		}
	}
	return nullptr;
}
static int GetSelectedStableSlot()
{
	static const int kSelectedShopEntry = 1914319 + 16855 + 3 + 10;
	uint32_t entry = 0;
	if (!RdG(kSelectedShopEntry, entry) || !DbValid(entry)) return -1;

	static const uint32_t stableSlot = Joaat("GSUI_STABLE_SLOT");
	if ((uint32_t)DbReadInt(entry, "uiItemType") != stableSlot) return -1;

	int slot = DbReadInt(entry, "uiItemID");
	return slot >= 0 && slot < kSlots ? slot : -1;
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

enum CoatTagType { coat, scale };

struct CoatTag
{
    CoatTagType type;
    DWORD drawable, albedo, normal, material, palette;
    int tint0, tint1, tint2;
    float scaleValue;

    CoatTag(CoatTagType tagType, float value)
        : type(tagType), drawable(0), albedo(0), normal(0), material(0), palette(0),
          tint0(0), tint1(0), tint2(0), scaleValue(value) {}

    CoatTag(DWORD d, DWORD a, DWORD n, DWORD m)
        : type(coat), drawable(d), albedo(a), normal(n), material(m), palette(0),
          tint0(0), tint1(0), tint2(0), scaleValue(0.0f) {}

    CoatTag(DWORD d, DWORD a, DWORD n, DWORD m, DWORD p, int t0, int t1, int t2)
        : type(coat), drawable(d), albedo(a), normal(n), material(m), palette(p),
          tint0(t0), tint1(t1), tint2(t2), scaleValue(0.0f) {}
};

struct CoatSet { const char *owner; DWORD model; const CoatTag *modded; int nModded; const CoatTag *vanilla; int nVanilla; };

static const CoatTag kCoat_arabian_black_Vanilla[] = {
    { scale, 0.91875000f },
	{ 0x3E83CEA8, 0x2B5C884B, 0xA377AC88, 0x36DFD0D7, 0xA4041CEF, 21, 195, 132 },
	{ 0x4A4A3A1A, 0xA1AC42C9, 0xF50673B6, 0xB36C0BE0, 0xA4041CEF, 21, 138, 138 },
};
static const CoatTag kCoat_arabian_black_Modded[] = {
    { scale, 0.94666666f },
	{ 0x3E83CEA8, 0x2B5C884B, 0xA377AC88, 0x36DFD0D7, 0xA4041CEF, 138, 138, 138 },
	{ 0x4A4A3A1A, 0xA1AC42C9, 0xF50673B6, 0xB36C0BE0, 0xA4041CEF, 138, 138, 138 },
};
static const CoatTag kCoat_arabian_redchestnut_Vanilla[] = {
    { scale, 0.91875000f },
	{ 0x3E83CEA8, 0x686891C5, 0xA377AC88, 0x36DFD0D7, 0xA4041CEF, 176, 176, 136 },
	{ 0x4A4A3A1A, 0x3C3834FD, 0xF50673B6, 0xB36C0BE0, 0xA4041CEF, 176, 176, 114 },
};
static const CoatTag kCoat_arabian_redchestnut_Modded[] = {
    { scale, 0.94666666f },
	{ 0x3E83CEA8, 0x686891C5, 0xA377AC88, 0x36DFD0D7, 0xA4041CEF, 176, 176, 138 },
	{ 0x4A4A3A1A, 0x3C3834FD, 0xF50673B6, 0xB36C0BE0, 0xA4041CEF, 176, 176, 138 },
};
static const CoatTag kCoat_arabian_white_Vanilla[] = {
    { scale, 0.91875000f },
	{ 0x3E83CEA8, 0x748FF64F, 0xA377AC88, 0x36DFD0D7, 0xA4041CEF, 18, 1, 5 },
	{ 0x4A4A3A1A, 0xD24DD595, 0xF50673B6, 0xB36C0BE0, 0xA4041CEF, 18, 1, 6 },
	{ 0x434D6D13, 0x0B940125, 0xE205E86E, 0x74C75769, 0xA4041CEF, 0, 0, 0 },
	{ 0xBC8A646E, 0x6ED7F8B9, 0xE205E86E, 0x74C75769, 0xA4041CEF, 0, 0, 0 },
};
static const CoatTag kCoat_arabian_white_Modded[] = {
    { scale, 0.94666666f },
	{ 0x3E83CEA8, 0x06D1BFB5, 0xA377AC88, 0x36DFD0D7, 0xA4041CEF, 99, 195, 99 },
	{ 0x4A4A3A1A, 0x1597BB51, 0xF50673B6, 0xB36C0BE0, 0xA4041CEF, 99, 195, 99 },
	{ 0x434D6D13, 0x3474D1F0, 0xE205E86E, 0x74C75769, 0xA4041CEF, 99, 99, 18 },
	{ 0x287A3C54, 0x3474D1F0, 0xE205E86E, 0x74C75769, 0xA4041CEF, 99, 99, 18 },
};
static const CoatTag kCoat_kentuckysaddle_black_Vanilla[] = {
	{ 0x3E83CEA8, 0x9ED04A50, 0xA377AC88, 0x36DFD0D7, 0xA4041CEF, 138, 0, 197 },
	{ 0x4A4A3A1A, 0x4D96CB3A, 0xF50673B6, 0xB36C0BE0, 0xA4041CEF, 138, 0, 172 },
};
static const CoatTag kCoat_kentuckysaddle_black_Modded[] = {
	{ 0x3E83CEA8, 0x9ED04A50, 0xA377AC88, 0x36DFD0D7, 0xA4041CEF, 138, 138, 138 },
	{ 0x4A4A3A1A, 0x4D96CB3A, 0xF50673B6, 0xB36C0BE0, 0xA4041CEF, 138, 138, 138 },
};
static const CoatTag kCoat_mustang_wildbay_Vanilla[] = {
    { scale, 0.93750000f },
	{ 0xB45BC8BF, 0x25D15B14, 0xB283DA4F, 0x1CA4EAA6 },
};
static const CoatTag kCoat_mustang_wildbay_Modded[] = {
    { scale, 0.94666666f },
	{ 0xB45BC8BF, 0x74791D3A, 0xB283DA4F, 0x1CA4EAA6 },
};
static const CoatTag kCoat_norfolkroadster_black_Vanilla[] = {
	{ 0x8591E73A, 0x27E50F8A, 0x59FA709B, 0x700BF538, 0xA4041CEF, 138, 18, 197 },
	{ 0x53A5483F, 0x62056C46, 0xAAB5F570, 0x508981E0, 0xA4041CEF, 138, 18, 138 },
};
static const CoatTag kCoat_norfolkroadster_black_Modded[] = {
	{ 0x8591E73A, 0x27E50F8A, 0x59FA709B, 0x700BF538, 0xA4041CEF, 138, 138, 138 },
	{ 0x53A5483F, 0x62056C46, 0xAAB5F570, 0x508981E0, 0xA4041CEF, 138, 138, 138 },
};
static const CoatTag kCoat_turkoman_black_Vanilla[] = {
	{ 0x8591E73A, 0xD7DDE492, 0xA377AC88, 0x36DFD0D7, 0xA4041CEF, 138, 195, 0 },
	{ 0x53A5483F, 0xE364BEC6, 0xF50673B6, 0xB36C0BE0, 0xA4041CEF, 138, 195, 8 },
};
static const CoatTag kCoat_turkoman_black_Modded[] = {
	{ 0x8591E73A, 0xD7DDE492, 0xA377AC88, 0x36DFD0D7, 0xA4041CEF, 138, 138, 138 },
	{ 0x53A5483F, 0xE364BEC6, 0xF50673B6, 0xB36C0BE0, 0xA4041CEF, 138, 138, 138 },
};
static const CoatTag kCoat_shire_ravenblack_Vanilla[] = {
	{ 0xB45BC8BF, 0x25D15B14, 0xB283DA4F, 0x1CA4EAA6 },
	{ 0x3E83CEA8, 0xEBFD74C8, 0xA377AC88, 0x36DFD0D7, 0xA4041CEF, 21, 195, 138 },
	{ 0x4A4A3A1A, 0x110F0797, 0xF50673B6, 0xB36C0BE0, 0xA4041CEF, 138, 138, 138 },
};
static const CoatTag kCoat_shire_ravenblack_Modded[] = {
	{ 0xB45BC8BF, 0x74791D3A, 0xB283DA4F, 0x1CA4EAA6 },
	{ 0x3E83CEA8, 0xEBFD74C8, 0xA377AC88, 0x36DFD0D7, 0xA4041CEF, 138, 138, 138 },
	{ 0x4A4A3A1A, 0x110F0797, 0xF50673B6, 0xB36C0BE0, 0xA4041CEF, 138, 138, 138 },
};
static const CoatTag kCoat_suffolkpunch_redchestnut_Vanilla[] = {
	{ 0x3E83CEA8, 0xEBFD74C8, 0xA377AC88, 0x36DFD0D7, 0xA4041CEF, 201, 194, 134 },
	{ 0x4A4A3A1A, 0x110F0797, 0xF50673B6, 0xB36C0BE0, 0xA4041CEF, 201, 68, 207 },
	{ 0x434D6D13, 0x0B940125, 0xE205E86E, 0x74C75769, 0xA4041CEF, 188, 188, 188 },
	{ 0xA90EBD77, 0x0B940125, 0xE205E86E, 0x74C75769, 0xA4041CEF, 188, 188, 188 },
	{ 0x1E1A542F, 0xA178B8E5, 0x8B41FFE8, 0x8662582C, 0xA4041CEF, 188, 188, 188 },
};
static const CoatTag kCoat_suffolkpunch_redchestnut_Modded[] = {
	{ 0x3E83CEA8, 0x686891C5, 0xA377AC88, 0x36DFD0D7, 0xA4041CEF, 158, 158, 138 },
	{ 0x4A4A3A1A, 0x3C3834FD, 0xF50673B6, 0xB36C0BE0, 0xA4041CEF, 158, 158, 138 },
	{ 0x434D6D13, 0x0B940125, 0xE205E86E, 0x74C75769, 0xA4041CEF, 138, 138, 138 },
	{ 0xA90EBD77, 0x0B940125, 0xE205E86E, 0x74C75769, 0xA4041CEF, 138, 138, 138 },
	{ 0x1E1A542F, 0xA178B8E5, 0x8B41FFE8, 0x8662582C, 0xA4041CEF, 138, 138, 138 },
};

static const CoatSet kCoatSets[] = {
	{ "Death", 0x7E4DF66E, kCoat_mustang_wildbay_Modded, (int)(sizeof(kCoat_mustang_wildbay_Modded) / sizeof(CoatTag)), kCoat_mustang_wildbay_Vanilla, (int)(sizeof(kCoat_mustang_wildbay_Vanilla) / sizeof(CoatTag)) },
	{ "Famine", 0x88D6A59E, kCoat_arabian_black_Modded, (int)(sizeof(kCoat_arabian_black_Modded) / sizeof(CoatTag)), kCoat_arabian_black_Vanilla, (int)(sizeof(kCoat_arabian_black_Vanilla) / sizeof(CoatTag)) },
	{ "Famine", 0xF1430568, kCoat_kentuckysaddle_black_Modded, (int)(sizeof(kCoat_kentuckysaddle_black_Modded) / sizeof(CoatTag)), kCoat_kentuckysaddle_black_Vanilla, (int)(sizeof(kCoat_kentuckysaddle_black_Vanilla) / sizeof(CoatTag)) },
	{ "Famine", 0x3C0E4E87, kCoat_norfolkroadster_black_Modded, (int)(sizeof(kCoat_norfolkroadster_black_Modded) / sizeof(CoatTag)), kCoat_norfolkroadster_black_Vanilla, (int)(sizeof(kCoat_norfolkroadster_black_Vanilla) / sizeof(CoatTag)) },
	{ "Famine", 0x88828382, kCoat_turkoman_black_Modded, (int)(sizeof(kCoat_turkoman_black_Modded) / sizeof(CoatTag)), kCoat_turkoman_black_Vanilla, (int)(sizeof(kCoat_turkoman_black_Vanilla) / sizeof(CoatTag)) },
	{ "Famine", 0x2FD9844A, kCoat_shire_ravenblack_Modded, (int)(sizeof(kCoat_shire_ravenblack_Modded) / sizeof(CoatTag)), kCoat_shire_ravenblack_Vanilla, (int)(sizeof(kCoat_shire_ravenblack_Vanilla) / sizeof(CoatTag)) },
	{ "Pestilence", 0xC8DA3400, kCoat_arabian_white_Modded, (int)(sizeof(kCoat_arabian_white_Modded) / sizeof(CoatTag)), kCoat_arabian_white_Vanilla, (int)(sizeof(kCoat_arabian_white_Vanilla) / sizeof(CoatTag)) },
	{ "War", 0xA52D4FC0, kCoat_arabian_redchestnut_Modded, (int)(sizeof(kCoat_arabian_redchestnut_Modded) / sizeof(CoatTag)), kCoat_arabian_redchestnut_Vanilla, (int)(sizeof(kCoat_arabian_redchestnut_Vanilla) / sizeof(CoatTag)) },
	{ "War", 0x9B099788, kCoat_suffolkpunch_redchestnut_Modded, (int)(sizeof(kCoat_suffolkpunch_redchestnut_Modded) / sizeof(CoatTag)), kCoat_suffolkpunch_redchestnut_Vanilla, (int)(sizeof(kCoat_suffolkpunch_redchestnut_Vanilla) / sizeof(CoatTag)) },
};

struct CoatState
{
	Ped ped;
	DWORD model;
	string owner;
	const CoatSet *coatSet;
	DWORD lastApplied;
	bool wasVisible;
	bool refreshPending;
	bool triedDirectTint;
	vector<CoatTag> originalTags;
};
static vector<CoatState> g_coatStates;

struct FlamingHoovesState { Ped ped; DWORD model; };
static vector<FlamingHoovesState> g_flamingHoovesStates;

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

static const ApocalypseHorseEntry *FindApocalypseVisualHorse(Ped ped)
{
	if (ped != 0 && ped == g_stableApocalypsePreview) return FindApocalypseHorse(SlotPed(0));
	return FindApocalypseHorse(ped);
}

static void SetFlamingHooves(Ped ped, bool enabled)
{
    invoke<Void>(0x1913FE4CBF41C463ull, ped, 207, enabled);
}

static void UpdateApocalypseFlamingHooves(const Ped horses[], int count)
{
	for (size_t i = 0; i < g_flamingHoovesStates.size();)
	{
		const FlamingHoovesState &state = g_flamingHoovesStates[i];
		const bool sameModel = ENTITY::DOES_ENTITY_EXIST(state.ped) &&
			ENTITY::GET_ENTITY_MODEL(state.ped) == state.model;
		const ApocalypseHorseEntry *entry = sameModel && g_apocalypseVisuals ?
			FindApocalypseVisualHorse(state.ped) : nullptr;
		if (entry && entry->name == "War")
		{
			i++;
			continue;
		}

		if (sameModel) SetFlamingHooves(state.ped, false);
		g_flamingHoovesStates.erase(g_flamingHoovesStates.begin() + i);
	}

	if (g_apocalypseVisuals == 0) return;

	for (int i = 0; i < count; i++)
	{
		const Ped ped = horses[i];
		const ApocalypseHorseEntry *entry = FindApocalypseVisualHorse(ped);
		if (!entry || entry->name != "War") continue;

		SetFlamingHooves(ped, true);
		bool tracked = false;
		for (const FlamingHoovesState &state : g_flamingHoovesStates)
			if (state.ped == ped) { tracked = true; break; }
		if (!tracked) g_flamingHoovesStates.push_back({ ped, ENTITY::GET_ENTITY_MODEL(ped) });
	}
}

static const CoatSet *FindCoatSet(DWORD model, const char *owner)
{
	for (size_t i = 0; i < sizeof(kCoatSets) / sizeof(kCoatSets[0]); i++)
		if (kCoatSets[i].model == model && strcmp(kCoatSets[i].owner, owner) == 0) return &kCoatSets[i];
	return nullptr;
}

static float FindCoatScale(const CoatTag *tags, int n)
{
    for (int i = 0; i < n; ++i)
        if (tags[i].type == scale && tags[i].scaleValue > 0.0f)
            return tags[i].scaleValue;
    return 0.0f;
}

static void ApplyCoatTags(Ped ped, const CoatTag *tags, int n,
                          const CoatTag *vanillaTags, int nVanilla)
{
    const float vanillaScale = FindCoatScale(vanillaTags, nVanilla);

    for (int i = 0; i < n; ++i)
    {
        if (tags[i].type == scale)
        {
            if (vanillaScale > 0.0f && tags[i].scaleValue > 0.0f)
                invoke<Void>(0x25ACFC650B65C538, ped, tags[i].scaleValue / vanillaScale);
            continue;
        }

        invoke<Void>(0xBC6DF00D7A4A6819, ped, tags[i].drawable, tags[i].albedo,
                     tags[i].normal, tags[i].material, tags[i].palette,
                     tags[i].tint0, tags[i].tint1, tags[i].tint2);
    }

    invoke<Void>(0xCC8CA3E88256E58F, ped, false, true, true, false, false);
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

	{
		Ped saddle = invoke<Ped>(0xB48050D326E9A2F3ull, PLAYER::PLAYER_ID());
		g_saddleHorse = (saddle != 0 && ENTITY::DOES_ENTITY_EXIST(saddle) && !ENTITY::IS_ENTITY_DEAD(saddle)) ? saddle : 0;
		if (g_saddleHorse != 0) NoteOwnedHorse(g_saddleHorse);
	}

	SlotInfo snap[kSlots];
	for (int s = 0; s < kSlots; s++) snap[s] = ReadSlot(s);

	Ped mount = PED::GET_MOUNT(playerPed);
	if (mount != 0 && ENTITY::DOES_ENTITY_EXIST(mount))
	{
		candidates[candidateCount++] = mount;
		NoteOwnedHorse(mount);
	}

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
			if (g_apocalypseHorses[e].MatchesModel(model)) return true;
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
	return invoke<BOOL>(0xA9C28516A6DC9D56ull, ped, index, &tag.drawable,
		&tag.albedo, &tag.normal, &tag.material) && tag.drawable != 0 &&
		invoke<BOOL>(0xE7998FEC53A33BBEull, ped, index, &tag.palette,
			&tag.tint0, &tag.tint1, &tag.tint2);
}

enum CoatTintResult { CoatTagsMatch, CoatTintsChanged, CoatRebuildRequired };

static CoatTintResult ApplyLoadedCoatTints(Ped ped, const CoatTag *tags, int count, bool tryDirectTint)
{
	const int components = PED::_GET_NUM_COMPONENT_CATEGORIES_IN_PED(ped);
	if (components <= 0 || components >= 256) return CoatRebuildRequired;

	vector<bool> found(count, false);
	vector<DWORD> categories(count, 0);
	int remaining = 0;
	for (int j = 0; j < count; j++)
		if (tags[j].type == coat) remaining++;

	for (int i = 0; i < components && remaining > 0; i++)
	{
		CoatTag current(coat, 0.0f);
		if (!ReadCoatTag(ped, i, current)) continue;

		for (int j = 0; j < count; j++)
		{
			const CoatTag &expected = tags[j];
			if (found[j] || expected.type != coat || current.drawable != expected.drawable ||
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

static vector<CoatTag> ReadHorseHairTags(Ped ped)
{
	vector<CoatTag> tags;
	const int count = PED::_GET_NUM_COMPONENT_CATEGORIES_IN_PED(ped);
	if (count <= 0 || count >= 256) return tags;

	for (int i = 0; i < count; i++)
	{
		const DWORD category = (DWORD)PED::_GET_PED_COMPONENT_CATEGORY_BY_INDEX(ped, i);
		if (category != 0xAA0217AB && category != 0xA63CAE10) continue;

		CoatTag tag(coat, 0.0f);
		if (ReadCoatTag(ped, i, tag)) tags.push_back(tag);
	}
	return tags;
}

static void ApplyApocalypseVisuals(bool inStable)
{
	static DWORD lastUpdate = 0;
	static int previousSlot = -1;
	static bool wasInStable = false;
	const DWORD now = GetTickCount();
	if (!inStable && !wasInStable && now - lastUpdate < 200) return;
	lastUpdate = now;
	wasInStable = inStable;

	const int selectedSlot = inStable ? GetSelectedStableSlot() : -1;
	const bool selectionChanged = selectedSlot != previousSlot;
	previousSlot = selectedSlot;

	g_stableApocalypsePreview =
		FindStableApocalypsePreview(inStable && g_apocalypseVisuals != 0);

	Ped horses[kSlots + 1];
	for (int slot = 0; slot < kSlots; slot++) horses[slot] = SlotPed(slot);
	horses[kSlots] = g_stableApocalypsePreview;
	for (size_t i = 0; i < g_coatStates.size();)
	{
		const CoatState &state = g_coatStates[i];
		if (ENTITY::DOES_ENTITY_EXIST(state.ped) && ENTITY::GET_ENTITY_MODEL(state.ped) == state.model)
		{
			const ApocalypseHorseEntry *entry = g_apocalypseVisuals ? FindApocalypseVisualHorse(state.ped) : nullptr;
			if (entry && entry->name == state.owner)
			{
				i++;
				continue;
			}

			if (state.coatSet)
			{
				const CoatSet &cs = *state.coatSet;
				ApplyCoatTags(state.ped, cs.vanilla, cs.nVanilla, cs.vanilla, cs.nVanilla);
			}
			else
			{
				const vector<CoatTag> &tags = state.originalTags;
				ApplyCoatTags(state.ped, tags.data(), (int)tags.size(), nullptr, 0);
			}
		}
		g_coatStates.erase(g_coatStates.begin() + i);
	}

	if (g_apocalypseVisuals == 0)
	{
		UpdateApocalypseFlamingHooves(horses, kSlots);
		return;
	}

	for (int i = 0; i <= kSlots; i++)
	{
		const Ped ped = horses[i];
		const bool selectedHorse = i == selectedSlot || (i == kSlots && selectedSlot == 0);
		const ApocalypseHorseEntry *entry = FindApocalypseVisualHorse(ped);
		if (!entry) continue;

		CoatState *state = nullptr;
		for (CoatState &tracked : g_coatStates)
			if (tracked.ped == ped) { state = &tracked; break; }

		const bool visible = inStable && ENTITY::IS_ENTITY_VISIBLE(ped);
		const DWORD reapplyMs = inStable ? (selectedHorse ? 16 : 32) : 1000;
		if (state)
		{
			if (inStable && ((selectionChanged && selectedHorse) || (visible && !state->wasVisible)))
				state->refreshPending = true;
			state->wasVisible = visible;
			if (!state->refreshPending && now - state->lastApplied < reapplyMs) continue;
		}
		CoatState pending = {};
		if (!state)
		{
			const DWORD model = ENTITY::GET_ENTITY_MODEL(ped);
			const CoatSet *coatSet = FindCoatSet(model, entry->name.c_str());
			vector<CoatTag> originalTags = coatSet ? vector<CoatTag>() : ReadHorseHairTags(ped);
			if (!coatSet && originalTags.empty()) continue;
			pending = { ped, model, entry->name, coatSet, now, visible, false, false, originalTags };
			state = &pending;
		}

		const CoatTag *moddedTags = nullptr;
		int moddedCount = 0;
		const CoatTag *vanillaTags = nullptr;
		int vanillaCount = 0;
		vector<CoatTag> tintedTags;
		if (state->coatSet)
		{
			const CoatSet &cs = *state->coatSet;
			moddedTags = cs.modded;
			moddedCount = cs.nModded;
			vanillaTags = cs.vanilla;
			vanillaCount = cs.nVanilla;
		}
		else
		{
			tintedTags = state->originalTags;
			const bool pestilence = entry->name == "Pestilence";
			for (CoatTag &tag : tintedTags)
			{
				tag.palette = 0xA4041CEF;
				tag.tint0 = tag.tint2 = pestilence ? 99 : 138;
				tag.tint1 = pestilence ? 195 : 138;
			}
			moddedTags = tintedTags.data();
			moddedCount = (int)tintedTags.size();
		}

		const CoatTintResult tint = inStable ?
			ApplyLoadedCoatTints(ped, moddedTags, moddedCount, !state->triedDirectTint) :
			CoatRebuildRequired;
		if (tint == CoatRebuildRequired)
		{
			if (inStable && !PED::_0xA0BC8FAED8CFEB3C(ped)) continue;
			ApplyCoatTags(ped, moddedTags, moddedCount, vanillaTags, vanillaCount);
		}
		else
		{
			const float moddedScale = FindCoatScale(moddedTags, moddedCount);
			const float vanillaScale = FindCoatScale(vanillaTags, vanillaCount);
			if (moddedScale > 0.0f && vanillaScale > 0.0f)
				invoke<Void>(0x25ACFC650B65C538, ped, moddedScale / vanillaScale);

			state->triedDirectTint = tint == CoatTintsChanged;
		}
		state->lastApplied = now;
		state->refreshPending = false;
		if (state == &pending) g_coatStates.push_back(pending);
	}

	UpdateApocalypseFlamingHooves(horses, kSlots + 1);
}

static void ApplyApocalypseAlwaysCleanCalm()
{
	Ped candidates[64];
	int candidateCount = CollectHorseCandidates(candidates);

	for (int i = 0; i < candidateCount; i++)
	{
		Ped horse = candidates[i];
		if (!ENTITY::DOES_ENTITY_EXIST(horse) || ENTITY::IS_ENTITY_DEAD(horse)) continue;
		if (!FindApocalypseHorse(horse)) continue;

		invoke<Void>(0x6585D955A68452A5ull, horse);
		PED::CLEAR_PED_WETNESS(horse);
		invoke<Void>(0xE3144B932DFDFF65ull, horse, 0.0f, -1, TRUE, TRUE);
		PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(horse, TRUE);
		AUDIO::SET_ANIMAL_MOOD(horse, 0);
	}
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
		for (size_t i = 0; i < sizeof(kOnlineModels) / sizeof(kOnlineModels[0]); i++) AddHorseName(kOnlineModels[i], "");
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

static void ShowMountedHorseOnReveal(DWORD now)
{
	static const Hash reveal = Joaat("INPUT_REVEAL_HUD");
	static DWORD lastShown = 0;
	if (!CONTROLS::IS_CONTROL_JUST_PRESSED(0, (int)reveal) ||
		(lastShown && now - lastShown < 3000) || !PLAYER::IS_PLAYER_CONTROL_ON(PLAYER::PLAYER_ID())) return;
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
	options[0] = 3000;
	message[1] = reinterpret_cast<uintptr_t>(breed.c_str());
	message[2] = reinterpret_cast<uintptr_t>(coat.c_str());
	message[4] = Joaat("ITEMTYPE_TEXTURES");
	message[5] = Joaat("TRANSACTION_HORSE_BOND");
	message[7] = 1;
	invoke<int>(0x26E87218390E6729ull, options, message, TRUE, TRUE);
	lastShown = now;
}

static void ApplyOnlineStats(bool shop)
{
	static DWORD last = 0;
	DWORD now = GetTickCount();
	if (now - last < (shop ? 150u : 500u)) return;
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
			for (size_t j = 0; j < sizeof(kMaskItemHashes) / sizeof(kMaskItemHashes[0]); j++)
				if ((DWORD)shopItemHash == kMaskItemHashes[j]) return true;
		}
	}
	return false;
}

// ------------------------------------------------------------
// Blanket Remover
// ------------------------------------------------------------
static const DWORD kBlanketBugSaddleHashes[] = {
//	0xD225CCA0, // Boar Mother Hubbard Saddle
//	0xB5802A5F, // Alligator Ranch Cutter Saddle
	0xDE5A2905, // Bear Dakota Saddle
//	0x2BEA8ED4, // Beaver Roping Saddle
//	0xC76C46D9, // Panther Trail Saddle
//	0x353FC03C, // Cougar McClelland Saddle
	0x7D795D72, // Rattlesnake Vaquero Saddle
	0xAD4A6355, // Nuevo Paraiso Saddle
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

static bool IsBlanketBugSaddle(DWORD hash)
{
	for (size_t i = 0; i < sizeof(kBlanketBugSaddleHashes) / sizeof(kBlanketBugSaddleHashes[0]); i++)
		if (kBlanketBugSaddleHashes[i] == hash) return true;
	return false;
}

static bool IsHorseBlanketComponent(DWORD hash)
{
	for (size_t i = 0; i < sizeof(kHorseBlanketHashes) / sizeof(kHorseBlanketHashes[0]); i++)
		if (kHorseBlanketHashes[i] == hash) return true;
	return false;
}

struct BlanketWatchState
{
	Ped ped;
};
static vector<BlanketWatchState> g_blanketWatch;

static DWORD BlanketRemover_GetBlanketCategory(int metaPedType)
{
	if (metaPedType < 0) return 0;
	return (DWORD)invoke<Any>(0x5FF9A878C3D115B8ull, 0x0FAE487F /* Trapper Blanket */, metaPedType, FALSE);
}

static bool IsBlanketComponent(DWORD component, DWORD blanketCategory, int metaPedType)
{
	if (IsHorseBlanketComponent(component)) return true;
	if (blanketCategory != 0 && metaPedType >= 0)
		return (DWORD)invoke<Any>(0x5FF9A878C3D115B8ull, component, metaPedType, FALSE) == blanketCategory;
	return false;
}

static bool GetMountedTack(Ped horse, DWORD &blanketOut)
{
	blanketOut = 0;
	if (horse == 0 || !ENTITY::DOES_ENTITY_EXIST(horse)) return false;

	int metaPedType = invoke<int>(0xEC9A1261BF0CE510ull, horse);
	DWORD blanketCategory = BlanketRemover_GetBlanketCategory(metaPedType);

	int numComponents = (int)PED::_0x90403E8107B60E81(horse);
	if (numComponents <= 0 || numComponents >= 256) return false;

	bool buggySaddle = false;
	for (int i = 0; i < numComponents; i++)
	{
		DWORD out1 = 0, out2 = 0;
		DWORD component = (DWORD)PED::_0x77BA37622E22023B(horse, i, FALSE, (Any*)&out1, (Any*)&out2);
		if (component == 0) continue;
		if (IsBlanketBugSaddle(component)) buggySaddle = true;
		else if (IsBlanketComponent(component, blanketCategory, metaPedType)) blanketOut = component;
	}
	return buggySaddle;
}

static bool BlanketRemover_CleanHorse(Ped horse)
{
	DWORD blanket = 0;
	if (!GetMountedTack(horse, blanket)) return false;

	BlanketWatchState *state = nullptr;
	for (size_t i = 0; i < g_blanketWatch.size(); i++)
		if (g_blanketWatch[i].ped == horse) { state = &g_blanketWatch[i]; break; }
	if (!state)
	{
		BlanketWatchState fresh = { horse };
		g_blanketWatch.push_back(fresh);
	}

	if (blanket != 0)
	{
		invoke<Void>(0x0D7FFA1B2F69ED82ull, horse, blanket, 0, FALSE);
		invoke<Void>(0xCC8CA3E88256E58Full, horse, false, true, true, false, false);
	}
	return true;
}

static void BlanketRemover_Tick(StableShopFrame &stable)
{
	if (g_blanketRemover == 0 || DLC2::GET_IS_LOADING_SCREEN_ACTIVE())
	{
		if (!g_blanketWatch.empty()) g_blanketWatch.clear();
		return;
	}

	Ped playerPed = PLAYER::PLAYER_PED_ID();
	if (!ENTITY::DOES_ENTITY_EXIST(playerPed)) return;
	vector<Ped> fast;
	auto addFast = [&](Ped p, bool fromNearby = false)
	{
		if (p == 0 || !ENTITY::DOES_ENTITY_EXIST(p) || ENTITY::IS_ENTITY_DEAD(p)) return;
		for (size_t i = 0; i < fast.size(); i++) if (fast[i] == p) return;
		if (fromNearby && PED::IS_PED_HUMAN(p)) return;
		fast.push_back(p);
	};
	addFast(PED::GET_MOUNT(playerPed));
	addFast(g_saddleHorse);
	for (size_t i = 0; i < g_ownedHorsePeds.size(); i++) addFast(g_ownedHorsePeds[i]);
	for (size_t i = 0; i < g_blanketWatch.size(); i++) addFast(g_blanketWatch[i].ped);
	int nearby[64 + 1] = {};
	nearby[0] = 64;
	const int nearbyCount = PED::GET_PED_NEARBY_PEDS(playerPed, nearby, -1, -1);
	for (int i = 0; i < nearbyCount && i < 64; i++) addFast((Ped)nearby[i + 1], true);

	for (size_t i = 0; i < fast.size(); i++)
		BlanketRemover_CleanHorse(fast[i]);

	static DWORD lastScan = 0;
	const DWORD now = GetTickCount();
	const DWORD elapsed = now - lastScan;
	if (elapsed < 150u || (elapsed < 300u && !stable.Active())) return;
	lastScan = now;

	const Vector3 playerPos = ENTITY::GET_ENTITY_COORDS(playerPed, TRUE, TRUE);
	vector<Ped> candidates;
	auto addCandidate = [&](Ped p)
	{
		if (p == 0 || !ENTITY::DOES_ENTITY_EXIST(p) || ENTITY::IS_ENTITY_DEAD(p)) return;
		for (size_t i = 0; i < candidates.size(); i++)
			if (candidates[i] == p) return;
		if (PED::IS_PED_HUMAN(p)) return;
		Vector3 pos = ENTITY::GET_ENTITY_COORDS(p, TRUE, TRUE);
		float dx = pos.x - playerPos.x, dy = pos.y - playerPos.y, dz = pos.z - playerPos.z;
		if (dx * dx + dy * dy + dz * dz > 30.0f * 30.0f) return;
		candidates.push_back(p);
	};

	for (int i = 0; i < nearbyCount && i < 64; i++) addCandidate((Ped)nearby[i + 1]);

	int worldBuf[256];
	int worldCount = SafeWorldGetAllPeds(worldBuf, 256);
	for (int i = 0; i < worldCount; i++) addCandidate((Ped)worldBuf[i]);

	for (size_t i = 0; i < candidates.size(); i++)
		BlanketRemover_CleanHorse(candidates[i]);

	for (size_t i = 0; i < g_blanketWatch.size();)
	{
		Ped p = g_blanketWatch[i].ped;
		bool keep = ENTITY::DOES_ENTITY_EXIST(p) && !ENTITY::IS_ENTITY_DEAD(p);
		if (keep)
		{
			Vector3 pos = ENTITY::GET_ENTITY_COORDS(p, TRUE, TRUE);
			float dx = pos.x - playerPos.x, dy = pos.y - playerPos.y, dz = pos.z - playerPos.z;
			keep = (dx * dx + dy * dy + dz * dz <= 40.0f * 40.0f);
		}
		if (keep) ++i;
		else g_blanketWatch.erase(g_blanketWatch.begin() + i);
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

	for (const char *name : kOnlineModels)
		g_online.push_back({ Joaat(name), BreedOf(name), name });

	g_enabled = true;
}

namespace MangyBackup
{
	constexpr uint32_t walker = joaat_hash("A_C_HORSE_TENNESSEEWALKER_CHESTNUT");
	constexpr uint32_t walkerBreed = joaat_hash("BREED_TENNESSEEWALKER_CHESTNUT");
	constexpr int primary = kHorsePedArray + 1;
	constexpr int request = primary + 24;
	constexpr int bond = 372;
	constexpr int saddleSlot = 40 + 1095 + 3054;

	static bool empty = false, opening = false;
	static Ped candidate = 0;
	static const Donor *loading = nullptr;
	static DWORD started = 0;

	struct Replacement
	{
		const Donor *target = nullptr;
		Ped old = 0;
		DWORD sent = 0;
		uint32_t previous[6] = {};
	};
	static Replacement pending;

	static void Begin()
	{
		pending = {};
		candidate = 0;
		loading = nullptr;
		started = 0;
		opening = g_horseMangyBackup;
		if (!opening) empty = false;
	}

	static Ped Active()
	{
		return invoke<Ped>(0x46FA0AE18F4C7FA9ull, PLAYER::PLAYER_ID());
	}

	static const Donor *PickMurfree()
	{
		SlotInfo slots[kSlots];
		if (!ReadOnlineSlots(slots)) return nullptr;
		const Donor *available[3] = {};
		int count = 0;
		for (int d = DONOR_1; d <= DONOR_3; ++d)
		{
			const Donor &option = kDonors[d];
			if ((loading && loading != &option) || g_map[d].valid || g_liveHorse[d] >= 0) continue;
			bool occupied = false;
			for (int i = 1; i < kSlots; ++i)
			{
				if (slots[i].state && (slots[i].model == option.model || slots[i].breed == option.breed))
				{
					occupied = true;
					break;
				}
			}
			if (!occupied) available[count++] = &option;
		}
		if (!count) return nullptr;
		return available[count == 1 ? 0 : rand() % count];
	}

	static bool FreeWalker(Ped horse)
	{
		const Ped player = PLAYER::PLAYER_PED_ID();
		if (!player || !horse || !ENTITY::DOES_ENTITY_EXIST(horse) || ENTITY::IS_ENTITY_DEAD(horse) ||
			ENTITY::GET_ENTITY_MODEL(horse) != walker ||
			invoke<Ped>(0xB48050D326E9A2F3ull, PLAYER::PLAYER_ID()) == horse ||
			invoke<Ped>(0xB676EFDA03DADA52ull, horse, FALSE) != 0 ||
			(PED::IS_PED_ON_MOUNT(player) && PED::GET_MOUNT(player) == horse)) return false;
		for (int i = 1; i < kSlots; ++i)
		{
			uint32_t other = 0;
			if (!RdG(primary + i * kHorsePedStride, other) || other == uint32_t(horse)) return false;
		}
		return true;
	}

	static bool Unregistered()
	{
		uint32_t status = 0, time = 0, date = 0, saddle = 0;
		if (!RdG(GIdx(0, 11), status) || status ||
			!RdG(GIdx(0, 12), time) || time != UINT32_MAX ||
			!RdG(GIdx(0, 13), date) || date != uint32_t(-15) ||
			!RdG(saddleSlot, saddle)) return false;
		if (saddle == 5)
		{
			uint32_t previous = 0, lost = 0;
			return RdG(GIdx(5, kFState), previous) && previous == 1 &&
				RdG(GIdx(5, 11), lost) && (lost == 1 || lost == 2);
		}
		if (saddle != UINT32_MAX) return false;
		SatchelTrimInventory inventory;
		Satchel_ReadTrimInventory(inventory);
		return inventory.ready && ITEMS::_0x033EE4B89F3AC545(kSatchelStoryInventory,
			inventory.characterGuid, joaat_hash("SLOTID_ACTIVE_HORSE")) == 0;
	}

	static bool HasDefaultName()
	{
		uint32_t first = 0;
		if (!RdG(GIdx(0, 0), first)) return false;
		if (!(first & 0xFFu)) return true;
		const string name = ReadName(0);
		if (name.empty()) return false;
		return SameName(name, DefaultHorseName()) || SameName(name, "Tennessee Walker") ||
			SameName(name, LocalizedBreedName("TENNESSEEWALKER_CHESTNUT_BREED"));
	}

	static bool IsProtected(Ped horse)
	{
		if (!HasDefaultName()) return true;
		if (g_map[DONOR_4].valid && g_map[DONOR_4].ownerSlot == 0) return true;
		uint32_t mode = 0;
		const bool shop = SCRIPT::_GET_NUMBER_OF_INSTANCES_OF_SCRIPT_WITH_NAME_HASH(joaat_hash("shop_horse_shop_sp")) > 0;
		if (shop && (!RdG(kAcceptedHorseShop, mode) || mode == 0 || StableShopUiActive())) return true;

		uint32_t rank = 0, bits = 0, saddle = 0;
		if (!RdG(GIdx(0, bond), rank) || !RdG(GIdx(0, bond + 1), bits) ||
			!RdG(saddleSlot, saddle)) return true;
		float points;
		memcpy(&points, &bits, sizeof(points));
		const int initial = invoke<int>(0x94A7F191DB49A44Dull, walker, 7, 1);
		const int liveRank = horse ? int(ATTRIBUTE::_0xA4C8E23E29040DE0(horse, 7)) : -1;
		if (rank > 1 || (horse && (liveRank < 0 || liveRank > 1))) return true;
		const bool reloaded = horse && opening && empty && (saddle == UINT32_MAX || saddle == 5);
		if (reloaded) return !(points >= 0.f && points < float(invoke<int>(0x94A7F191DB49A44Dull, walker, 7, 2)));
		return rank != 1 || points != float(initial);
	}

	static void Stop()
	{
		if (loading && !pending.old) STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(loading->model);
		candidate = 0;
		loading = nullptr;
		started = 0;
		empty = opening = false;
	}

	static void Cancel()
	{
		if (!pending.old)
		{
			pending = {};
			return;
		}
		const Donor &target = *pending.target;
		uint32_t ped = 0, flags = 0;
		const auto slot = ReadSlot(0);
		if (slot.ok && slot.state == 1 && slot.model == target.model && slot.breed == target.breed &&
			RdG(primary, ped) && (!ped || ped == uint32_t(pending.old)) &&
			RdG(request, flags) && (flags & ~1u) == pending.previous[5] &&
			ENTITY::DOES_ENTITY_EXIST(pending.old))
		{
			WrG(request, pending.previous[5]);
			for (int i = 0; i < 5; ++i) WrG(primary + 19 + i, pending.previous[i]);
			WrG(primary, pending.old);
			WritePair(0, walkerBreed, walker);
		}
		if (!loading) STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(target.model);
		pending = {};
	}

	static void Queue(Ped horse, DWORD now)
	{
		const Vector3 pos = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(horse, 1.6f, 0.f, 0.f);
		const float coords[] = {pos.x, pos.y, pos.z, ENTITY::GET_ENTITY_HEADING(horse)};
		Replacement next;
		next.target = loading;
		next.old = horse;
		next.sent = now;
		for (int i = 0; i < 6; ++i)
			if (!RdG(primary + 19 + i, next.previous[i])) { Stop(); return; }
		if ((next.previous[5] & 15u) || SlotPed(0) != horse || Active() != horse ||
			!WritePair(0, loading->breed, loading->model)) { Stop(); return; }

		pending = next;
		bool ok = true;
		for (int i = 0; ok && i < 4; ++i)
		{
			uint32_t bits;
			memcpy(&bits, &coords[i], sizeof(bits));
			ok = WrG(primary + 19 + i, bits);
		}
		if (!ok || !WrG(primary + 23, 0) || !WrG(primary, 0) || !WrG(request, next.previous[5] | 1u))
		{
			Cancel();
			Stop();
			return;
		}
		Stop();
	}

	static void NameBackup(Ped horse)
	{
		if (!g_horseMangyBackup || g_donorMode || g_activeStableIndex >= 0 || !HasDefaultName()) return;
		const string nickname = LocalizedBreedName("MANGY_BACKUP");
		if (nickname.empty() || nickname.size() > 31) return;
		WriteNameForce(0, nickname);
		if (ReadName(0) != nickname) return;
		invoke<Void>(0x4A48B6E03BABB4ACull, horse, nickname.c_str());
	}

	static void Confirm(DWORD now)
	{
		const Donor &target = *pending.target;
		uint32_t ped = 0, flags = 0;
		if (!RdG(primary, ped)) return;
		const auto slot = ReadSlot(0);
		if (!pending.old && slot.ok && (slot.state != 1 || slot.model != target.model || slot.breed != target.breed))
		{
			Cancel();
			return;
		}
		if (ped && ped != uint32_t(pending.old) && slot.ok && slot.state == 1 && slot.gender == 1 &&
			slot.model == target.model && slot.breed == target.breed && Active() == Ped(ped) &&
			ENTITY::DOES_ENTITY_EXIST(ped) && !ENTITY::IS_ENTITY_DEAD(ped) &&
			ENTITY::GET_ENTITY_MODEL(ped) == target.model && PED::_0xA0BC8FAED8CFEB3C(ped) &&
			RdG(request, flags) && !(flags & 1u))
		{
			Ped old = pending.old;
			pending = {};
			if (old) STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(target.model);
			NameBackup(Ped(ped));
			if (old && !g_donorMode && FreeWalker(old))
			{
				ENTITY::SET_ENTITY_AS_MISSION_ENTITY(old, TRUE, TRUE);
				PED::DELETE_PED(&old);
			}
		}
		else if (now - pending.sent >= (pending.old ? 5000u : 15000u)) Cancel();
	}

	static void Tick()
	{
		if (!g_horseMangyBackup && !pending.target && !candidate) { empty = opening = false; return; }
		uint32_t state = 0;
		if (!RdG(GIdx(0, kFState), state)) return;
		if (state && !empty && !opening && !pending.target && !candidate) return;
		if (NETWORK::NETWORK_IS_SESSION_ACTIVE() || NETWORK::NETWORK_IS_GAME_IN_PROGRESS())
		{
			pending = {};
			empty = opening = false;
			candidate = 0;
			loading = nullptr;
			started = 0;
			return;
		}

		const DWORD now = GetTickCount();
		if (pending.target)
		{
			if (!g_horseMangyBackup && (!pending.old || !SlotPed(0))) Cancel();
			else Confirm(now);
			return;
		}
		if (!g_horseMangyBackup || g_donorMode || g_activeStableIndex >= 0)
		{
			if (candidate) Stop();
			empty = opening = false;
			started = 0;
			return;
		}
		uint32_t count = 0, raw = 0, flags = 0;
		if (!RdG(kArrayHeader, count) || count != kSlots || !RdG(kHorsePedArray, count) ||
			count != kSlots || !RdG(primary, raw) || !RdG(request, flags)) return;
		const auto slot = ReadSlot(0);
		if (!slot.ok || slot.state != state) return;
		if (!state)
		{
			if (candidate) Stop();
			if (!raw && !(flags & 1u) && !slot.model && !slot.breed && !DLC2::GET_IS_LOADING_SCREEN_ACTIVE())
			{
				empty = true;
				opening = false;
				started = 0;
			}
			return;
		}
		if (state != 1 || slot.gender != 1 || slot.model != walker || slot.breed != walkerBreed)
		{
			Stop();
			return;
		}
		const Ped horse = Ped(raw);
		if (horse && opening && DLC2::GET_IS_LOADING_SCREEN_ACTIVE()) return;
		if (!started) started = now;
		const Ped active = Active();
		if (now - started > 5000) { Stop(); return; }
		if (horse && ((flags & 15u) || active != horse || !ENTITY::DOES_ENTITY_EXIST(horse) ||
			!PED::_0xA0BC8FAED8CFEB3C(horse))) return;
		if (!empty && (!opening || !Unregistered())) { Stop(); return; }
		if (IsProtected(horse)) { Stop(); return; }
		if (!horse)
		{
			if (candidate) { Stop(); return; }
			if ((flags & 15u) != 1u || (active && ENTITY::DOES_ENTITY_EXIST(active) && !ENTITY::IS_ENTITY_DEAD(active))) return;
		}
		else if ((candidate && candidate != horse) || !FreeWalker(horse)) { Stop(); return; }

		const Donor *target = PickMurfree();
		if (!target) { Stop(); return; }
		const uint32_t model = target->model;
		if (!STREAMING::IS_MODEL_IN_CDIMAGE(model) || !STREAMING::IS_MODEL_VALID(model) ||
			!invoke<BOOL>(0x772A1969F649E902ull, model)) { Stop(); return; }

		if (!horse)
		{
			if (!SameHorseSlot(slot, ReadSlot(0)) || !RdG(primary, raw) || raw ||
				!RdG(request, flags) || (flags & 15u) != 1u) return;
			if (!WritePair(0, target->breed, model)) { Stop(); return; }
			pending.target = target;
			pending.sent = now;
			Stop();
			return;
		}

		if (!candidate)
		{
			candidate = horse;
			loading = target;
		}
		STREAMING::REQUEST_MODEL(model, FALSE);
		if (STREAMING::HAS_MODEL_LOADED(model) && SameHorseSlot(slot, ReadSlot(0))) Queue(horse, now);
	}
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
		if (!wasLoading)
		{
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
	ApplyApocalypseAlwaysCleanCalm();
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

void MenuItemBase::SetStatusText(std::string text, int ms)
{
	MenuController *controller;
	if (m_menu && (controller = m_menu->GetController()))
		controller->SetStatusText(text, ms);
}

void MenuItemBase::OnDraw(float lineTop, float lineLeft, bool active)
{
	ColorRgba color = active ? m_colorTextActive : m_colorText;
	UI::SET_TEXT_SCALE(0.0, m_lineHeight * 8.0f);
	UI::SET_TEXT_COLOR_RGBA(color.r, color.g, color.b, color.a);
	UI::SET_TEXT_CENTRE(0);
	UI::SET_TEXT_DROPSHADOW(0, 0, 0, 0, 0);
	DrawText(lineLeft + m_textLeft, lineTop + m_lineHeight / 4.5f, const_cast<char *>(GetCaption().c_str()));
	color = active ? m_colorRectActive : m_colorRect;
	DrawRect(lineLeft, lineTop, m_lineWidth, m_lineHeight, color.r, color.g, color.b, color.a);
}

void MenuBase::MoveSelection(int direction)
{
	const int count = static_cast<int>(m_items.size());
	int index = m_activeItemIndex;
	for (int n = 0; n < count; ++n)
	{
		index = (index + direction + count) % count;
		if (m_items[index]->IsSelectable())
		{
			m_activeItemIndex = index;
			return;
		}
	}
	m_activeItemIndex = -1;
}

void MenuBase::OnDraw()
{
	if (m_items.empty()) m_activeItemIndex = -1;
	else if (m_activeItemIndex < 0 || !m_items[m_activeItemIndex]->IsSelectable())
	{
		MoveSelection(1);
		m_waitForSelectRelease = IsKeyDown(g_selectKey);
	}
	float lineTop = MenuBase_menuTop;
	const float lineLeft = MenuBase_menuLeft;
	m_itemTitle->OnDraw(lineTop, lineLeft, false);
	lineTop += m_itemTitle->GetLineHeight();
	const int first = m_activeItemIndex < 0 ? 0 : (m_activeItemIndex / MenuBase_linesPerScreen) * MenuBase_linesPerScreen;
	for (int i = first; i < first + MenuBase_linesPerScreen && i < static_cast<int>(m_items.size()); ++i)
	{
		MenuItemBase *item = m_items[i];
		item->OnDraw(lineTop, lineLeft, m_activeItemIndex == i);
		lineTop += item->GetLineHeight() - item->GetLineHeight() * MenuBase_lineOverlap;
	}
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
	if (m_activeItemIndex < 0 || m_activeItemIndex >= static_cast<int>(m_items.size())) return 0;
	if (buttons.a)
	{
		if (m_waitForSelectRelease || !m_items[m_activeItemIndex]->IsSelectable()) return 0;
		m_waitForSelectRelease = true;
		MenuInput::MenuInputBeep();
		m_items[m_activeItemIndex]->OnSelect();
	}
	else if (buttons.up || buttons.down)
	{
		MenuInput::MenuInputBeep();
		MoveSelection(buttons.up ? -1 : 1);
	}
	else return 0;
	return 150;
}

void MenuController::DrawStatusText()
{
	if (static_cast<LONG>(m_statusTextMaxTicks - GetTickCount()) > 0)
	{
		UI::SET_TEXT_SCALE(0.55, 0.55);
		UI::SET_TEXT_COLOR_RGBA(255, 255, 255, 255);
		UI::SET_TEXT_CENTRE(1);
		UI::SET_TEXT_DROPSHADOW(0, 0, 0, 0, 0);
		DrawText(0.5, 0.5, const_cast<char *>(m_statusText.c_str()));
	}
}

static const DWORD kClothingHashes[] = {
//	0xDB29AF44, // Beaver Big Vallet Hat
//	0x50BE4FDC, // Good Big Vallet Hat
	0xD27A6462, // John's Classic Hat
	0xD44F333A, // John's Gambler's Hat
//	0xDB2A60BE, // Drifter Hat
//	0x16A1F838, // Exotic Hat
//	0x33B0719D, // Wool Frock Coat
//	0x04CA5AA8, // Winter Shotgun Coat
//	0x66D34751, // Montana Coat
	0xE9F757DF, // Western Coat
//	0xB85C9551, // Gunslinger Jacket
//	0x336DCC4D, // Buckskin Hunting Jacket
//	0x8E7B25F4, // Gunslinger Vest
//	0xE38B7A07, // Thompson Vest
//	0x9F7E2464, // Buckskin King Vest
//	0x0845977D, // Ebony Outdoorsmen Vest
//	0xAD09683A, // Wrangler Vest
//	0x395C353F, // Buckskin Vest
//	0xDCF16BF7, // Frontier Vest
//	0x1A675DBF, // Legion Vest
	0x50D5054B, // Flannel Overshirt
	0xBE183EBD, // Black Half Chaps
	0xAFD21BBA, // Classic Roper Boots
	0x53CE18F9, // Rambler Boots
	0xA02BE8A3, // Plated Rambler Boots
//	0xC589C410, // Western Snake Spurs
//	0xCCD8FE3F, // Vaquero Rider Spurs
//	0x13629C06, // Vaquero Deluxe Spurs
	0x8675FB36, // Arthur's Pistol Belt
	0x2E43D36D, // Legend Of The East Gun Belt
//	0xB7BD69B6, // Nuevo Paraiso Gun Belt
	0x48FF3E48, // John's Pistol Belt
	0x893C30D0, // Arthur's Holster
	0xFFBC3D1C, // John's Holster
	0xA9CBE70B, // Legend Of The East Holster
//	0xDE5D4F11, // Nuevo Paraiso Holster
	0xEDFD6B8E, // Legend Of The East Off-Hand Holster
	0xA5A5989A, // John's Off-Hand Holster
	0xDC99106D, // Legend Of The East Satchel
	0x3EC38679, // Arthur's Satchel
	0x7AF05834, // John's Satchel
//	0xCE5DB540, // Bear Claw Talisman
//	0xDB548518, // Eagle Talon Talisman
//	0xF8C014B9, // Raven Claw Talisman
//	0xF4FBCF50, // Boar Tusk Talisman
//	0x8C4CF7A2, // Bison Horn Talisman
//	0xFC449089, // Alligator Tooth Talisman
};

static bool UnlockAllOutfits()
{
	Any characterGuid[104] = {0};
	BOOL got = ITEMS::_0x886DFD3E185C8A89(
		1, (Any*)0,
		GAMEPLAY::GET_HASH_KEY("CHARACTER"),
		GAMEPLAY::GET_HASH_KEY("SLOTID_NONE"),
		characterGuid);
	if (!got) return false;

	Any wardrobeGuid[104] = {0};
	BOOL gotWardrobe = ITEMS::_0x886DFD3E185C8A89(
		1, characterGuid,
		GAMEPLAY::GET_HASH_KEY("WARDROBE"),
		GAMEPLAY::GET_HASH_KEY("SLOTID_WARDROBE"),
		wardrobeGuid);
	if (!gotWardrobe) return false;

	int added = 0;
	const DWORD wardrobeHash = GAMEPLAY::GET_HASH_KEY("WARDROBE");
	const DWORD addReasonHash = GAMEPLAY::GET_HASH_KEY("ADD_REASON_DEFAULT");
	const DWORD outfitHash   = GAMEPLAY::GET_HASH_KEY("OUTFIT");

	for (int i = 0; i < (int)(sizeof(kClothingHashes) / sizeof(kClothingHashes[0])); i++)
	{
		DWORD hash = kClothingHashes[i];
		if (!hash || hash == 0xFFFFFFFF) continue;

		UNLOCK::_0x1B7C5ADA8A6910A0(hash, TRUE);
		UNLOCK::_0x46B901A8ECDB5A61(hash, TRUE);

		DWORD slotHash = ITEMS::_0x6452B1D357D81742(hash, wardrobeHash);
		if (slotHash == 0)
			slotHash = ITEMS::_0x6452B1D357D81742(hash, outfitHash);
		if (slotHash == 0) continue;

		Any itemGuid[104] = {0};
		BOOL ok = ITEMS::_0xCB5D11F9508A928D(1, itemGuid, wardrobeGuid, hash, slotHash, 1, addReasonHash);
		if (ok)
		{
			ITEMS::_0x734311E2852760D0(1, itemGuid, TRUE);
			added++;
		}
	}
	// The Legend Of The East Outfit
	{
		const DWORD kLegendOfTheEastOutfit = 0x7F1041CA;
		const DWORD slotWardrobe = GAMEPLAY::GET_HASH_KEY("SLOTID_WARDROBE");

		Any existing[104] = {0};
		BOOL already = ITEMS::_0x886DFD3E185C8A89(1, characterGuid, kLegendOfTheEastOutfit, slotWardrobe, existing);
		if (!already)
		{
			UNLOCK::_0x1B7C5ADA8A6910A0(kLegendOfTheEastOutfit, TRUE);
			UNLOCK::_0x46B901A8ECDB5A61(kLegendOfTheEastOutfit, TRUE);

			Any outfitGuid[104] = {0};
			BOOL ok = ITEMS::_0xCB5D11F9508A928D(1, outfitGuid, characterGuid, kLegendOfTheEastOutfit, slotWardrobe, 1, addReasonHash);
			if (ok)
			{
				ITEMS::_0x734311E2852760D0(1, outfitGuid, TRUE);
				added++;
			}
		}
	}
	ITEMS::_0x9B4E793B1CB6550A();
	return added > 0;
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

		uintptr_t pageTable = 0;
		uint32_t size = 0;
		if (!Satchel_Read(program + 0x10, pageTable) || !pageTable ||
			!Satchel_Read(program + 0x1C, size) || size < 0x1000 || size > 0x400000)
			return;

		vector<uint8_t> code(size);
		vector<uint8_t *> pages((size + 0x3FFF) >> 14);
		if (!Satchel_Read(pageTable, pages.data(), pages.size() * sizeof(pages[0]))) return;
		for (size_t i = 0; i < pages.size(); ++i)
		{
			const size_t offset = i << 14;
			const size_t length = size - offset < 0x4000 ? size - offset : 0x4000;
			if (!pages[i] || !Satchel_Read(reinterpret_cast<uintptr_t>(pages[i]), code.data() + offset, length))
				return;
		}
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
			uintptr_t pageTable = 0;
			uint32_t size = 0;
			if (!s_round || !Satchel_Read(program + 0x10, pageTable) || !pageTable ||
				!Satchel_Read(program + 0x1C, size) || size < 0x1000 || size > 0x400000)
				return;

			vector<uint8_t *> pages((size + 0x3FFF) >> 14);
			if (!Satchel_Read(pageTable, pages.data(), pages.size() * sizeof(pages[0]))) return;
			vector<uint8_t> code(size);
			for (size_t i = 0; i < pages.size(); ++i)
			{
				const size_t offset = i << 14;
				const size_t length = size - offset < 0x4000 ? size - offset : 0x4000;
				if (!pages[i] || !Satchel_Read(reinterpret_cast<uintptr_t>(pages[i]), code.data() + offset, length))
					return;
			}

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
	static constexpr uint32_t kOutfit = joaat_hash("CI_CATEGORY_WARDROBE_OUTFIT");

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
		scrNativeHandler s_original = nullptr;
		scrNativeHandler s_itemInfo = nullptr;
		scrNativeHandler s_itemCost = nullptr;
		scrNativeHandler *s_table = nullptr;
		vector<scrNativeHandler *> s_stockSlots;
		scrNativeHandler *s_incompatible = nullptr;
		bool s_active = false;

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
				info[2] != kClothing || info[1] == kOutfit)
				return false;

			ShopScript::AcquireCost cost = {};
			cost.capacity = ShopScript::kMaxCosts;
			cost.additionalCapacity = 10;
			uint64_t costArgs[] = { item, ShopScript::kShopCost, reinterpret_cast<uintptr_t>(&cost) };
			if (!Query(s_itemCost, costArgs, _countof(costArgs))) return false;
			const auto *cash = ShopScript::FindCashEntry(cost);
			return cash && static_cast<int32_t>(cash->amount) > 0;
		}

		void HandleStockRequirement(scrNativeCallContext *ctx)
		{
			if (ctx->m_ArgCount != 5)
			{
				s_original(ctx);
				return;
			}
			const uint32_t stock = ctx->GetArg<uint32_t>(0);
			const uint32_t item = ctx->GetArg<uint32_t>(1);
			auto *rule = ctx->GetArg<uint64_t *>(4);
			s_original(ctx);

			constexpr uint32_t mainStock = kIsTailor ? joaat_hash("ST_TAILOR") : joaat_hash("ST_GENERAL");
			if (!g_tailorUnlocker || !s_active || (stock != kClothingStock && stock != mainStock) ||
				!item || !rule || !*static_cast<const uint32_t *>(ctx->m_ReturnValue) || rule[2] != 1)
				return;
			const uint32_t shop = ActiveShop();
			if (!shop) return;

			if (rule[0] == kInShop)
			{
				if (!kIsTailor || stock != kClothingStock ||
					rule[1] == (shop == 17 ? joaat_hash("SHOP_BLK_TAILOR") : joaat_hash("SHOP_SDN_TAILOR")) ||
					!IsRetailGarment(item))
					return;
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
				for (auto *slot : s_stockSlots)
				{
					scrNativeHandler current = nullptr;
					if (!Satchel_Read(reinterpret_cast<uintptr_t>(slot), current) ||
						(current == FillStockRequirement && !ShopScript::ExchangeSlot(slot, current, s_original)))
						return false;
				}
			}
			if (!s_pricing.Restore(liveTable && liveTable == s_table, RoundOutfitPrice)) return false;
			s_table = nullptr;
			s_stockSlots.clear();
			return true;
		}

		bool Install(uintptr_t program, scrNativeHandler *table, uint32_t count)
		{
			const GetNativeHandlerFn lookup = ResolveNativeHandlerLookup();
			if (!lookup) return false;
			s_pricing.s_round = lookup(0xF2DB717A73826179ull);
			s_isUnlocked = lookup(0xC4B660C7B6040E75ull);
			s_original = lookup(0xE0EA5C031AE5539Full);
			if (!s_original) return false;
			if (kIsTailor)
			{
				s_itemInfo = lookup(0xFE90ABBCBFDC13B2ull);
				s_itemCost = lookup(0x74F7928816E4E181ull);
				if (!s_itemInfo || !s_itemCost) return false;
			}

			vector<scrNativeHandler> entries(count);
			if (!Satchel_Read(reinterpret_cast<uintptr_t>(table), entries.data(), entries.size() * sizeof(entries[0])))
				return false;
			vector<scrNativeHandler *> slots;
			for (size_t i = 0; i < entries.size(); ++i)
				if (entries[i] == s_original) slots.push_back(&table[i]);
			if (slots.empty()) return false;

			s_stockSlots.reserve(slots.size());
			s_table = table;
			for (auto *slot : slots)
			{
				if (!ShopScript::ExchangeSlot(slot, s_original, FillStockRequirement))
				{
					Restore(table);
					return false;
				}
				s_stockSlots.push_back(slot);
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
		vector<scrNativeHandler *> requirementSlots;
		vector<scrNativeHandler *> costSlots;
		bool active = false;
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
			if (item == donor.breed || item == donor.model) return true;
		return item == joaat_hash("HORSE_BREED_MURFREEBROOD_MANGE_01") ||
			item == joaat_hash("HORSE_BREED_MURFREEBROOD_MANGE_02") ||
			item == joaat_hash("HORSE_BREED_MURFREEBROOD_MANGE_03") ||
			item == joaat_hash("HORSE_BREED_TENNESSEEWALKER_CHESTNUT");
	}

	static bool IsEarlyPurchase(uint32_t item, uint32_t region)
	{
		if (!item || !region || IsDonorItem(item)) return false;
		if (!KnownStockRule(item) && std::none_of(s_allowedRules.begin(), s_allowedRules.end(),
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
		const auto *rule = KnownStockRule(item);
		bool met = false;
		return rule && rule->region == region && MissionRequirementMet(rule->type, rule->target, met) && !met;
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
		if (!script.active || !g_stableUnlocker) return;
		const bool returned = ctx->m_ReturnValue && *static_cast<const uint32_t *>(ctx->m_ReturnValue);
		if (!returned || !rule || !item || IsDonorItem(item)) return;

		const auto type = static_cast<uint32_t>(rule[0]);
		const auto target = static_cast<uint32_t>(rule[1]);
		const auto *known = KnownStockRule(item);
		const bool editionRule = IsBonusEditionRule(item, type);
		const bool stockRule = known && known->type == type && known->target == target;
		if (static_cast<int32_t>(rule[2]) != 1 || (stock != kStock && !editionRule && !stockRule)) return;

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
		if (live && (!RestoreSlots(script.requirementSlots, FillRequirement<Script>, s_requirement) ||
			!RestoreSlots(script.costSlots, FillCashCost<Script>, s_cashCost)))
			return false;
		if (Script != kStockScript && !script.pricing.Restore(live, RoundHorsePrice<Script>)) return false;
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
		if (!s_requirement || !s_inventoryItem || !s_group || !s_itemInfo || !s_cashCost)
			return false;

		vector<scrNativeHandler> entries(count);
		if (!Satchel_Read(reinterpret_cast<uintptr_t>(table), entries.data(), entries.size() * sizeof(entries[0])))
			return false;
		script.requirementSlots.reserve(count);
		script.costSlots.reserve(count);
		script.table = table;
		if (Script != kStockScript)
		{
			script.pricing.s_round = lookup(0xF2DB717A73826179ull);
			script.pricing.Install(program, table, entries, RoundHorsePrice<Script>, false);
		}
		const bool useCashHook = Script != kStockScript && !script.pricing.s_price.address;
		for (size_t i = 0; i < entries.size(); ++i)
		{
			if (entries[i] == s_requirement)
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
		if (script.active && enabled && script.table == table) return;
		if (script.table && !Restore<Script>(script, table)) return;
		if (!enabled || !table || table == script.incompatible) return;
		if (!Install<Script>(script, program, table, count))
			script.incompatible = table;
	}

	static void Tick()
	{
		if (!g_stableUnlocker && !s_shop.table && !s_alternateShop.table && !s_stock.table)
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
		const bool enabled = g_stableUnlocker &&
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
