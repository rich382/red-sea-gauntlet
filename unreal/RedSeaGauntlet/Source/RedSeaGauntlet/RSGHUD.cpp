#include "RSGHUD.h"
#include "RSGGameInstance.h"
#include "RSGGameMode.h"
#include "RSGCaptainShip.h"
#include "RSGPirateSkiff.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "CanvasItem.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"

static void RSGRect(UCanvas* C, float X, float Y, float W, float H, const FLinearColor& Col)
{
	FCanvasTileItem Tile(FVector2D(X, Y), FVector2D(W, H), Col);
	Tile.BlendMode = SE_BLEND_Translucent;
	C->DrawItem(Tile);
}

void ARSGHUD::DrawPanel(float X, float Y, float W, float H)
{
	RSGRect(Canvas, X, Y, W, H, FLinearColor(0.01f, 0.015f, 0.02f, 0.5f));
	RSGRect(Canvas, X, Y, W, 2.f, FLinearColor(0.95f, 0.7f, 0.35f, 0.85f));
	RSGRect(Canvas, X, Y + H - 1.f, W, 1.f, FLinearColor(1.f, 1.f, 1.f, 0.12f));
}

void ARSGHUD::DrawBar(float X, float Y, float W, float H, float Pct, const FLinearColor& Fill)
{
	const float P = FMath::Clamp(Pct, 0.f, 1.f);
	const float Bh = FMath::Min(H, 8.f), By = Y + (H - Bh) * 0.5f;
	RSGRect(Canvas, X, By, W, Bh, FLinearColor(1.f, 1.f, 1.f, 0.12f));
	RSGRect(Canvas, X, By, W * P, Bh, Fill);
	for (int32 I = 1; I < 10; ++I) RSGRect(Canvas, X + W * I / 10.f, By, 1.f, Bh, FLinearColor(0, 0, 0, 0.5f));
}

void ARSGHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}
	URSGGameInstance* GI = Cast<URSGGameInstance>(GetGameInstance());
	ARSGGameMode* GM = Cast<ARSGGameMode>(GetWorld()->GetAuthGameMode());
	if (!GI)
	{
		return;
	}

	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	UFont* Font = GEngine ? GEngine->GetLargeFont() : nullptr;
	UFont* Small = GEngine ? GEngine->GetSmallFont() : nullptr;

	auto Text = [&](const FString& S, float X, float Y, const FLinearColor& C, UFont* F)
	{
		DrawText(S, FLinearColor(0, 0, 0, 0.6f), X + 1.f, Y + 1.f, F, 1.15f, false);
		DrawText(S, C, X, Y, F, 1.15f, false);
	};

	if (GI->Flow == ERSGFlow::Title)
	{
		DrawPanel(W * 0.5f - 340.f, H * 0.22f, 680.f, 340.f);
		Text(TEXT("RED SEA GAUNTLET"), W * 0.5f - 210.f, H * 0.26f, FLinearColor(0.95f, 0.86f, 0.55f), Font);
		Text(TEXT("Unreal Engine 5.8  ·  Lumen  ·  Red Sea"), W * 0.5f - 180.f, H * 0.32f, FLinearColor(0.7f, 0.82f, 0.9f), Small);
		Text(TEXT("[1]  Merchant Captain  — defend the cargo ship"), W * 0.5f - 230.f, H * 0.40f, FLinearColor::White, Small);
		Text(TEXT("[2]  Pirate Commander — raid in a fast skiff"), W * 0.5f - 230.f, H * 0.45f, FLinearColor::White, Small);
		Text(TEXT("[Enter] Captain career     [F9] Load slot 1"), W * 0.5f - 200.f, H * 0.52f, FLinearColor(0.75f, 0.8f, 0.85f), Small);
		return;
	}

	if (GI->Flow == ERSGFlow::Captured) { DrawCaptured(GI); return; }
	if ((GI->Flow == ERSGFlow::Armory || GI->Flow == ERSGFlow::Result) && GI->Career.bInLaunch)
	{
		DrawComeback(GI);
		if (GI->Flow == ERSGFlow::Result) DrawResult(GI);
		return;
	}

	if (GI->Flow == ERSGFlow::Armory || GI->Flow == ERSGFlow::Result)
	{
		DrawPanel(60.f, 50.f, 620.f, H - 100.f);
		Text(GI->Career.Role == ERSGRole::Pirate ? TEXT("PIRATE ARMORY") : TEXT("CAPTAIN ARMORY"), 84.f, 70.f, FLinearColor(0.95f, 0.86f, 0.55f), Font);
		Text(FString::Printf(TEXT("%s   %s"), *GI->Career.CommanderName, *RSG::RankTitle(GI->Career)), 84.f, 112.f, FLinearColor::White, Small);
		Text(FString::Printf(TEXT("Cash $%d    Hull %.0f / %.0f    Missions %d"), GI->Career.Cash, GI->Career.HullHp, GI->Career.MaxHp, GI->Career.MissionsCompleted), 84.f, 136.f, FLinearColor(0.7f, 0.9f, 0.8f), Small);
		const FRGContract Contract = GI->CurrentContract();
		Text(FString::Printf(TEXT("Next: %s  [%s]"), *Contract.Name, *Contract.Threat), 84.f, 162.f, FLinearColor(0.85f, 0.8f, 0.6f), Small);

		const TArray<FRGUpgradeDef>& Defs = GI->CurrentUpgrades();
		for (int32 I = 0; I < Defs.Num(); ++I)
		{
			const FRGUpgradeDef& D = Defs[I];
			const int32 Lvl = RSG::UpgradeLevel(GI->Career, D.Id);
			const int32 Cost = (Lvl < D.MaxLevel && D.Costs.IsValidIndex(Lvl)) ? D.Costs[Lvl] : 0;
			const FLinearColor C = (I == GI->ArmoryCursor) ? FLinearColor(1.f, 0.9f, 0.45f) : FLinearColor(0.85f, 0.88f, 0.9f);
			Text(FString::Printf(TEXT("%s  %s   Lv %d/%d   %s"), I == GI->ArmoryCursor ? TEXT(">") : TEXT(" "), *D.Name, Lvl, D.MaxLevel, Lvl >= D.MaxLevel ? TEXT("MAX") : *FString::Printf(TEXT("$%d"), Cost)), 84.f, 200.f + I * 28.f, C, Small);
		}
		if (Defs.IsValidIndex(GI->ArmoryCursor)) Text(Defs[GI->ArmoryCursor].Description, 84.f, 212.f + Defs.Num() * 28.f, FLinearColor(0.7f, 0.78f, 0.84f), Small);
		if (GI->Career.Role == ERSGRole::Pirate && GI->Flow == ERSGFlow::Armory)
			Text(FString::Printf(TEXT("Capture the ship and sail it to %s for up to $%d."), *RSG::AnchorageName(Contract.ThreatLevel), Contract.RansomPayout), 84.f, H - 124.f, FLinearColor(1.f, 0.8f, 0.45f), Small);
		if (GI->Career.Role == ERSGRole::Captain && GI->Flow == ERSGFlow::Armory)
			Text(TEXT("[G]  Boarding drill  -  practice defending the deck on foot"), 84.f, H - 124.f, FLinearColor(1.f, 0.8f, 0.45f), Small);
		Text(TEXT("[Up/Down] select   [B] buy   [R] repair   [Enter] sail   [F5] save"), 84.f, H - 90.f, FLinearColor(0.7f, 0.78f, 0.84f), Small);
		Text(GI->StatusLine, 84.f, H - 64.f, FLinearColor(0.6f, 0.85f, 1.f), Small);
		if (GI->Flow == ERSGFlow::Result && !GI->ResultNote.IsEmpty()) DrawResult(GI);
		else if (GI->Flow == ERSGFlow::Result)
		{
			DrawPanel(W * 0.5f - 280.f, H * 0.38f, 560.f, 140.f);
			Text(GI->ResultText, W * 0.5f - 250.f, H * 0.42f, GI->bVictory ? FLinearColor(0.5f, 1.f, 0.6f) : FLinearColor(1.f, 0.45f, 0.4f), Small);
			Text(TEXT("[Enter] return to armory"), W * 0.5f - 120.f, H * 0.48f, FLinearColor::White, Small);
		}
		return;
	}

	if (GM && GM->IsOnDeck())
	{
		DrawDeckHUD(GM, GI->Flow == ERSGFlow::Paused);
		DrawDeckOverlay(GM);
		return;
	}

	auto Status = [](const TCHAR* Name, float Cd, bool bHave) -> FString
	{
		if (!bHave) return FString::Printf(TEXT("%s [locked]"), Name);
		return Cd > 0.05f ? FString::Printf(TEXT("%s %.1fs"), Name, Cd) : FString::Printf(TEXT("%s ready"), Name);
	};
	auto Marker = [&](const FVector& World, const FLinearColor& Col, float Pct, float Range)
	{
		APlayerController* PC = GetOwningPlayerController();
		if (!PC || !PC->PlayerCameraManager) return;
		const FVector CamL = PC->PlayerCameraManager->GetCameraLocation();
		const FRotationMatrix M(PC->PlayerCameraManager->GetCameraRotation());
		const FVector D = World - CamL;
		FVector2D Sp;
		const bool bFront = FVector::DotProduct(D, M.GetUnitAxis(EAxis::X)) > 0.f;
		if (bFront && PC->ProjectWorldLocationToScreen(World, Sp, true) && Sp.X > 30 && Sp.X < W - 30 && Sp.Y > 30 && Sp.Y < H - 30)
		{
			const float X = Sp.X, Y = Sp.Y;
			DrawLine(X - 9, Y - 12, X, Y - 2, Col, 2.f); DrawLine(X + 9, Y - 12, X, Y - 2, Col, 2.f); DrawLine(X - 9, Y - 12, X + 9, Y - 12, Col, 2.f);
			if (Pct < 0.999f) { RSGRect(Canvas, X - 24, Y - 22, 48, 5, FLinearColor(0, 0, 0, 0.6f)); RSGRect(Canvas, X - 24, Y - 22, 48 * FMath::Clamp(Pct, 0.f, 1.f), 5, Col); }
			Text(FString::Printf(TEXT("%.0fm"), Range / 100.f), X + 14, Y - 16, Col, Small);
			return;
		}
		FVector2D Dir(FVector::DotProduct(D, M.GetUnitAxis(EAxis::Y)), -FVector::DotProduct(D, M.GetUnitAxis(EAxis::Z)));
		if (!bFront) Dir.Y = FMath::Abs(Dir.Y) + Dir.Size() * 0.5f;
		Dir = Dir.GetSafeNormal();
		const float Sx = (W * 0.5f - 40.f) / FMath::Max(0.001f, (float)FMath::Abs(Dir.X)), Sy = (H * 0.5f - 40.f) / FMath::Max(0.001f, (float)FMath::Abs(Dir.Y));
		const FVector2D P = FVector2D(W * 0.5f, H * 0.5f) + Dir * FMath::Min(Sx, Sy);
		const FVector2D N(-Dir.Y, Dir.X), Tip = P + Dir * 14.f, A = P - Dir * 8.f + N * 10.f, B = P - Dir * 8.f - N * 10.f;
		DrawLine(Tip.X, Tip.Y, A.X, A.Y, Col, 3.f); DrawLine(Tip.X, Tip.Y, B.X, B.Y, Col, 3.f); DrawLine(A.X, A.Y, B.X, B.Y, Col, 3.f);
	};
	const FLinearColor Hostile(1.f, 0.35f, 0.2f, 0.95f);

	if (GM && GM->bPrizeRun && GM->PlayerShip)
	{
		ARSGCaptainShip* Ship = GM->PlayerShip;
		const FLinearColor Gold(1.f, 0.82f, 0.35f, 0.95f), Ally(0.4f, 0.9f, 0.6f, 0.9f);
		// ring on the water around the anchorage
		APlayerController* PC = GetOwningPlayerController();
		if (PC && PC->PlayerCameraManager)
		{
			const FVector CamL = PC->PlayerCameraManager->GetCameraLocation(), CamF = PC->PlayerCameraManager->GetCameraRotation().Vector();
			FVector2D Prev = FVector2D::ZeroVector;
			bool bPrev = false;
			for (int32 I = 0; I <= 48; ++I)
			{
				const float A = I * 2.f * PI / 48.f;
				const FVector P = GM->Anchorage + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * GM->AnchorageRadius + FVector(0, 0, 60);
				FVector2D Sp = FVector2D::ZeroVector;
				const bool bOn = FVector::DotProduct(P - CamL, CamF) > 100.f && PC->ProjectWorldLocationToScreen(P, Sp, true);
				if (bOn && bPrev) DrawLine(Prev.X, Prev.Y, Sp.X, Sp.Y, Gold, 3.f);
				Prev = Sp; bPrev = bOn;
			}
		}
		const float Dist = GM->PrizeDistance();
		const float ToGo = FMath::Max(0.f, Dist - GM->AnchorageRadius);
		Marker(GM->Anchorage + FVector(0, 0, 1500), Gold, 1.f, ToGo);
		for (ARSGPirateSkiff* K : GM->Escorts())
			if (K && !K->bMoored && !K->bDead) Marker(K->GetActorLocation() + FVector(0, 0, 250), Ally, 1.f, FVector::Dist2D(K->GetActorLocation(), Ship->GetActorLocation()));
		for (ARSGPirateSkiff* K : GM->EnemySkiffs)
		{
			if (!K || K->bDead) continue;
			const FLinearColor Mark = K->bBoarder ? FLinearColor(1.f, 0.85f, 0.1f, 0.6f + 0.4f * FMath::Sin(GetWorld()->GetTimeSeconds() * 10.f)) : Hostile;
			Marker(K->GetActorLocation() + FVector(0, 0, 250), Mark, K->Health / FMath::Max(1.f, K->MaxHealth), FVector::Dist2D(K->GetActorLocation(), Ship->GetActorLocation()));
			if (K->bBoarder)
			{
				DrawPanel(W * 0.5f - 260.f, 166.f, 520.f, 36.f);
				Text(K->bLatched ? TEXT("THEY'RE RETAKING THE SHIP!  Knock them off with [Q] or [F]") : TEXT("RECOVERY TEAM INBOUND (yellow marker)  -  sink it"), W * 0.5f - 245.f, 175.f, FLinearColor(1.f, 0.85f, 0.2f), Small);
			}
		}
		DrawPanel(24.f, 24.f, 320.f, 132.f);
		Text(GM->ActiveContract.Name.ToUpper(), 36.f, 32.f, FLinearColor::White, Small);
		DrawBar(36.f, 54.f, 220.f, 16.f, Ship->Health / FMath::Max(1.f, Ship->MaxHealth), FLinearColor(0.35f, 0.8f, 0.6f));
		Text(FString::Printf(TEXT("%.0f / %.0f    %.0f kn"), Ship->Health, Ship->MaxHealth, FMath::Abs(Ship->Speed) / 51.4f), 36.f, 76.f, FLinearColor(0.8f, 0.88f, 0.92f), Small);
		Text(FString::Printf(TEXT("THROTTLE %.0f%%"), Ship->Throttle * 100.f), 190.f, 76.f, FLinearColor(0.8f, 0.88f, 0.92f), Small);
		Text(FString::Printf(TEXT("RANSOM  $%d"), GM->PrizeValue()), 36.f, 104.f, Gold, Small);
		Text(FString::Printf(TEXT("Ship condition %.0f%%"), GM->PrizeCondition() * 100.f), 36.f, 126.f, FLinearColor(0.8f, 0.88f, 0.92f), Small);

		DrawPanel(W * 0.5f - 230.f, 24.f, 460.f, 84.f);
		const int32 Secs = FMath::Max(0, FMath::CeilToInt(GM->PrizeLimit - GM->PrizeClock));
		Text(FString::Printf(TEXT("%s   %.0f m"), *RSG::AnchorageName(GM->ActiveContract.ThreatLevel).ToUpper(), ToGo / 100.f), W * 0.5f - 210.f, 32.f, Gold, Small);
		Text(FString::Printf(TEXT("NAVY ARRIVES   %d:%02d"), Secs / 60, Secs % 60), W * 0.5f - 210.f, 54.f, Secs <= 20 ? FLinearColor(1.f, 0.3f, 0.25f) : FLinearColor::White, Small);
		DrawBar(W * 0.5f + 50.f, 57.f, 160.f, 12.f, FMath::Clamp(1.f - ToGo / FMath::Max(1.f, GM->PrizeRunLength - GM->AnchorageRadius), 0.f, 1.f), Gold);
		Text(FString::Printf(TEXT("RETAKE THREAT   %.0f%%"), Ship->BoardingThreat), W * 0.5f - 210.f, 76.f, FLinearColor(1.f, 0.7f, 0.4f), Small);
		DrawBar(W * 0.5f + 50.f, 79.f, 160.f, 12.f, Ship->BoardingThreat / 100.f, FLinearColor(1.f, 0.5f, 0.2f));

		DrawPanel(24.f, H - 96.f, 760.f, 72.f);
		const FString FlareName = FString::Printf(TEXT("F flares (%d)"), Ship->FlaresLeft);
		const FString FlareText = Ship->FlaresLeft > 0 ? Status(*FlareName, Ship->FlareCooldown, true) : FString(TEXT("F flares (0)"));
		Text(FString::Printf(TEXT("LMB deck gun     %s     %s"), *Status(Ship->PrizeRpgDamage > 0.f ? TEXT("Q RPG") : TEXT("Q water cannon"), Ship->WaterCooldown, true), *FlareText), 36.f, H - 86.f, FLinearColor(0.85f, 0.9f, 0.95f), Small);
		Text(TEXT("W/S throttle   A/D steer   Z/C or middle mouse orbit   X reset view   wheel zoom"), 36.f, H - 58.f, FLinearColor(0.6f, 0.68f, 0.74f), Small);
	}
	else if (GI->Career.Role == ERSGRole::Captain && GM && GM->PlayerShip)
	{
		for (ARSGPirateSkiff* K : GM->EnemySkiffs)
		{
			if (!K || K->bDead) continue;
			const FLinearColor Mark = K->bBoarder ? FLinearColor(1.f, 0.85f, 0.1f, 0.6f + 0.4f * FMath::Sin(GetWorld()->GetTimeSeconds() * 10.f)) : Hostile;
			Marker(K->GetActorLocation() + FVector(0, 0, 250), Mark, K->Health / FMath::Max(1.f, K->MaxHealth), FVector::Dist2D(K->GetActorLocation(), GM->PlayerShip->GetActorLocation()));
			if (K->bBoarder)
			{
				const FString Warn = K->bLatched ? TEXT("BOARDERS ON THE HULL!  Blast them off with [Q] or [F]") : TEXT("BOARDING SKIFF INBOUND (yellow marker)  -  sink it before it latches on");
				DrawPanel(W * 0.5f - 260.f, 166.f, 520.f, 36.f);
				Text(Warn, W * 0.5f - 245.f, 175.f, FLinearColor(1.f, 0.85f, 0.2f), Small);
			}
		}
		ARSGCaptainShip* Ship = GM->PlayerShip;
		const int32 Job = GM->ActiveContract.Job;
		DrawPanel(24.f, 24.f, 320.f, Job == RSG::JobEscort ? 128.f : 92.f);
		Text(Ship->bLaunch ? TEXT("WORK BOAT") : TEXT("HULL"), 36.f, 32.f, FLinearColor::White, Small);
		if (Job == RSG::JobEscort && GM->TargetShip)
		{
			const FLinearColor Ally(0.4f, 0.9f, 0.6f, 0.95f);
			const float Hp = GM->TargetShip->Health / FMath::Max(1.f, GM->TargetShip->MaxHealth);
			Marker(GM->TargetShip->GetActorLocation() + FVector(0, 0, 2100), Ally, Hp, FVector::Dist2D(Ship->GetActorLocation(), GM->TargetShip->GetActorLocation()));
			Text(FString::Printf(TEXT("FREIGHTER  %.0f%%"), Hp * 100.f), 36.f, 104.f, Ally, Small);
			DrawBar(36.f, 126.f, 220.f, 16.f, Hp, Ally);
		}
		DrawBar(36.f, 54.f, 220.f, 16.f, Ship->Health / FMath::Max(1.f, Ship->MaxHealth), FLinearColor(0.35f, 0.8f, 0.6f));
		Text(FString::Printf(TEXT("%.0f / %.0f    %.0f kn"), Ship->Health, Ship->MaxHealth, FMath::Abs(Ship->Speed) / 51.4f), 36.f, 76.f, FLinearColor(0.8f, 0.88f, 0.92f), Small);

		DrawPanel(W * 0.5f - 210.f, 24.f, 420.f, 78.f);
		const float DistLeft = FMath::Max(0.f, GM->ActiveContract.Distance - Ship->DistanceTravelled) / 100.f;
		if (Job != 0)
		{
			const float Prog = GM->JobProgress();
			const float Left = GM->ActiveContract.Distance * (1.f - Prog) / 100.f;
			FString Top, Low;
			FLinearColor LowCol(1.f, 0.7f, 0.4f);
			if (Job == RSG::JobCourier)
			{
				const int32 Secs = FMath::Max(0, FMath::CeilToInt(GM->ActiveContract.TimeLimit - GM->MissionTime));
				Top = FString::Printf(TEXT("DELIVERY POINT   %.0f m"), Left);
				Low = FString::Printf(TEXT("TIME LEFT   %d:%02d"), Secs / 60, Secs % 60);
				if (Secs <= 15) LowCol = FLinearColor(1.f, 0.3f, 0.25f);
			}
			else if (Job == RSG::JobEscort)
			{
				Top = FString::Printf(TEXT("FREIGHTER TO PORT   %.0f m"), Left);
				Low = FString::Printf(TEXT("RAIDERS   %d"), GM->RaidersLeft());
			}
			else
			{
				Top = FString::Printf(TEXT("RAIDERS SUNK   %d / %d"), Ship->SkiffsDefeated, GM->RaidersTotal());
				Low = FString::Printf(TEXT("WAVE   %d / %d"), GM->NextWave, GM->ActiveContract.TotalWaves);
			}
			Text(Top, W * 0.5f - 190.f, 34.f, FLinearColor::White, Small);
			Text(Low, W * 0.5f - 190.f, 58.f, LowCol, Small);
			DrawBar(W * 0.5f + 30.f, 60.f, 160.f, 12.f, Prog, FLinearColor(0.4f, 0.8f, 1.f));
		}
		else
		{
		Text(FString::Printf(TEXT("DISTANCE TO PORT   %.0f m"), DistLeft), W * 0.5f - 190.f, 34.f, FLinearColor::White, Small);
		Text(FString::Printf(TEXT("BOARDING THREAT    %.0f%%"), Ship->BoardingThreat), W * 0.5f - 190.f, 58.f, FLinearColor(1.f, 0.7f, 0.4f), Small);

		DrawBar(W * 0.5f + 60.f, 60.f, 130.f, 12.f, Ship->BoardingThreat / 100.f, FLinearColor(1.f, 0.5f, 0.2f));
		}
		Text(FString::Printf(TEXT("THROTTLE %.0f%%"), Ship->Throttle * 100.f), 190.f, 76.f, FLinearColor(0.8f, 0.88f, 0.92f), Small);
		DrawPanel(24.f, H - 96.f, 760.f, 72.f);
		if (Ship->bLaunch) Text(FString::Printf(TEXT("LMB bow gun     %s"), Ship->FlaresLeft > 0 ? *Status(*FString::Printf(TEXT("F flares (%d)"), Ship->FlaresLeft), Ship->FlareCooldown, true) : TEXT("F flares (0)")), 36.f, H - 86.f, FLinearColor(0.85f, 0.9f, 0.95f), Small);
		else Text(FString::Printf(TEXT("LMB .50 cal     %s     %s"), *Status(TEXT("Q water cannon"), Ship->WaterCooldown, Ship->Stats.WaterForce > 0.f),
			Ship->FlaresLeft > 0 ? *Status(*FString::Printf(TEXT("F flares (%d)"), Ship->FlaresLeft), Ship->FlareCooldown, true) : TEXT("F flares (0)")), 36.f, H - 86.f, FLinearColor(0.85f, 0.9f, 0.95f), Small);
		Text(TEXT("W/S throttle   A/D steer   Z/C or middle mouse orbit   X reset view   wheel zoom"), 36.f, H - 58.f, FLinearColor(0.6f, 0.68f, 0.74f), Small);
	}
	else if (GM && GM->PlayerSkiff)
	{
		ARSGPirateSkiff* Skiff = GM->PlayerSkiff;
		if (GM->TargetShip) Marker(GM->TargetShip->GetActorLocation() + FVector(0, 0, 2100), Hostile, 1.f, FVector::Dist2D(Skiff->GetActorLocation(), GM->TargetShip->GetActorLocation()));
		for (ARSGPirateSkiff* K : GM->EnemySkiffs)
		{
			if (K && !K->bDead) Marker(K->GetActorLocation() + FVector(0, 0, 250), FLinearColor(0.4f, 0.9f, 0.6f, 0.9f), K->Health / FMath::Max(1.f, K->MaxHealth), FVector::Dist2D(K->GetActorLocation(), Skiff->GetActorLocation()));
		}
		DrawPanel(24.f, 24.f, 340.f, 180.f);
		Text(TEXT("SKIFF HULL"), 36.f, 32.f, FLinearColor::White, Small);
		DrawBar(36.f, 54.f, 220.f, 16.f, Skiff->Health / FMath::Max(1.f, Skiff->MaxHealth), FLinearColor(0.35f, 0.8f, 0.6f));
		if (GM->TargetShip)
		{
			Text(TEXT("TARGET SHIP"), 36.f, 76.f, FLinearColor::White, Small);
			DrawBar(36.f, 96.f, 220.f, 16.f, GM->TargetShip->Health / FMath::Max(1.f, GM->TargetShip->MaxHealth), FLinearColor(0.9f, 0.45f, 0.25f));
			Text(TEXT("DEFENDERS PINNED"), 36.f, 118.f, FLinearColor::White, Small);
			DrawBar(36.f, 138.f, 220.f, 16.f, GM->TargetShip->Suppression, FLinearColor(0.45f, 0.7f, 1.f));
			Text(FString::Printf(TEXT("RANSOM  $%d"), GM->PrizeValue()), 36.f, 168.f, FLinearColor(1.f, 0.82f, 0.35f), Small);
			if (GM->PrizeCondition() < 0.35f && !GM->TargetShip->bDead)
			{
				DrawPanel(W * 0.5f - 260.f, 166.f, 520.f, 36.f);
				Text(TEXT("HOLD FIRE!  If the ship sinks you get nothing"), W * 0.5f - 245.f, 175.f, FLinearColor(1.f, 0.4f, 0.3f), Small);
			}
		}
		DrawPanel(W * 0.5f - 200.f, 24.f, 400.f, 78.f);
		Text(FString::Printf(TEXT("CAPTURE  %.0f%%"), Skiff->CaptureProgress), W * 0.5f - 180.f, 36.f, FLinearColor(1.f, 0.85f, 0.4f), Small);
		if (GM->TargetShip)
		{
			const float DistLeft = FMath::Max(0.f, GM->ActiveContract.Distance - GM->TargetShip->DistanceTravelled) / 100.f;
			Text(FString::Printf(TEXT("TARGET ESCAPE  %.0f m"), DistLeft), W * 0.5f - 180.f, 60.f, FLinearColor::White, Small);
		}
		DrawBar(W * 0.5f + 10.f, 38.f, 170.f, 12.f, Skiff->CaptureProgress / 100.f, FLinearColor(1.f, 0.8f, 0.3f));
		DrawPanel(24.f, H - 96.f, 760.f, 72.f);
		Text(FString::Printf(TEXT("LMB bow HMG     %s     throttle %.0f%%     fire to pin defenders, close alongside to board"), *Status(TEXT("Q RPG"), Skiff->RpgCooldown, Skiff->Stats.RpgLevel > 0), Skiff->Throttle * 100.f), 36.f, H - 86.f, FLinearColor(0.85f, 0.9f, 0.95f), Small);
		Text(TEXT("W/S throttle   A/D steer   Z/C or middle mouse orbit   X reset view   wheel zoom"), 36.f, H - 58.f, FLinearColor(0.6f, 0.68f, 0.74f), Small);
	}

	if (GM && GM->CalloutTime > 0.f)
	{
		DrawPanel(W * 0.5f - 260.f, 118.f, 520.f, 40.f);
		Text(GM->Callout, W * 0.5f - 230.f, 128.f, FLinearColor(1.f, 0.9f, 0.45f), Small);
	}

	if (GI->Flow == ERSGFlow::Paused)
	{
		DrawPanel(W * 0.5f - 160.f, H * 0.45f, 320.f, 80.f);
		Text(TEXT("PAUSED"), W * 0.5f - 50.f, H * 0.47f, FLinearColor::White, Font);
		Text(TEXT("[Esc] resume"), W * 0.5f - 60.f, H * 0.52f, FLinearColor(0.8f, 0.85f, 0.9f), Small);
	}
	if (GM) DrawDeckOverlay(GM);
}
