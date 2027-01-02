#include "RSGGameInstance.h"
#include "RSGSaveGame.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"

void URSGGameInstance::Init()
{
	Super::Init();
	Career = RSG::NewCareer(ERSGRole::Captain);
	bScreenshotRun = FParse::Param(FCommandLine::Get(), TEXT("RSGShot"));
	bDeckTest = FParse::Param(FCommandLine::Get(), TEXT("RSGDeckTest"));
	if (UGameplayStatics::DoesSaveGameExist(TEXT("RSG_Auto"), 0))
	{
		LoadCareer(0);
	}
}

void URSGGameInstance::StartCareer(ERSGRole Role)
{
	Career = RSG::NewCareer(Role);
	ContractIndex = 0;
	ArmoryCursor = 0;
	Flow = ERSGFlow::Armory;
	StatusLine = Role == ERSGRole::Pirate
		? TEXT("Pirate career launched out of Bosaso.")
		: TEXT("Merchant career commissioned.");
	SaveCareer(0);
}

bool URSGGameInstance::SaveCareer(int32 Slot)
{
	if (bScreenshotRun || bDeckTest)
	{
		return true;
	}
	URSGSaveGame* Save = Cast<URSGSaveGame>(UGameplayStatics::CreateSaveGameObject(URSGSaveGame::StaticClass()));
	if (!Save)
	{
		return false;
	}
	Save->Career = Career;
	Save->SavedAt = FDateTime::UtcNow().ToIso8601();
	const FString Name = Slot <= 0 ? TEXT("RSG_Auto") : FString::Printf(TEXT("RSG_Slot%d"), Slot);
	const bool bOk = UGameplayStatics::SaveGameToSlot(Save, Name, 0);
	StatusLine = bOk ? TEXT("Career saved.") : TEXT("Save failed.");
	return bOk;
}

bool URSGGameInstance::LoadCareer(int32 Slot)
{
	const FString Name = Slot <= 0 ? TEXT("RSG_Auto") : FString::Printf(TEXT("RSG_Slot%d"), Slot);
	if (!UGameplayStatics::DoesSaveGameExist(Name, 0))
	{
		StatusLine = TEXT("No save in that slot.");
		return false;
	}
	if (URSGSaveGame* Save = Cast<URSGSaveGame>(UGameplayStatics::LoadGameFromSlot(Name, 0)))
	{
		Career = Save->Career;
		Flow = ERSGFlow::Armory;
		StatusLine = TEXT("Career loaded.");
		return true;
	}
	return false;
}

const TArray<FRGUpgradeDef>& URSGGameInstance::CurrentUpgrades() const
{
	return Career.Role == ERSGRole::Pirate ? RSG::PirateUpgrades() : RSG::CaptainUpgrades();
}

FRGContract URSGGameInstance::CurrentContract() const
{
	return Career.Role == ERSGRole::Pirate ? RSG::PirateContract(ContractIndex) : RSG::CaptainContract(ContractIndex);
}

int32 URSGGameInstance::RepairCost() const
{
	const float MaxHp = Career.Role == ERSGRole::Pirate ? RSG::ComputePirate(Career).MaxHp : RSG::ComputeCaptain(Career).MaxHp;
	const int32 Missing = FMath::Max(0, FMath::CeilToInt(MaxHp - Career.HullHp));
	const int32 Rate = Career.Role == ERSGRole::Pirate ? 25 : 40;
	return Missing * Rate;
}

bool URSGGameInstance::RepairHull()
{
	const float MaxHp = Career.Role == ERSGRole::Pirate ? RSG::ComputePirate(Career).MaxHp : RSG::ComputeCaptain(Career).MaxHp;
	const int32 Cost = RepairCost();
	if (Cost <= 0)
	{
		StatusLine = TEXT("Hull already at 100%.");
		return false;
	}
	if (Career.Cash < Cost)
	{
		StatusLine = TEXT("Insufficient funds for repair.");
		return false;
	}
	Career.Cash -= Cost;
	Career.HullHp = MaxHp;
	Career.MaxHp = MaxHp;
	StatusLine = FString::Printf(TEXT("Hull repaired for $%d."), Cost);
	SaveCareer(0);
	return true;
}

bool URSGGameInstance::BuyHighlightedUpgrade()
{
	const TArray<FRGUpgradeDef>& Defs = CurrentUpgrades();
	if (!Defs.IsValidIndex(ArmoryCursor))
	{
		return false;
	}
	const FRGUpgradeDef& Def = Defs[ArmoryCursor];
	const int32 Level = RSG::UpgradeLevel(Career, Def.Id);
	if (Level >= Def.MaxLevel)
	{
		StatusLine = TEXT("Already at max level.");
		return false;
	}
	const int32 Cost = Def.Costs.IsValidIndex(Level) ? Def.Costs[Level] : 0;
	if (Career.Cash < Cost)
	{
		StatusLine = TEXT("Insufficient funds.");
		return false;
	}
	const float PrevMax = Career.Role == ERSGRole::Pirate ? RSG::ComputePirate(Career).MaxHp : RSG::ComputeCaptain(Career).MaxHp;
	Career.Cash -= Cost;
	Career.Upgrades.Add(Def.Id, Level + 1);
	const float NewMax = Career.Role == ERSGRole::Pirate ? RSG::ComputePirate(Career).MaxHp : RSG::ComputeCaptain(Career).MaxHp;
	Career.MaxHp = NewMax;
	if (NewMax > PrevMax)
	{
		Career.HullHp += (NewMax - PrevMax);
	}
	StatusLine = FString::Printf(TEXT("Upgraded %s to Lv.%d."), *Def.Name, Level + 1);
	SaveCareer(0);
	return true;
}

void URSGGameInstance::ApplyMissionResult(bool bWon, float RemainingHp, int32 SkiffsDefeated, const FString& Reason)
{
	bVictory = bWon;
	const FRGContract Contract = CurrentContract();
	const float MaxHp = Career.Role == ERSGRole::Pirate ? RSG::ComputePirate(Career).MaxHp : RSG::ComputeCaptain(Career).MaxHp;
	Career.MaxHp = MaxHp;
	if (bWon)
	{
		Career.MissionsCompleted += 1;
		LastPayout = Career.Role == ERSGRole::Pirate
			? Contract.RansomPayout
			: Contract.BasePayout + SkiffsDefeated * Contract.SkiffBonus + DeckBonus;
		Career.Cash += LastPayout;
		Career.TotalEarnings += LastPayout;
		Career.HullHp = FMath::Clamp(RemainingHp, 15.f, MaxHp);
		if (Career.Role == ERSGRole::Captain)
		{
			Career.SkiffsRepelled += SkiffsDefeated;
		}
		else
		{
			Career.ShipsCaptured += 1;
		}
		ContractIndex = FMath::Min(ContractIndex + 1, 3);
		ResultText = FString::Printf(TEXT("SUCCESS  %s   +$%d"), *Contract.Name, LastPayout);
	}
	else
	{
		Career.MissionsFailed += 1;
		LastPayout = Career.Role == ERSGRole::Pirate ? 2000 : 3500;
		Career.Cash += LastPayout;
		Career.HullHp = MaxHp * 0.55f;
		ResultText = FString::Printf(TEXT("FAILED  %s  (%s)  salvage +$%d"), *Contract.Name, *Reason, LastPayout);
	}
	Flow = ERSGFlow::Result;
	SaveCareer(0);
}
