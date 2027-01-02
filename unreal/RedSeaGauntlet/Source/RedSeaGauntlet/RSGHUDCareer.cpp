// Menus for a captured ship and the comeback jobs that follow losing it.
#include "RSGHUD.h"
#include "RSGGameInstance.h"
#include "RSGGameMode.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "CanvasItem.h"

namespace
{
	void KRect(UCanvas* C, float X, float Y, float W, float H, const FLinearColor& Col)
	{
		if (W <= 0.f || H <= 0.f) return;
		FCanvasTileItem Tile(FVector2D(X, Y), FVector2D(W, H), Col);
		Tile.BlendMode = SE_BLEND_Translucent;
		C->DrawItem(Tile);
	}
	const FLinearColor KWhite(1.f, 1.f, 1.f, 0.95f), KDim(0.72f, 0.78f, 0.84f, 0.95f), KGold(1.f, 0.72f, 0.32f, 1.f);
	const FLinearColor KRed(1.f, 0.32f, 0.24f, 1.f), KGreen(0.4f, 0.95f, 0.55f, 1.f), KOff(0.45f, 0.48f, 0.52f, 0.9f), KBack(0.01f, 0.015f, 0.02f, 0.86f);
}

#define CAREER_HUD_SETUP \
	const float W = Canvas->SizeX, H = Canvas->SizeY, CX = W * 0.5f; \
	const float U = FMath::Max(0.6f, FMath::Min(H / 1080.f, W / 1400.f)); \
	UFont* Font = GEngine->GetLargeFont(); \
	float RefW = 0.f, RefH = 0.f; \
	GetTextSize(TEXT("Ag"), RefW, RefH, Font, 1.f); \
	RefH = FMath::Max(RefH, 4.f); \
	const FRGCareer& C = GI->Career; \
	auto Txt = [&](const FString& Str, float X, float Y, float Size, const FLinearColor& Col, float Align = 0.f) \
	{ \
		const float Sc = Size * U / RefH; \
		float Tw = 0.f, Th = 0.f; \
		GetTextSize(Str, Tw, Th, Font, Sc); \
		X -= Tw * Align; \
		DrawText(Str, FLinearColor(0, 0, 0, 0.7f * Col.A), X + 1.5f * U, Y + 1.5f * U, Font, Sc, false); \
		DrawText(Str, Col, X, Y, Font, Sc, false); \
	};

void ARSGHUD::DrawCaptured(URSGGameInstance* GI)
{
	if (!GEngine) return;
	CAREER_HUD_SETUP
	KRect(Canvas, 0, 0, W, H, FLinearColor(0.05f, 0.f, 0.f, 0.6f));
	const float Pw = 1000 * U, Ph = 700 * U, X = CX - Pw / 2, Y = (H - Ph) / 2;
	KRect(Canvas, X, Y, Pw, Ph, KBack);
	KRect(Canvas, X, Y, Pw, 4 * U, KRed);
	Txt(TEXT("YOUR SHIP HAS BEEN CAPTURED"), CX, Y + 28 * U, 46, KRed, 0.5f);
	Txt(C.CaptureReason, CX, Y + 88 * U, 24, KDim, 0.5f);
	Txt(FString::Printf(TEXT("Cash on hand   $%d"), C.Cash), CX, Y + 124 * U, 28, KGreen, 0.5f);

	auto Card = [&](int32 I, const TCHAR* Key, const TCHAR* Title, const FString& Price, const FString& L1, const FString& L2, bool bOn, const FLinearColor& Edge)
	{
		const float Bx = X + 40 * U, By = Y + (180 + I * 150) * U, Bw = Pw - 80 * U, Bh = 134 * U;
		KRect(Canvas, Bx, By, Bw, Bh, FLinearColor(1, 1, 1, bOn ? 0.07f : 0.03f));
		KRect(Canvas, Bx, By, 5 * U, Bh, bOn ? Edge : KOff);
		Txt(FString::Printf(TEXT("[%s]  %s"), Key, Title), Bx + 26 * U, By + 14 * U, 32, bOn ? KWhite : KOff);
		Txt(Price, Bx + Bw - 24 * U, By + 14 * U, 32, bOn ? Edge : KOff, 1.f);
		Txt(L1, Bx + 26 * U, By + 62 * U, 23, bOn ? KDim : KOff);
		Txt(L2, Bx + 26 * U, By + 94 * U, 23, bOn ? KDim : KOff);
	};
	const bool bAfford = C.Cash >= C.RansomDue;
	Card(0, TEXT("1"), TEXT("PAY THE RANSOM"), FString::Printf(TEXT("$%d"), C.RansomDue),
		TEXT("Guaranteed. You keep the ship, every upgrade and your contract tier."),
		bAfford ? FString(TEXT("Each ransom you pay makes the next one 25% more expensive.")) : FString::Printf(TEXT("You are $%d short."), C.RansomDue - C.Cash),
		bAfford, KGold);
	Card(1, TEXT("2"), TEXT("HIRE AN ELITE CREW"), TEXT("LOCKED"),
		TEXT("Lead a strike team to take the ship back by force."),
		TEXT("Coming in a later update."), false, KDim);
	Card(2, TEXT("3"), GI->bConfirmAbandon ? TEXT("PRESS AGAIN TO CONFIRM") : TEXT("ABANDON THE SHIP"), TEXT("FREE"),
		FString::Printf(TEXT("Work %d low-paying jobs in a small boat to earn a new ship."), RSG::ComebackJobs),
		TEXT("Half your upgrades carry over, and you drop one contract tier."), true, KRed);
	Txt(GI->StatusLine, CX, Y + Ph - 54 * U, 25, GI->bConfirmAbandon ? KRed : KGold, 0.5f);
}

