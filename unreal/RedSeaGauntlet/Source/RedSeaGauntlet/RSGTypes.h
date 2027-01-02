#pragma once

#include "CoreMinimal.h"
#include "RSGTypes.generated.h"

UENUM(BlueprintType)
enum class ERSGRole : uint8
{
	Captain,
	Pirate
};

UENUM(BlueprintType)
enum class ERSGFlow : uint8
{
	Title,
	Armory,
	Mission,
	Paused,
	Result,
	Captured
};

USTRUCT(BlueprintType)
struct FRGUpgradeDef
{
	GENERATED_BODY()

	UPROPERTY() FName Id;
	UPROPERTY() FString Name;
	UPROPERTY() FString Category;
	UPROPERTY() int32 MaxLevel = 1;
	UPROPERTY() int32 StartLevel = 0;
	UPROPERTY() TArray<int32> Costs;
	UPROPERTY() FString Description;
};

USTRUCT(BlueprintType)
struct FRGCareer
{
	GENERATED_BODY()

	UPROPERTY() int32 Version = 1;
	UPROPERTY() ERSGRole Role = ERSGRole::Captain;
	UPROPERTY() FString CommanderName = TEXT("Capt. Vance");
	UPROPERTY() int32 Cash = 15000;
	UPROPERTY() int32 TotalEarnings = 0;
	UPROPERTY() int32 MissionsCompleted = 0;
	UPROPERTY() int32 MissionsFailed = 0;
	UPROPERTY() int32 SkiffsRepelled = 0;
	UPROPERTY() int32 ShipsCaptured = 0;
	UPROPERTY() float HullHp = 220.f;
	UPROPERTY() float MaxHp = 220.f;
	UPROPERTY() TMap<FName, int32> Upgrades;

	// Ship capture and comeback
	UPROPERTY() int32 Tier = 0;
	UPROPERTY() bool bShipHeld = false;
	UPROPERTY() int32 RansomDue = 0;
	UPROPERTY() FString CaptureReason;
	UPROPERTY() int32 RansomsPaid = 0;
	UPROPERTY() int32 ShipsLost = 0;
	UPROPERTY() bool bInLaunch = false;
	UPROPERTY() int32 ComebackDone = 0;
};

USTRUCT(BlueprintType)
struct FRGCaptainStats
{
	GENERATED_BODY()

	float MaxHp = 220.f;
	float DamageReduction = 0.f;
	float MaxSpeed = 1400.f;
	float TurnRate = 28.f;
	int32 TurretCount = 1;
	float TurretFireRate = 5.6f;
	float TurretDamage = 17.f;
	int32 WireLevel = 0;
	float WaterForce = 32.f;
	float WaterRange = 6000.f;
	float WaterCooldown = 4.2f;
	int32 FlareCharges = 2;
	float FlareCooldown = 7.5f;
	float FlareRadius = 3600.f;
};

USTRUCT(BlueprintType)
struct FRGPirateStats
{
	GENERATED_BODY()

	float MaxHp = 110.f;
	float KnockbackResist = 0.f;
	float MaxSpeed = 2400.f;
	float TurnRate = 72.f;
	float FireRate = 6.8f;
	float BulletDamage = 12.f;
	int32 RpgLevel = 0;
	float RpgDamage = 0.f;
	float RpgCooldown = 99.f;
	int32 WingmanCount = 0;
};

USTRUCT(BlueprintType)
struct FRGContract
{
	GENERATED_BODY()

	FName Id;
	FString Name;
	FString Subtitle;
	FString Threat;
	int32 ThreatLevel = 1;
	float Distance = 90000.f;
	int32 BasePayout = 12000;
	int32 SkiffBonus = 1800;
	int32 TotalWaves = 3;
	TArray<int32> SkiffsPerWave;
	TArray<float> WaveAts;
	float EnemyBulletDamage = 5.f;
	float EnemyFireInterval = 1.7f;
	float BoardingRate = 6.2f;
	float TargetHp = 220.f;
	float TargetSpeed = 1100.f;
	float CaptureTime = 10.f;
	int32 RansomPayout = 14000;
	int32 Job = 0; // 0 voyage, 1 courier dash, 2 escort, 3 raider hunt
	float TimeLimit = 0.f;
};

