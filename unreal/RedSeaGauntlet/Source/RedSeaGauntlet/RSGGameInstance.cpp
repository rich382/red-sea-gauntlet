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
	bCareerTest = FParse::Param(FCommandLine::Get(), TEXT("RSGCareerTest"));
	bPrizeTest = FParse::Param(FCommandLine::Get(), TEXT("RSGPrizeTest"));
	bDeckTest = bCareerTest || bPrizeTest || FParse::Param(FCommandLine::Get(), TEXT("RSGDeckTest"));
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
	bConfirmAbandon = false;
	ResultNote.Empty();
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
	Career.Tier = ContractIndex;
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
		ContractIndex = FMath::Clamp(Career.Tier, 0, 3);
		ArmoryCursor = 0;
		bConfirmAbandon = false;
		CapturedClock = 0.f;
		ResultNote.Empty();
		Flow = Career.bShipHeld ? ERSGFlow::Captured : ERSGFlow::Armory;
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
	if (Career.Role == ERSGRole::Captain && Career.bInLaunch) return RSG::ComebackJob(Career.ComebackDone);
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
	if (Career.bInLaunch)
	{
		StatusLine = TEXT("Upgrades are locked until you have a ship again.");
		return false;
	}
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
	ResultNote.Empty();
	const FRGContract Contract = CurrentContract();
	const float MaxHp = Career.Role == ERSGRole::Pirate ? RSG::ComputePirate(Career).MaxHp : RSG::ComputeCaptain(Career).MaxHp;
	Career.MaxHp = MaxHp;
	if (bWon)
	{
		Career.MissionsCompleted += 1;
		LastPayout = Career.Role == ERSGRole::Pirate
			? FMath::Max(0, Contract.RansomPayout + DeckBonus)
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
		if (Career.bInLaunch)
		{
			Career.HullHp = MaxHp;
			if (++Career.ComebackDone >= RSG::ComebackJobs)
			{
				for (const FRGUpgradeDef& D : RSG::CaptainUpgrades()) Career.Upgrades.Add(D.Id, RSG::SalvagedLevel(Career, D));
				Career.bInLaunch = false;
				Career.ComebackDone = 0;
				ContractIndex = FMath::Max(0, ContractIndex - 1);
				Career.MaxHp = Career.HullHp = RSG::ComputeCaptain(Career).MaxHp;
				ResultNote = TEXT("You've earned a new ship. Your freighter contracts are open again.");
			}
			else ResultNote = FString::Printf(TEXT("Comeback job %d of %d done. Your boat was repaired for free."), Career.ComebackDone, RSG::ComebackJobs);
		}
		else ContractIndex = FMath::Min(ContractIndex + 1, 3);
		ResultText = FString::Printf(TEXT("SUCCESS  %s   +$%d"), *Contract.Name, LastPayout);
	}
	else
	{
		Career.MissionsFailed += 1;
		LastPayout = bNoSalvage ? 0 : (Career.bInLaunch ? 1000 : (Career.Role == ERSGRole::Pirate ? 2000 : 3500));
		Career.Cash += LastPayout;
		Career.HullHp = Career.bInLaunch ? MaxHp : MaxHp * 0.55f;
		if (Career.bInLaunch) ResultNote = TEXT("Your boat was repaired for free. Try the job again.");
		ResultText = FString::Printf(TEXT("FAILED  %s  (%s)  salvage +$%d"), *Contract.Name, *Reason, LastPayout);
	}
	if (bNoSalvage) ResultText = FString::Printf(TEXT("FAILED  %s  (%s)  no payout"), *Contract.Name, *Reason);
	bNoSalvage = false;
	Flow = ERSGFlow::Result;
	SaveCareer(0);
}

void URSGGameInstance::CaptureShip(float RemainingHp, const FString& Reason)
{
	const FRGContract Contract = CurrentContract();
	bVictory = false;
	LastPayout = 0;
	ResultNote.Empty();
	Career.MissionsFailed += 1;
	Career.MaxHp = RSG::ComputeCaptain(Career).MaxHp;
	Career.HullHp = FMath::Clamp(RemainingHp, 15.f, Career.MaxHp);
	Career.bShipHeld = true;
	Career.RansomDue = RSG::RansomFor(Career, Contract);
	Career.CaptureReason = FString::Printf(TEXT("%s  -  %s"), *Contract.Name, *Reason);
	bConfirmAbandon = false;
	CapturedClock = 0.f;
	Flow = ERSGFlow::Captured;
	SaveCareer(0);
	StatusLine.Empty();
}

bool URSGGameInstance::PayRansom()
{
	if (!Career.bShipHeld) return false;
	bConfirmAbandon = false;
	if (Career.Cash < Career.RansomDue)
	{
		StatusLine = FString::Printf(TEXT("You need $%d more to pay the ransom."), Career.RansomDue - Career.Cash);
		return false;
	}
	Career.Cash -= Career.RansomDue;
	Career.RansomsPaid += 1;
	Career.bShipHeld = false;
	bVictory = false;
	LastPayout = 0;
	ResultText = FString::Printf(TEXT("RANSOM PAID  -$%d"), Career.RansomDue);
	ResultNote = TEXT("Your ship, crew and upgrades are back. The next ransom will cost more.");
	Career.RansomDue = 0;
	Flow = ERSGFlow::Result;
	SaveCareer(0);
	return true;
}

bool URSGGameInstance::AbandonShip()
{
	if (!Career.bShipHeld) return false;
	if (!bConfirmAbandon)
	{
		bConfirmAbandon = true;
		StatusLine = TEXT("Press [3] again to give up the ship for good.");
		return false;
	}
	bConfirmAbandon = false;
	Career.bShipHeld = false;
	Career.RansomDue = 0;
	Career.ShipsLost += 1;
	Career.bInLaunch = true;
	Career.ComebackDone = 0;
	Career.MaxHp = Career.HullHp = RSG::ComputeCaptain(Career).MaxHp;
	bVictory = false;
	LastPayout = 0;
	ResultText = TEXT("SHIP LOST");
	ResultNote = FString::Printf(TEXT("Finish %d jobs in a borrowed boat to earn a new ship."), RSG::ComebackJobs);
	Flow = ERSGFlow::Result;
	SaveCareer(0);
	return true;
}
