// First-person HUD for the deck fight.
#include "RSGHUD.h"
#include "RSGGameInstance.h"
#include "RSGGameMode.h"
#include "RSGDeckFight.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "CanvasItem.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"

namespace
{
	void DRect(UCanvas* C, float X, float Y, float W, float H, const FLinearColor& Col)
	{
		if (W <= 0.f || H <= 0.f) return;
		FCanvasTileItem Tile(FVector2D(X, Y), FVector2D(W, H), Col);
		Tile.BlendMode = SE_BLEND_Translucent;
		C->DrawItem(Tile);
	}
	FLinearColor Fade(FLinearColor C, float A) { C.A *= FMath::Clamp(A, 0.f, 1.f); return C; }
	const FLinearColor CWhite(1.f, 1.f, 1.f, 0.95f), CDim(0.75f, 0.8f, 0.85f, 0.85f), CGold(1.f, 0.72f, 0.32f, 1.f);
	const FLinearColor CRed(1.f, 0.25f, 0.18f, 1.f), CGreen(0.4f, 0.95f, 0.55f, 1.f), CBlue(0.4f, 0.7f, 1.f, 1.f), CBack(0.01f, 0.015f, 0.02f, 0.5f);
}

void ARSGHUD::DrawDeckOverlay(ARSGGameMode* GM)
{
	const float W = Canvas->SizeX, H = Canvas->SizeY;
	if (GM->DeckPhase == 1)
	{
		const float P = 0.5f + 0.5f * FMath::Sin(GM->DeckClock * 10.f);
		for (int32 I = 0; I < 10; ++I)
		{
			const float St = H * 0.012f, O = I * St, K = 1.f - I / 10.f;
			const FLinearColor C(0.7f, 0.02f, 0.f, (0.25f + 0.35f * P) * K * K);
			DRect(Canvas, O, O, W - 2 * O, St, C); DRect(Canvas, O, H - O - St, W - 2 * O, St, C);
			DRect(Canvas, O, O + St, St, H - 2 * (O + St), C); DRect(Canvas, W - O - St, O + St, St, H - 2 * (O + St), C);
		}
	}
	if (GM->DeckFade > 0.f) DRect(Canvas, 0, 0, W, H, FLinearColor(0, 0, 0, FMath::Clamp(GM->DeckFade, 0.f, 1.f)));
}