namespace RSG
{
	inline const TArray<FRGUpgradeDef>& CaptainUpgrades()
	{
		static TArray<FRGUpgradeDef> Defs;
		if (Defs.Num() == 0)
		{
			auto Add = [&](const TCHAR* Id, const TCHAR* Name, const TCHAR* Cat, int32 Max, int32 Start, TArray<int32> Costs, const TCHAR* Desc)
			{
				FRGUpgradeDef D;
				D.Id = Id; D.Name = Name; D.Category = Cat; D.MaxLevel = Max; D.StartLevel = Start; D.Costs = MoveTemp(Costs); D.Description = Desc;
				Defs.Add(D);
			};
			Add(TEXT("barbedWire"), TEXT("Barbed / Razor Wire"), TEXT("Anti-Boarding"), 3, 0, {3500, 7500, 14000}, TEXT("Concertina wire along the gunwales. Slows boarding and cuts the number of boarders."));
			Add(TEXT("waterCannon"), TEXT("High-Pressure Water Cannons"), TEXT("Active Defense"), 3, 1, {0, 6000, 13000}, TEXT("Q / RMB blasts skiffs off the hull."));
			Add(TEXT("turrets"), TEXT("Deck .50 Cal Turrets"), TEXT("Primary Weapon"), 4, 1, {0, 8500, 16500, 28000}, TEXT("Mouse-aimed heavy tracers."));
			Add(TEXT("securityTeam"), TEXT("Armed Security Team"), TEXT("Autonomous Defense"), 3, 0, {7500, 15000, 26000}, TEXT("Contractors auto-fire on skiffs and fight beside you on deck."));
			Add(TEXT("hullArmor"), TEXT("Reinforced Hull Armor"), TEXT("Survivability"), 4, 0, {6000, 12500, 22000, 35000}, TEXT("Raises max HP and cuts incoming damage."));
			Add(TEXT("engine"), TEXT("Marine Diesel Overhaul"), TEXT("Propulsion"), 4, 0, {5500, 11000, 19500, 30000}, TEXT("Higher top speed and rudder response."));
			Add(TEXT("lrad"), TEXT("LRAD Acoustic Cannon"), TEXT("Area Denial"), 3, 0, {6500, 13000, 22500}, TEXT("Slows nearby skiffs."));
			Add(TEXT("flares"), TEXT("Flare / Chaff"), TEXT("Active Defense"), 3, 0, {4000, 8500, 15000}, TEXT("F dumps flares to break RPG locks."));
			Add(TEXT("deckKit"), TEXT("Captain's Combat Kit"), TEXT("Deck Defense"), 3, 0, {4000, 9000, 16000}, TEXT("More armor, bigger magazines, faster reloads and harder hits on deck."));
		}
		return Defs;
	}

