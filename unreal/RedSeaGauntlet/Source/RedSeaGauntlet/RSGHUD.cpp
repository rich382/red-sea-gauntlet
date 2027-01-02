#include "RSGHUD.h"
#include "RSGGameInstance.h"
#include "RSGGameMode.h"
#include "RSGCaptainShip.h"
#include "RSGPirateSkiff.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "CanvasItem.h"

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
		Text(TEXT("[Up/Down] select   [B] buy   [R] repair   [Enter] sail   [F5] save"), 84.f, H - 90.f, FLinearColor(0.7f, 0.78f, 0.84f), Small);
		Text(GI->StatusLine, 84.f, H - 64.f, FLinearColor(0.6f, 0.85f, 1.f), Small);
		if (GI->Flow == ERSGFlow::Result)
		{
			DrawPanel(W * 0.5f - 280.f, H * 0.38f, 560.f, 140.f);
			Text(GI->ResultText, W * 0.5f - 250.f, H * 0.42f, GI->bVictory ? FLinearColor(0.5f, 1.f, 0.6f) : FLinearColor(1.f, 0.45f, 0.4f), Small);
			Text(TEXT("[Enter] return to armory"), W * 0.5f - 120.f, H * 0.48f, FLinearColor::White, Small);
		}
		return;
	}

	if (GI->Career.Role == ERSGRole::Captain && GM && GM->PlayerShip)
	{
		ARSGCaptainShip* Ship = GM->PlayerShip;
		DrawPanel(24.f, 24.f, 320.f, 92.f);
		Text(TEXT("HULL"), 36.f, 32.f, FLinearColor::White, Small);
		DrawBar(36.f, 54.f, 220.f, 16.f, Ship->Health / FMath::Max(1.f, Ship->MaxHealth), FLinearColor(0.35f, 0.8f, 0.6f));
		Text(FString::Printf(TEXT("%.0f / %.0f    %.0f kn"), Ship->Health, Ship->MaxHealth, FMath::Abs(Ship->Speed) / 51.4f), 36.f, 76.f, FLinearColor(0.8f, 0.88f, 0.92f), Small);

		DrawPanel(W * 0.5f - 210.f, 24.f, 420.f, 78.f);
		const float DistLeft = FMath::Max(0.f, GM->ActiveContract.Distance - Ship->DistanceTravelled) / 100.f;
		Text(FString::Printf(TEXT("DISTANCE TO PORT   %.0f m"), DistLeft), W * 0.5f - 190.f, 34.f, FLinearColor::White, Small);
		Text(FString::Printf(TEXT("BOARDING THREAT    %.0f%%"), Ship->BoardingThreat), W * 0.5f - 190.f, 58.f, FLinearColor(1.f, 0.7f, 0.4f), Small);

		DrawPanel(24.f, H - 78.f, 720.f, 54.f);
		Text(FString::Printf(TEXT("LMB .50 cal    Q water cannon    F flares (%d)    WASD helm"), Ship->FlaresLeft), 36.f, H - 60.f, FLinearColor(0.85f, 0.9f, 0.95f), Small);
	}
	else if (GM && GM->PlayerSkiff)
	{
		ARSGPirateSkiff* Skiff = GM->PlayerSkiff;
		DrawPanel(24.f, 24.f, 340.f, 110.f);
		Text(TEXT("SKIFF HULL"), 36.f, 32.f, FLinearColor::White, Small);
		DrawBar(36.f, 54.f, 220.f, 16.f, Skiff->Health / FMath::Max(1.f, Skiff->MaxHealth), FLinearColor(0.35f, 0.8f, 0.6f));
		if (GM->TargetShip)
		{
			Text(TEXT("TARGET SHIP"), 36.f, 76.f, FLinearColor::White, Small);
			DrawBar(36.f, 96.f, 220.f, 16.f, GM->TargetShip->Health / FMath::Max(1.f, GM->TargetShip->MaxHealth), FLinearColor(0.9f, 0.45f, 0.25f));
		}
		DrawPanel(W * 0.5f - 200.f, 24.f, 400.f, 78.f);
		Text(FString::Printf(TEXT("CAPTURE  %.0f%%"), Skiff->CaptureProgress), W * 0.5f - 180.f, 36.f, FLinearColor(1.f, 0.85f, 0.4f), Small);
		if (GM->TargetShip)
		{
			const float DistLeft = FMath::Max(0.f, GM->ActiveContract.Distance - GM->TargetShip->DistanceTravelled) / 100.f;
			Text(FString::Printf(TEXT("TARGET ESCAPE  %.0f m"), DistLeft), W * 0.5f - 180.f, 60.f, FLinearColor::White, Small);
		}
		DrawPanel(24.f, H - 78.f, 640.f, 54.f);
		Text(TEXT("LMB bow HMG    Q RPG    close alongside to board"), 36.f, H - 60.f, FLinearColor(0.85f, 0.9f, 0.95f), Small);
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
}