void ARSGHUD::DrawComeback(URSGGameInstance* GI)
{
	if (!GEngine) return;
	CAREER_HUD_SETUP
	const float X = 60 * U, Y = 60 * U, Pw = 860 * U, Ph = 640 * U;
	KRect(Canvas, X, Y, Pw, Ph, KBack);
	KRect(Canvas, X, Y, Pw, 4 * U, KGold);
	Txt(TEXT("WORKING YOUR WAY BACK"), X + 30 * U, Y + 24 * U, 40, KGold);
	Txt(FString::Printf(TEXT("%s     Cash $%d     Borrowed work boat"), *C.CommanderName, C.Cash), X + 30 * U, Y + 80 * U, 24, KGreen);
	for (int32 I = 0; I < RSG::ComebackJobs; ++I)
	{
		const FRGContract J = RSG::ComebackJob(I);
		const bool bDone = I < C.ComebackDone, bNow = I == C.ComebackDone;
		const float Bx = X + 30 * U, By = Y + (130 + I * 120) * U, Bw = Pw - 60 * U;
		KRect(Canvas, Bx, By, Bw, 106 * U, FLinearColor(1, 1, 1, bNow ? 0.09f : 0.03f));
		KRect(Canvas, Bx, By, 5 * U, 106 * U, bDone ? KGreen : (bNow ? KGold : KOff));
		Txt(FString::Printf(TEXT("%d.  %s"), I + 1, *J.Name), Bx + 24 * U, By + 14 * U, 30, bNow ? KWhite : KOff);
		Txt(bDone ? FString(TEXT("DONE")) : FString::Printf(TEXT("$%d"), J.BasePayout), Bx + Bw - 20 * U, By + 14 * U, 30, bDone ? KGreen : (bNow ? KGold : KOff), 1.f);
		Txt(J.Subtitle, Bx + 24 * U, By + 60 * U, 22, bNow ? KDim : KOff);
	}
	Txt(TEXT("Repairs are free. Ship upgrades are locked until you finish."), X + 30 * U, Y + 500 * U, 22, KDim);
	Txt(TEXT("[Enter] sail     [G] boarding drill     [F5] save"), X + 30 * U, Y + 548 * U, 24, KWhite);
	Txt(GI->StatusLine, X + 30 * U, Y + 590 * U, 21, FLinearColor(0.6f, 0.85f, 1.f));
	(void)CX;
}

void ARSGHUD::DrawResult(URSGGameInstance* GI)
{
	if (!GEngine) return;
	CAREER_HUD_SETUP
	(void)C;
	const FLinearColor Edge = GI->bVictory ? KGreen : KRed;
	const float Pw = 1000 * U, Ph = 190 * U, X = CX - Pw / 2, Y = H - Ph - 150 * U;
	KRect(Canvas, X, Y, Pw, Ph, KBack);
	KRect(Canvas, X, Y, Pw, 4 * U, Edge);
	Txt(GI->ResultText, CX, Y + 26 * U, GI->ResultText.Len() > 50 ? 26 : 32, Edge, 0.5f);
	Txt(GI->ResultNote, CX, Y + 82 * U, 25, KWhite, 0.5f);
	Txt(TEXT("[Enter] continue"), CX, Y + 136 * U, 24, KDim, 0.5f);
}

#undef CAREER_HUD_SETUP