	inline const TArray<FRGUpgradeDef>& PirateUpgrades()
	{
		static TArray<FRGUpgradeDef> Defs;
		if (Defs.Num() == 0)
		{
			auto Add = [&](const TCHAR* Id, const TCHAR* Name, const TCHAR* Cat, int32 Max, int32 Start, TArray<int32> Costs, const TCHAR* Desc)
			{
				FRGUpgradeDef D;
				D.Id = Id; D.Name = Name; D.Category = Cat; D.MaxLevel = Max; D.StartLevel = Start; D.Costs = MoveTemp(Costs); D.Description = Desc;
				Defs.Add(D);
			};
			Add(TEXT("outboards"), TEXT("Twin Outboard Engines"), TEXT("Propulsion"), 4, 1, {0, 5000, 11000, 20000}, TEXT("Faster skiff. Also speeds up captured ships."));
			Add(TEXT("hmg"), TEXT("Mounted HMG / AK Crew"), TEXT("Primary Weapon"), 4, 1, {0, 5500, 12000, 22000}, TEXT("Suppresses defenders. Mans the deck gun on captured ships."));
			Add(TEXT("rpg"), TEXT("RPG-7 Rocket Launcher"), TEXT("Heavy Weapon"), 3, 0, {4500, 10000, 18500}, TEXT("Q / RMB rockets. Pin down defenders or hit patrol boats."));
			Add(TEXT("grapples"), TEXT("Grappling Hooks & Ladders"), TEXT("Boarding Gear"), 3, 0, {3500, 8000, 15000}, TEXT("Faster capture. Slows teams retaking captured ships."));
			Add(TEXT("skiffHull"), TEXT("Reinforced Skiff Hull"), TEXT("Survivability"), 4, 0, {4000, 9000, 16500, 27000}, TEXT("Tougher skiff. Cuts damage to captured ships."));
			Add(TEXT("wingmen"), TEXT("Wingman Fast Skiffs"), TEXT("Raiding Pack"), 3, 0, {6500, 14500, 26000}, TEXT("Allied boats draw fire and escort captured ships."));
		}
		return Defs;
	}

	inline int32 UpgradeLevel(const FRGCareer& Career, FName Id)
	{
		if (const int32* Found = Career.Upgrades.Find(Id))
		{
			return *Found;
		}
		return 0;
	}

	inline FRGCaptainStats ComputeCaptain(const FRGCareer& Career)
	{
		const int32 Hull = UpgradeLevel(Career, TEXT("hullArmor"));
		const int32 Eng = UpgradeLevel(Career, TEXT("engine"));
		const int32 Tur = FMath::Max(1, UpgradeLevel(Career, TEXT("turrets")));
		const int32 Water = UpgradeLevel(Career, TEXT("waterCannon"));
		const int32 Flare = UpgradeLevel(Career, TEXT("flares"));
		FRGCaptainStats S;
		S.MaxHp = 220.f + Hull * 45.f;
		S.DamageReduction = Hull * 0.10f;
		S.MaxSpeed = 1400.f * (1.f + Eng * 0.14f);
		S.TurnRate = 28.f * (1.f + Eng * 0.14f);
		S.TurretCount = Tur;
		S.TurretFireRate = 4.f + Tur * 1.6f;
		S.TurretDamage = 14.f + Tur * 3.f;
		S.WireLevel = UpgradeLevel(Career, TEXT("barbedWire"));
		S.WaterForce = Water > 0 ? 2200.f + Water * 900.f : 0.f;
		S.WaterRange = Water > 0 ? 4800.f + Water * 1200.f : 0.f;
		S.WaterCooldown = Water > 0 ? FMath::Max(2.6f, 4.8f - Water * 0.6f) : 5.f;
		S.FlareCharges = 2 + Flare * 3;
		S.FlareCooldown = FMath::Max(3.5f, 7.5f - Flare * 1.2f);
		S.FlareRadius = 3600.f + Flare * 1200.f;
		if (Career.bInLaunch)
		{
			// borrowed work boat: quick and nimble, but lightly built
			S = FRGCaptainStats();
			S.MaxHp = 180.f;
			S.MaxSpeed = 2400.f;
			S.TurnRate = 68.f;
			S.TurretFireRate = 6.5f;
			S.TurretDamage = 17.f;
			S.WaterForce = 0.f; S.WaterRange = 0.f; S.WaterCooldown = 5.f;
			S.FlareCharges = 3; S.FlareCooldown = 6.f; S.FlareRadius = 4500.f;
		}
		return S;
	}