void ARSGHUD::DrawDeckHUD(ARSGGameMode* GM, bool bPaused)
{
	ARSGDeckFight* F = GM->DeckFight;
	APlayerController* PC = GetOwningPlayerController();
	if (!F || !PC || !PC->PlayerCameraManager || !GEngine) return;
	const Deck::Sim& S = F->Sim;
	const float W = Canvas->SizeX, H = Canvas->SizeY, CX = W * 0.5f, CY = H * 0.5f;
	const float U = FMath::Max(0.6f, H / 1080.f);
	UFont* Font = GEngine->GetLargeFont();
	float RefW = 0.f, RefH = 0.f;
	GetTextSize(TEXT("Ag"), RefW, RefH, Font, 1.f);
	RefH = FMath::Max(RefH, 4.f);
	const float Now = GetWorld()->GetTimeSeconds();
	const float Pulse = 0.5f + 0.5f * FMath::Sin(Now * 8.f);

	// Size is the line height in 1080p pixels. Align: 0 left, 0.5 centre, 1 right.
	auto Txt = [&](const FString& Str, float X, float Y, float Size, const FLinearColor& Col, float Align = 0.f) -> float
	{
		const float Sc = Size * U / RefH;
		float Tw = 0.f, Th = 0.f;
		GetTextSize(Str, Tw, Th, Font, Sc);
		X -= Tw * Align;
		DrawText(Str, FLinearColor(0, 0, 0, 0.75f * Col.A), X + 1.5f * U, Y + 1.5f * U, Font, Sc, false);
		DrawText(Str, Col, X, Y, Font, Sc, false);
		return Tw;
	};
	auto Bar = [&](float X, float Y, float Bw, float Bh, float Pct, const FLinearColor& Col)
	{
		DRect(Canvas, X, Y, Bw, Bh, FLinearColor(0, 0, 0, 0.55f));
		DRect(Canvas, X, Y, Bw * FMath::Clamp(Pct, 0.f, 1.f), Bh, Col);
	};
	auto Panel = [&](float X, float Y, float Pw, float Ph, const FLinearColor& Edge)
	{
		DRect(Canvas, X, Y, Pw, Ph, CBack);
		DRect(Canvas, X, Y, Pw, 2.f * U, Edge);
	};
	auto Line = [&](float X0, float Y0, float X1, float Y1, const FLinearColor& Col, float T)
	{
		DrawLine(X0, Y0, X1, Y1, Col, T * U);
	};

	const FVector CamL = PC->PlayerCameraManager->GetCameraLocation();
	const FRotationMatrix CamM(PC->PlayerCameraManager->GetCameraRotation());
	auto ToScreen = [&](const Deck::V3& P, FVector2D& Out) -> bool
	{
		const FVector Wp = F->ToWorld(P);
		if (FVector::DotProduct(Wp - CamL, CamM.GetUnitAxis(EAxis::X)) <= 1.0) return false;
		return PC->ProjectWorldLocationToScreen(Wp, Out, true) && Out.X > 0 && Out.X < W && Out.Y > 0 && Out.Y < H;
	};
	// point on a ring around the crosshair, 0 = ahead
	auto Ring = [&](float RelYaw, float R) { const float A = FMath::DegreesToRadians(RelYaw); return FVector2D(CX + FMath::Sin(A) * R, CY - FMath::Cos(A) * R); };
	auto Arc = [&](float RelYaw, float R, float Span, const FLinearColor& Col, float T)
	{
		for (int32 I = 0; I < 6; ++I)
		{
			const FVector2D A = Ring(RelYaw - Span + I * Span / 3.f, R), B = Ring(RelYaw - Span + (I + 1) * Span / 3.f, R);
			Line(A.X, A.Y, B.X, B.Y, Col, T);
		}
	};
	auto Arrow = [&](const Deck::V3& P, const FLinearColor& Col, float R)
	{
		const float Rel = Deck::AngDiff(S.Yaw, Deck::YawOf(P - S.Pos));
		const FVector2D Tip = Ring(Rel, R + 16 * U), A = Ring(Rel - 4, R), B = Ring(Rel + 4, R);
		Line(Tip.X, Tip.Y, A.X, A.Y, Col, 3); Line(Tip.X, Tip.Y, B.X, B.Y, Col, 3); Line(A.X, A.Y, B.X, B.Y, Col, 3);
	};
	auto Chevron = [&](const FVector2D& P, const FLinearColor& Col)
	{
		const float X = P.X, Y = P.Y, K = 8 * U;
		Line(X - K, Y - K, X, Y, Col, 2.5f); Line(X + K, Y - K, X, Y, Col, 2.5f); Line(X - K, Y - K, X + K, Y - K, Col, 2.5f);
	};

	// ---- damage vignette ----
	const float Low = FMath::Clamp(1.f - S.Hp / 45.f, 0.f, 1.f);
	const float Vig = FMath::Clamp(S.HurtT * 0.7f + Low * (0.45f + 0.2f * Pulse) + (S.Result == 2 ? 0.8f : 0.f), 0.f, 1.f);
	if (Vig > 0.01f)
	{
		const int32 N = 14; const float Step = 11.f * U;
		for (int32 I = 0; I < N; ++I)
		{
			const float K = 1.f - (float)I / N, O = I * Step;
			const FLinearColor C(0.55f, 0.f, 0.f, 0.55f * Vig * K * K);
			DRect(Canvas, O, O, W - 2 * O, Step, C); DRect(Canvas, O, H - O - Step, W - 2 * O, Step, C);
			DRect(Canvas, O, O + Step, Step, H - 2 * (O + Step), C); DRect(Canvas, W - O - Step, O + Step, Step, H - 2 * (O + Step), C);
		}
	}

	if (!S.Result)
	{
		// ---- world markers ----
		const int32 Left = S.Remaining();
		for (int32 I = 0; I < (int32)S.Actors.size(); ++I)
		{
			const Deck::Actor& A = S.Actors[I];
			FVector2D P;
			const float Dist = (A.Pos - S.Pos).Len2() / 100.f;
			if (A.K == Deck::Sailor)
			{
				if (A.S == Deck::Dead) continue;
				const bool bDown = A.S == Deck::Downed, bHot = A.Alert > 0 && A.Hp < A.MaxHp;
				const FLinearColor C = bDown ? Fade(CRed, 0.55f + 0.45f * Pulse) : (bHot ? CGold : Fade(CGreen, 0.8f));
				const Deck::V3 At = A.Pos + Deck::V3(0, 0, bDown ? 80.f : 165.f);
				if (ToScreen(At, P))
				{
					Chevron(P, C);
					if (bDown) Txt(FString::Printf(TEXT("REVIVE %s  %.0fs"), ARSGDeckFight::CrewName(I), FMath::Max(0.f, A.Bleed)), P.X, P.Y - 38 * U, 22, C, 0.5f);
					else if (Dist < 12.f || bHot) Txt(ARSGDeckFight::CrewName(I), P.X, P.Y - 34 * U, 19, C, 0.5f);
				}
				else if (bDown || bHot) Arrow(A.Pos, C, 230 * U);
			}
			else if (A.K == Deck::Guard && A.Alive())
			{
				if (Dist < 30.f && ToScreen(A.Pos + Deck::V3(0, 0, 205), P)) Chevron(P, Fade(CBlue, 0.7f));
			}
			else if (A.K == Deck::Pirate && A.Alive())
			{
				const bool bHunt = A.Target >= 0 && A.Target < (int32)S.Actors.size() && S.Actors[A.Target].K == Deck::Sailor;
				const bool bClimb = A.S == Deck::Climbing;
				const bool bLast = Left <= 2 && S.ToSpawn == 0;
				const bool bHurt = A.Hp < A.MaxHp && A.Flinch > 0.f;
				const bool bMarked = bClimb || bHunt || bLast || (A.Hp < A.MaxHp && S.Clear(S.Eye(), A.Chest()));
				if (!bMarked)
				{
					// faint marker over boarders in plain view
					if (Dist < 40.f && ToScreen(A.Pos + Deck::V3(0, 0, A.Height() + 30.f), P) && (S.Clear(S.Eye(), A.Chest()) || S.Clear(S.Eye(), A.Eye())))
						Chevron(P, Fade(CRed, 0.6f));
					continue;
				}
				const Deck::V3 At = bClimb ? A.From + Deck::V3(0, 0, 220) : A.Pos + Deck::V3(0, 0, A.Height() + 35.f);
				if (ToScreen(At, P))
				{
					Chevron(P, CRed);
					if (A.Hp < A.MaxHp || bHurt) Bar(P.X - 26 * U, P.Y - 22 * U, 52 * U, 5 * U, A.Hp / A.MaxHp, CRed);
					else if (bClimb) Txt(TEXT("BOARDING"), P.X, P.Y - 34 * U, 18, CRed, 0.5f);
					else if (bHunt) Txt(TEXT("HUNTING CREW"), P.X, P.Y - 34 * U, 18, CGold, 0.5f);
				}
				else if (bClimb || bHunt || bLast) Arrow(A.Pos, Fade(bHunt ? CGold : CRed, 0.85f), 260 * U);
			}
		}
		if (S.Hp < 60.f || S.Armor <= 0.f)
			for (int32 I = 0; I < Deck::NumKits; ++I)
			{
				FVector2D P;
				const Deck::V3 At(Deck::KitAt[I][0], Deck::KitAt[I][1], 120);
				if (S.KitCool[I] <= 0 && ToScreen(At, P)) Txt(FString::Printf(TEXT("+ SUPPLY %.0fm"), (At - S.Pos).Len2() / 100.f), P.X, P.Y, 18, CGreen, 0.5f);
			}

		// ---- crosshair ----
		const float Hip = 1.f - FMath::Clamp(S.Ads * 2.f, 0.f, 1.f);
		if (Hip > 0.f && S.ReloadT <= 0.f)
		{
			const float Gap = FMath::Tan(FMath::DegreesToRadians(S.Spread())) / FMath::Tan(FMath::DegreesToRadians(F->ViewFov() * 0.5f)) * CX + 5 * U;
			const float L = 11 * U, T = 2 * U;
			const FLinearColor C = Fade(CWhite, Hip * (1.f - S.Sprint * 0.7f));
			auto Tick4 = [&](float X, float Y, float Bw, float Bh) { DRect(Canvas, X - 1, Y - 1, Bw + 2, Bh + 2, Fade(FLinearColor(0, 0, 0, 0.5f), Hip)); DRect(Canvas, X, Y, Bw, Bh, C); };
			Tick4(CX + Gap, CY - T / 2, L, T); Tick4(CX - Gap - L, CY - T / 2, L, T);
			Tick4(CX - T / 2, CY + Gap, T, L); Tick4(CX - T / 2, CY - Gap - L, T, L);
			DRect(Canvas, CX - T / 2, CY - T / 2, T, T, C);
		}
		if (S.Ads > 0.6f && S.ReloadT <= 0.f)
		{
			// keep the true aim point visible through the sights
			const float K = FMath::Clamp((S.Ads - 0.6f) / 0.4f, 0.f, 1.f), T = 4 * U;
			DRect(Canvas, CX - T / 2 - 1, CY - T / 2 - 1, T + 2, T + 2, FLinearColor(0, 0, 0, 0.5f * K));
			DRect(Canvas, CX - T / 2, CY - T / 2, T, T, S.Cur == 0 ? FLinearColor(1.f, 0.12f, 0.08f, K) : Fade(CWhite, K));
		}
		if (S.HitT > 0.f || S.KillT > 0.f)
		{
			const bool bKill = S.KillT > 0.f;
			const FLinearColor C = bKill ? CRed : (S.HitHead ? CGold : CWhite);
			const float A0 = 8 * U, A1 = (bKill ? 22 : 16) * U;
			for (int32 I = 0; I < 4; ++I)
			{
				const float Sx = (I & 1) ? 1.f : -1.f, Sy = (I & 2) ? 1.f : -1.f;
				Line(CX + Sx * A0, CY + Sy * A0, CX + Sx * A1, CY + Sy * A1, C, bKill ? 3.f : 2.f);
			}
		}
		for (const Deck::HitMark& M : S.Marks) Arc(Deck::AngDiff(S.Yaw, M.Yaw), 170 * U, 14.f, Fade(CRed, M.T / 0.8f), 7.f);

		// ---- prompts ----
		if (S.UseTarget >= 0)
		{
			Txt(FString::Printf(TEXT("Hold [E] to revive %s"), ARSGDeckFight::CrewName(S.UseTarget)), CX, CY + 90 * U, 26, CWhite, 0.5f);
			Bar(CX - 120 * U, CY + 126 * U, 240 * U, 8 * U, S.UseT, CGreen);
		}
		else if (S.ReloadT > 0.f)
		{
			Txt(TEXT("RELOADING"), CX, CY + 70 * U, 20, CDim, 0.5f);
			Bar(CX - 60 * U, CY + 98 * U, 120 * U, 4 * U, 1.f - S.ReloadT / S.ReloadTime(S.Cur), CWhite);
		}
		else if (S.Mag[S.Cur] == 0 && S.Res[S.Cur] == 0) Txt(TEXT("OUT OF AMMO - PRESS 3 FOR SIDEARM"), CX, CY + 70 * U, 22, CRed, 0.5f);
		else if (S.Mag[S.Cur] <= S.MagSize(S.Cur) / 4) Txt(TEXT("[R] RELOAD"), CX, CY + 70 * U, 20, CGold, 0.5f);
	}

	// ---- compass ----
	{
		const float Half = 300 * U, Span = 90.f, Y = 22 * U;
		DRect(Canvas, CX - Half, Y, Half * 2, 34 * U, FLinearColor(0, 0, 0, 0.35f));
		const TCHAR* Names[4] = { TEXT("BOW"), TEXT("STARBOARD"), TEXT("STERN"), TEXT("PORT") };
		for (int32 D = 0; D < 360; D += 15)
		{
			const float Rel = Deck::AngDiff(S.Yaw, (float)D);
			if (FMath::Abs(Rel) > Span) continue;
			const float X = CX + Rel / Span * Half;
			if (D % 90 == 0) Txt(Names[D / 90], X, Y + 6 * U, 20, D == 180 ? CGreen : CWhite, 0.5f);
			else DRect(Canvas, X, Y + 22 * U, 2 * U, 10 * U, Fade(CWhite, 0.5f));
		}
		for (const Deck::Actor& A : S.Actors)
		{
			if (!A.Alive() || A.K != Deck::Pirate) continue;
			const float Rel = FMath::Clamp(Deck::AngDiff(S.Yaw, Deck::YawOf(A.Pos - S.Pos)), -Span, Span);
			DRect(Canvas, CX + Rel / Span * Half - 4 * U, Y + 36 * U, 8 * U, 8 * U, CRed);
		}
		DRect(Canvas, CX - 1 * U, Y - 4 * U, 2 * U, 8 * U, CGold);
		Txt(FString::Printf(TEXT("%sWAVE %d/%d     BOARDERS LEFT  %d"), F->bDrill ? TEXT("DRILL     ") : TEXT(""), (int32)S.Wave, (int32)S.Waves, (int32)S.Remaining()), CX, Y + 52 * U, 24, CWhite, 0.5f);
	}

	// ---- crew roster ----
	{
		const float X = 28 * U, Y = 28 * U, Pw = 290 * U;
		const int32 Guards = S.Count(Deck::Guard, false);
		Panel(X, Y, Pw, (48 + 34 * Deck::NumCrew + (Guards ? 30 : 0)) * U, CGreen);
		Txt(FString::Printf(TEXT("CREW  %d/%d"), (int32)S.CrewLeft(), (int32)Deck::NumCrew), X + 14 * U, Y + 10 * U, 22, CWhite);
		for (int32 I = 0; I < Deck::NumCrew && I < (int32)S.Actors.size(); ++I)
		{
			const Deck::Actor& A = S.Actors[I];
			const float Ry = Y + (44 + 34 * I) * U;
			const bool bDead = A.S == Deck::Dead, bDown = A.S == Deck::Downed;
			Txt(ARSGDeckFight::CrewName(I), X + 14 * U, Ry, 20, bDead ? Fade(CDim, 0.5f) : (bDown ? CRed : CWhite));
			if (bDead) Txt(TEXT("LOST"), X + Pw - 14 * U, Ry, 20, Fade(CRed, 0.7f), 1.f);
			else if (bDown) Txt(FString::Printf(TEXT("DOWN %.0fs"), FMath::Max(0.f, A.Bleed)), X + Pw - 14 * U, Ry, 20, Fade(CRed, 0.6f + 0.4f * Pulse), 1.f);
			else Bar(X + 160 * U, Ry + 8 * U, 116 * U, 8 * U, A.Hp / A.MaxHp, A.Hp < 40 ? CGold : CGreen);
		}
		if (Guards) Txt(FString::Printf(TEXT("Security  %d/%d"), (int32)S.Count(Deck::Guard), Guards), X + 14 * U, Y + (46 + 34 * Deck::NumCrew) * U, 20, CBlue);
	}

	// ---- feed ----
	for (int32 I = 0; I < F->FeedLines.Num(); ++I)
	{
		const FRSGFeedLine& L = F->FeedLines[F->FeedLines.Num() - 1 - I];
		Txt(L.Text, W - 30 * U, (30 + 28 * I) * U, 21, Fade(L.Color, L.Time), 1.f);
	}

	// ---- vitals ----
	{
		const float X = 28 * U, Y = H - 128 * U;
		Panel(X, Y, 380 * U, 100 * U, S.Hp < 35 ? CRed : CWhite);
		Txt(FString::Printf(TEXT("%d"), FMath::CeilToInt(FMath::Max(0.f, S.Hp))), X + 16 * U, Y + 18 * U, 56, S.Hp < 35 ? CRed : CWhite);
		Txt(TEXT("ARMOR"), X + 130 * U, Y + 14 * U, 16, CDim);
		Bar(X + 130 * U, Y + 34 * U, 232 * U, 8 * U, S.MaxArmor > 0 ? S.Armor / S.MaxArmor : 0.f, CBlue);
		Txt(TEXT("HEALTH"), X + 130 * U, Y + 50 * U, 16, CDim);
		Bar(X + 130 * U, Y + 70 * U, 232 * U, 12 * U, S.Hp / S.MaxHp, S.Hp < 35 ? CRed : CGreen);
	}

	// ---- weapon ----
	{
		const float Pw = 340 * U, X = W - Pw - 28 * U, Y = H - 158 * U;
		Panel(X, Y, Pw, 130 * U, CGold);
		Txt(FString(ANSI_TO_TCHAR(Deck::WDef(S.Cur).Name)), X + 16 * U, Y + 12 * U, 22, CGold);
		const bool bLow = S.Mag[S.Cur] <= S.MagSize(S.Cur) / 4;
		const float Tw = Txt(FString::Printf(TEXT("%d"), (int32)S.Mag[S.Cur]), X + 16 * U, Y + 38 * U, 56, bLow ? CRed : CWhite);
		Txt(S.Cur == 2 ? FString(TEXT("/ --")) : FString::Printf(TEXT("/ %d"), (int32)S.Res[S.Cur]), X + 26 * U + Tw, Y + 64 * U, 26, CDim);
		for (int32 I = 0; I < Deck::NumWeapons; ++I)
			Txt(FString::Printf(TEXT("%d %s"), I + 1, ANSI_TO_TCHAR(Deck::WDef(I).Name)), X + (16 + 108 * I) * U, Y + 102 * U, 17, I == S.Cur ? CWhite : Fade(CDim, 0.6f));
	}

	// ---- banner ----
	if (F->BannerTime > 0.f && !S.Result)
	{
		const float A = FMath::Clamp(F->BannerTime / 0.5f, 0.f, 1.f);
		DRect(Canvas, CX - 460 * U, H * 0.2f - 10 * U, 920 * U, 58 * U, FLinearColor(0, 0, 0, 0.4f * A));
		Txt(F->Banner, CX, H * 0.2f, 36, Fade(CGold, A), 0.5f);
	}

	const TCHAR* Help1 = TEXT("WASD move    Shift sprint    Ctrl/C crouch    Space jump    LMB fire    RMB aim    R reload");
	const TCHAR* Help2 = TEXT("1/2/3 or wheel switch weapon    Hold E revive crew    [ ] mouse sensitivity    P pause");
	if (!S.Result && !bPaused && S.Time < 12.f)
	{
		const float A = FMath::Clamp((12.f - S.Time) / 2.f, 0.f, 1.f);
		DRect(Canvas, CX - 470 * U, H - 96 * U, 940 * U, 68 * U, Fade(CBack, A));
		Txt(Help1, CX, H - 88 * U, 20, Fade(CWhite, A), 0.5f);
		Txt(Help2, CX, H - 60 * U, 20, Fade(CDim, A), 0.5f);
	}

	// ---- debrief ----
	if (S.Result)
	{
		const float A = FMath::Clamp((S.EndT - 0.4f) / 0.6f, 0.f, 1.f);
		const bool bWon = S.Result == 1;
		const FLinearColor C = bWon ? CGreen : CRed;
		const float Pw = 560 * U, Ph = 330 * U, X = CX - Pw / 2, Y = CY - Ph / 2;
		DRect(Canvas, X, Y, Pw, Ph, FLinearColor(0.01f, 0.015f, 0.02f, 0.75f * A));
		DRect(Canvas, X, Y, Pw, 3 * U, Fade(C, A));
		Txt(bWon ? TEXT("DECK SECURED") : (S.Result == 2 ? TEXT("YOU HAVE FALLEN") : TEXT("THE CREW IS LOST")), CX, Y + 22 * U, 44, Fade(C, A), 0.5f);
		auto Row = [&](int32 I, const TCHAR* K, const FString& V)
		{
			Txt(K, X + 60 * U, Y + (100 + 34 * I) * U, 24, Fade(CDim, A));
			Txt(V, X + Pw - 60 * U, Y + (100 + 34 * I) * U, 24, Fade(CWhite, A), 1.f);
		};
		Row(0, TEXT("Boarders stopped"), FString::Printf(TEXT("%d / %d"), (int32)S.Kills, (int32)S.Total));
		Row(1, TEXT("Crew saved"), FString::Printf(TEXT("%d / %d"), (int32)S.CrewLeft(), (int32)Deck::NumCrew));
		Row(2, TEXT("Accuracy"), FString::Printf(TEXT("%d%%"), S.Shots ? FMath::RoundToInt(100.f * S.Hits / S.Shots) : 0));
		Row(3, TEXT("Headshot kills"), FString::Printf(TEXT("%d"), (int32)S.Heads));
		Row(4, TEXT("Time"), FString::Printf(TEXT("%d:%02d"), (int32)S.Time / 60, (int32)S.Time % 60));
		const FString Foot = F->bDrill ? FString(TEXT("Training drill complete")) : (bWon ? FString::Printf(TEXT("Crew bonus +$%d  -  returning to the helm"), F->Bonus) : FString(TEXT("The pirates have taken the ship")));
		Txt(Foot, CX, Y + Ph - 44 * U, 22, Fade(CGold, A), 0.5f);
	}

	if (bPaused)
	{
		DRect(Canvas, 0, 0, W, H, FLinearColor(0, 0, 0, 0.6f));
		Txt(TEXT("PAUSED"), CX, CY - 110 * U, 54, CWhite, 0.5f);
		Txt(TEXT("[P] or [Esc] resume"), CX, CY - 30 * U, 26, CWhite, 0.5f);
		Txt(F->bDrill ? TEXT("[Backspace] end drill") : TEXT("[Backspace] surrender (fails the mission)"), CX, CY + 8 * U, 24, CGold, 0.5f);
		Txt(Help1, CX, CY + 80 * U, 20, CDim, 0.5f);
		Txt(Help2, CX, CY + 110 * U, 20, CDim, 0.5f);
	}
}
