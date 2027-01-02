#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "RSGHUD.generated.h"

class ARSGGameMode;
class URSGGameInstance;

UCLASS()
class REDSEAGAUNTLET_API ARSGHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawBar(float X, float Y, float W, float H, float Pct, const FLinearColor& Fill);
	void DrawPanel(float X, float Y, float W, float H);
	void DrawDeckHUD(ARSGGameMode* GM, bool bPaused);
	void DrawDeckOverlay(ARSGGameMode* GM);
	void DrawCaptured(URSGGameInstance* GI);
	void DrawComeback(URSGGameInstance* GI);
	void DrawResult(URSGGameInstance* GI);
};