	inline FRGPirateStats ComputePirate(const FRGCareer& Career)
	{
		const int32 Out = FMath::Max(1, UpgradeLevel(Career, TEXT("outboards")));
		const int32 Hmg = FMath::Max(1, UpgradeLevel(Career, TEXT("hmg")));
		const int32 Rpg = UpgradeLevel(Career, TEXT("rpg"));
		const int32 Hull = UpgradeLevel(Career, TEXT("skiffHull"));
		FRGPirateStats S;
		S.MaxHp = 110.f + Hull * 30.f;
		S.KnockbackResist = Hull * 0.15f;
		S.MaxSpeed = 2200.f + Out * 280.f;
		S.TurnRate = 70.f + Out * 8.f;
		S.FireRate = 5.f + Hmg * 1.8f;
		S.BulletDamage = 8.f + Hmg * 4.f;
		S.RpgLevel = Rpg;
		S.RpgDamage = Rpg > 0 ? 45.f + Rpg * 18.f : 0.f;
		S.RpgCooldown = Rpg > 0 ? FMath::Max(4.5f, 8.5f - Rpg * 1.2f) : 99.f;
		S.WingmanCount = UpgradeLevel(Career, TEXT("wingmen"));
		return S;
	}

	inline FRGCareer NewCareer(ERSGRole Role)
	{
		FRGCareer C;
		C.Role = Role;
		const TArray<FRGUpgradeDef>& Defs = Role == ERSGRole::Pirate ? PirateUpgrades() : CaptainUpgrades();
		for (const FRGUpgradeDef& D : Defs)
		{
			C.Upgrades.Add(D.Id, D.StartLevel);
		}
		if (Role == ERSGRole::Pirate)
		{
			C.CommanderName = TEXT("Commander Abdi");
			C.Cash = 8000;
			const FRGPirateStats S = ComputePirate(C);
			C.MaxHp = C.HullHp = S.MaxHp;
		}
		else
		{
			C.CommanderName = TEXT("Capt. Vance");
			C.Cash = 15000;
			const FRGCaptainStats S = ComputeCaptain(C);
			C.MaxHp = C.HullHp = S.MaxHp;
		}
		return C;
	}

	inline FRGContract CaptainContract(int32 Index)
	{
		FRGContract C;
		switch (FMath::Clamp(Index, 0, 3))
		{
		case 1:
			C.Id = TEXT("aden_corridor"); C.Name = TEXT("Gulf of Aden Corridor"); C.Subtitle = TEXT("Dusk transit through the IRTC");
			C.Threat = TEXT("MODERATE"); C.ThreatLevel = 2; C.Distance = 110000.f; C.BasePayout = 24000; C.SkiffBonus = 2600;
			C.TotalWaves = 4; C.SkiffsPerWave = {2, 3, 3, 4}; C.WaveAts = {0.04f, 0.28f, 0.54f, 0.80f};
			C.EnemyBulletDamage = 7.f; C.EnemyFireInterval = 1.45f; C.BoardingRate = 8.f;
			break;
		case 2:
			C.Id = TEXT("bab_el_mandeb"); C.Name = TEXT("Bab el-Mandeb Gauntlet"); C.Subtitle = TEXT("Squall through the Red Sea chokepoint");
			C.Threat = TEXT("HIGH"); C.ThreatLevel = 3; C.Distance = 130000.f; C.BasePayout = 42000; C.SkiffBonus = 3800;
			C.TotalWaves = 5; C.SkiffsPerWave = {3, 3, 4, 4, 5}; C.WaveAts = {0.04f, 0.22f, 0.42f, 0.62f, 0.82f};
			C.EnemyBulletDamage = 9.f; C.EnemyFireInterval = 1.2f; C.BoardingRate = 10.f;
			break;
		case 3:
			C.Id = TEXT("night_tanker"); C.Name = TEXT("High-Risk Night Transit"); C.Subtitle = TEXT("Moonlit sprint through Pirate Alley");
			C.Threat = TEXT("EXTREME"); C.ThreatLevel = 4; C.Distance = 150000.f; C.BasePayout = 70000; C.SkiffBonus = 5500;
			C.TotalWaves = 6; C.SkiffsPerWave = {3, 4, 4, 5, 5, 6}; C.WaveAts = {0.04f, 0.20f, 0.38f, 0.56f, 0.72f, 0.86f};
			C.EnemyBulletDamage = 12.f; C.EnemyFireInterval = 1.0f; C.BoardingRate = 12.5f;
			break;
		default:
			C.Id = TEXT("coastal_run"); C.Name = TEXT("Coastal Run: Djibouti to Berbera"); C.Subtitle = TEXT("Morning transit along the Somali coast");
			C.Threat = TEXT("LOW"); C.ThreatLevel = 1; C.Distance = 90000.f; C.BasePayout = 12000; C.SkiffBonus = 1800;
			C.TotalWaves = 3; C.SkiffsPerWave = {2, 2, 3}; C.WaveAts = {0.0f, 0.40f, 0.78f};
			C.EnemyBulletDamage = 5.f; C.EnemyFireInterval = 1.7f; C.BoardingRate = 6.2f;
			break;
		}
		return C;
	}

