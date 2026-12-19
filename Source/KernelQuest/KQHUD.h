// Kernel Quest - interface complète dessinée sur le Canvas (aucun asset UMG requis)
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "KQHUD.generated.h"

class AKQGameMode;
class UFont;
struct FKQCombatant;

UENUM()
enum class EKQAlign : uint8
{
	Left,
	Center,
	Right
};

UCLASS()
class AKQHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	UPROPERTY()
	TArray<TObjectPtr<UFont>> Fonts;

	TArray<float> FontHeights;

	UPROPERTY()
	TObjectPtr<AKQGameMode> GM;

	float Scale = 1.f;
	float OffsetX = 0.f;
	float OffsetY = 0.f;
	float Time = 0.f;

	// --- Primitives (coordonnées virtuelles 1920x1080)
	void EnsureFonts();
	UFont* PickFont(float PixelSize, float& OutScale) const;
	void FillScreen(const FLinearColor& Color);
	void Rect(float X, float Y, float W, float H, const FLinearColor& Color);
	void Frame(float X, float Y, float W, float H, const FLinearColor& Fill, const FLinearColor& Border, float Thickness = 3.f);
	void Txt(const FString& Text, float X, float Y, float Size, const FLinearColor& Color, EKQAlign Align = EKQAlign::Left, bool bShadow = true);
	float TextWidth(const FString& Text, float Size);
	TArray<FString> WrapText(const FString& Text, float Size, float MaxWidth);
	float WrappedTxt(const FString& Text, float X, float Y, float Size, float MaxWidth, const FLinearColor& Color, float LineSpacing = 1.25f);
	void Bar(float X, float Y, float W, float H, float Ratio, const FLinearColor& Color, const FString& Label = FString());
	FString Truncate(const FString& Text, float Size, float MaxWidth);

	// --- Écrans
	void DrawTitle();
	void DrawClassSelect();
	void DrawExploration();
	void DrawMinimap(float X, float Y, float MaxW, float MaxH);
	void DrawDialogue();
	void DrawMenu();
	void DrawMenuStatus(float X, float Y, float W, float H);
	void DrawMenuItems(float X, float Y, float W, float H);
	void DrawMenuEquipment(float X, float Y, float W, float H);
	void DrawMenuSkills(float X, float Y, float W, float H);
	void DrawMenuQuests(float X, float Y, float W, float H);
	void DrawMenuSystem(float X, float Y, float W, float H);
	void DrawShop();
	void DrawCombat();
	void DrawEnemyWindow(const FKQCombatant& Enemy, int32 Index, float X, float Y, float W, float H, bool bTargeted);
	void DrawStatuses(const FKQCombatant& C, float X, float Y);
	void DrawGameOver();
	void DrawEnding();
	void DrawToasts();
	void DrawBinaryRain(const FLinearColor& Color, float Speed);
	void DrawList(const TArray<FString>& Lines, int32 Cursor, float X, float Y, float W, float Size, float RowH,
		int32 MaxRows, const TArray<FLinearColor>* Colors = nullptr);
};