	inline FRGContract PirateContract(int32 Index)
	{
		FRGContract C;
		switch (FMath::Clamp(Index, 0, 3))
		{
		case 1:
			C.Id = TEXT("container_feeder"); C.Name = TEXT("MV Red Horizon"); C.Subtitle = TEXT("Container feeder heading for Aden");
			C.Threat = TEXT("MODERATE"); C.ThreatLevel = 2; C.Distance = 100000.f; C.TargetHp = 320.f; C.TargetSpeed = 1200.f;
			C.CaptureTime = 13.f; C.RansomPayout = 28000;
			break;
		case 2:
			C.Id = TEXT("armed_freighter"); C.Name = TEXT("MV Iron Meridian"); C.Subtitle = TEXT("Armed freighter in heavy squalls");
			C.Threat = TEXT("HIGH"); C.ThreatLevel = 3; C.Distance = 115000.f; C.TargetHp = 440.f; C.TargetSpeed = 1350.f;
			C.CaptureTime = 16.f; C.RansomPayout = 52000;
			break;
		case 3:
			C.Id = TEXT("escorted_tanker"); C.Name = TEXT("MV Sovereign Crown"); C.Subtitle = TEXT("Night prize with a full anti-piracy suite");
			C.Threat = TEXT("EXTREME"); C.ThreatLevel = 4; C.Distance = 130000.f; C.TargetHp = 600.f; C.TargetSpeed = 1480.f;
			C.CaptureTime = 19.f; C.RansomPayout = 90000;
			break;
		default:
			C.Id = TEXT("coastal_trawler"); C.Name = TEXT("MV Al-Bahr"); C.Subtitle = TEXT("Lightly guarded freighter off Bosaso");
			C.Threat = TEXT("LOW"); C.ThreatLevel = 1; C.Distance = 85000.f; C.TargetHp = 220.f; C.TargetSpeed = 1050.f;
			C.CaptureTime = 10.f; C.RansomPayout = 14000;
			break;
		}
		return C;
	}

	constexpr int32 ComebackJobs = 3;
	constexpr int32 JobCourier = 1, JobEscort = 2, JobHunt = 3;

	inline FRGContract ComebackJob(int32 Index)
	{
		FRGContract C;
		C.Threat = TEXT("LOW"); C.ThreatLevel = 1; C.SkiffBonus = 400;
		C.EnemyBulletDamage = 3.f; C.EnemyFireInterval = 1.8f;
		switch (FMath::Clamp(Index, 0, ComebackJobs - 1))
		{
		case 0:
			C.Id = TEXT("job_courier"); C.Job = JobCourier; C.Name = TEXT("Courier Dash");
			C.Subtitle = TEXT("Rush urgent cargo through before the deadline. Time to spare pays extra.");
			C.Distance = 130000.f; C.TimeLimit = 100.f; C.BasePayout = 4000;
			C.TotalWaves = 3; C.SkiffsPerWave = {2, 2, 2}; C.WaveAts = {0.12f, 0.42f, 0.70f};
			break;
		case 1:
			C.Id = TEXT("job_escort"); C.Job = JobEscort; C.Name = TEXT("Freighter Escort");
			C.Subtitle = TEXT("Guard someone else's freighter until it reaches port.");
			C.Distance = 75000.f; C.TargetHp = 500.f; C.TargetSpeed = 1250.f; C.BasePayout = 5500;
			C.TotalWaves = 3; C.SkiffsPerWave = {2, 3, 3}; C.WaveAts = {0.10f, 0.40f, 0.68f};
			C.EnemyBulletDamage = 4.f; C.EnemyFireInterval = 1.7f;
			break;
		default:
			C.Id = TEXT("job_hunt"); C.Job = JobHunt; C.Name = TEXT("Raider Hunt");
			C.Subtitle = TEXT("Clear out a pack of raiders. Sink every boat.");
			C.Threat = TEXT("MODERATE"); C.BasePayout = 7000;
			C.TotalWaves = 3; C.SkiffsPerWave = {2, 3, 4}; C.WaveAts = {0.f, 0.f, 0.f};
			C.EnemyBulletDamage = 3.f; C.EnemyFireInterval = 1.9f;
			break;
		}
		return C;
	}

	// A battered prize still fetches half its ransom.
	inline int32 PrizeRansom(int32 Full, float Condition)
	{
		return FMath::RoundToInt(Full * (0.5f + 0.5f * FMath::Clamp(Condition, 0.f, 1.f)) / 100.f) * 100;
	}

	inline FString AnchorageName(int32 Tier)
	{
		switch (FMath::Clamp(Tier, 1, 4))
		{
		case 2: return TEXT("Smuggler's Cove");
		case 3: return TEXT("Red Cliff Anchorage");
		case 4: return TEXT("Black Sand Harbor");
		default: return TEXT("Hidden Bay");
		}
	}

	inline int32 UpgradeInvestment(const FRGCareer& Career)
	{
		int32 Sum = 0;
		for (const FRGUpgradeDef& D : CaptainUpgrades())
			for (int32 L = D.StartLevel; L < UpgradeLevel(Career, D.Id); ++L)
				if (D.Costs.IsValidIndex(L)) Sum += D.Costs[L];
		return Sum;
	}

	// 80% of the contract's pay plus 10% of what the upgrades cost, rising with every ransom paid before.
	inline int32 RansomFor(const FRGCareer& Career, const FRGContract& Contract)
	{
		const float Repeat = 1.f + 0.25f * FMath::Min(Career.RansomsPaid, 4);
		const float Raw = (Contract.BasePayout * 0.8f + UpgradeInvestment(Career) * 0.1f) * Repeat;
		return FMath::Max(500, FMath::RoundToInt(Raw / 500.f) * 500);
	}

	// Half of the purchased levels (rounded up) carry over to the replacement ship.
	inline int32 SalvagedLevel(const FRGCareer& Career, const FRGUpgradeDef& D)
	{
		const int32 Bought = FMath::Max(0, UpgradeLevel(Career, D.Id) - D.StartLevel);
		return D.StartLevel + (Bought + 1) / 2;
	}

	inline FString RankTitle(const FRGCareer& Career)
	{
		const int32 E = Career.TotalEarnings;
		if (Career.Role == ERSGRole::Pirate)
		{
			if (E >= 280000) return TEXT("Warlord of the Aden");
			if (E >= 150000) return TEXT("Boss of Bosaso");
			if (E >= 70000) return TEXT("Gulf Corsair");
			if (E >= 25000) return TEXT("Raiding Coxswain");
			return TEXT("Skiff Runner");
		}
		if (E >= 280000) return TEXT("Commodore of the Red Sea");
		if (E >= 150000) return TEXT("Senior Fleet Captain");
		if (E >= 70000) return TEXT("Corridor Veteran");
		if (E >= 25000) return TEXT("Merchant Captain");
		return TEXT("Coastal Master");
	}
}
