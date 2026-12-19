// Kernel Quest - interface complète dessinée sur le Canvas (aucun asset UMG requis)
#include "KQHUD.h"
#include "KQUtils.h"
#include "KQCombat.h"
#include "KQDatabase.h"
#include "KQGameMode.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"

namespace
{
	const FLinearColor ColPanel(0.015f, 0.03f, 0.06f, 0.92f);
	const FLinearColor ColBorder(0.1f, 0.85f, 0.7f, 1.f);
	const FLinearColor ColAccent(0.25f, 1.f, 0.85f, 1.f);
	const FLinearColor ColYellow(1.f, 0.85f, 0.3f, 1.f);
	const FLinearColor ColRed(1.f, 0.3f, 0.3f, 1.f);
	const FLinearColor ColGreen(0.35f, 1.f, 0.45f, 1.f);
	const FLinearColor ColGrey(0.55f, 0.6f, 0.66f, 1.f);
	const FLinearColor ColWhite(0.95f, 0.97f, 1.f, 1.f);
	const FLinearColor ColHP(0.2f, 0.85f, 0.35f, 1.f);
	const FLinearColor ColRAM(0.3f, 0.55f, 1.f, 1.f);
	const FLinearColor ColXP(0.9f, 0.7f, 0.15f, 1.f);

	constexpr float VW = 1920.f;
	constexpr float VH = 1080.f;

	FLinearColor WithAlpha(FLinearColor C, float A)
	{
		C.A = A;
		return C;
	}

	float SafeRatio(int32 A, int32 B)
	{
		return B > 0 ? FMath::Clamp(static_cast<float>(A) / static_cast<float>(B), 0.f, 1.f) : 0.f;
	}
}

// ===========================================================================
// Point d'entrée
// ===========================================================================
void AKQHUD::DrawHUD()
{
	Super::DrawHUD();

	UWorld* World = GetWorld();
	if (!Canvas || !World)
	{
		return;
	}
	GM = World->GetAuthGameMode<AKQGameMode>();
	if (!GM)
	{
		return;
	}

	Scale = FMath::Min(Canvas->ClipX / VW, Canvas->ClipY / VH);
	OffsetX = (Canvas->ClipX - VW * Scale) * 0.5f;
	OffsetY = (Canvas->ClipY - VH * Scale) * 0.5f;
	Time = World->GetRealTimeSeconds();

	EnsureFonts();
	if (Fonts.Num() == 0)
	{
		return;
	}

	switch (GM->State)
	{
	case EKQGameState::Title:
		DrawTitle();
		break;
	case EKQGameState::ClassSelect:
		DrawClassSelect();
		break;
	case EKQGameState::Exploration:
		DrawExploration();
		break;
	case EKQGameState::Dialogue:
		DrawExploration();
		DrawDialogue();
		break;
	case EKQGameState::Menu:
		DrawExploration();
		DrawMenu();
		break;
	case EKQGameState::Shop:
		DrawExploration();
		DrawShop();
		break;
	case EKQGameState::Combat:
		DrawCombat();
		break;
	case EKQGameState::GameOver:
		DrawGameOver();
		break;
	case EKQGameState::Ending:
		DrawEnding();
		break;
	}

	DrawToasts();

	if (GM->FadeAlpha > 0.f)
	{
		FillScreen(FLinearColor(0.f, 0.f, 0.f, FMath::Clamp(GM->FadeAlpha, 0.f, 1.f)));
	}
}

// ===========================================================================
// Primitives
// ===========================================================================
void AKQHUD::EnsureFonts()
{
	if (Fonts.Num() > 0)
	{
		return;
	}
	UFont* Base = GEngine ? GEngine->GetLargeFont() : nullptr;
	if (!Base)
	{
		return;
	}

	// Les polices "Runtime" peuvent être rasterisées à n'importe quelle taille :
	// on en prépare plusieurs pour un texte net quelle que soit la résolution.
	if (Base->FontCacheType == EFontCacheType::Runtime)
	{
		const int32 Sizes[] = { 12, 18, 26, 38, 56, 84 };
		for (const int32 Size : Sizes)
		{
			UFont* Font = DuplicateObject<UFont>(Base, this);
			Font->LegacyFontSize = Size;
			Fonts.Add(Font);
		}
	}
	else
	{
		Fonts.Add(Base);
	}

	FontHeights.Reset();
	for (UFont* Font : Fonts)
	{
		float W = 0.f;
		float H = 0.f;
		GetTextSize(TEXT("Ag"), W, H, Font, 1.f);
		FontHeights.Add(FMath::Max(1.f, H));
	}
}

UFont* AKQHUD::PickFont(float PixelSize, float& OutScale) const
{
	if (Fonts.Num() == 0)
	{
		OutScale = 1.f;
		return nullptr;
	}
	int32 Best = Fonts.Num() - 1;
	for (int32 i = 0; i < Fonts.Num(); ++i)
	{
		if (FontHeights[i] >= PixelSize * 0.95f)
		{
			Best = i;
			break;
		}
	}
	OutScale = PixelSize / FontHeights[Best];
	return Fonts[Best];
}

void AKQHUD::FillScreen(const FLinearColor& Color)
{
	DrawRect(Color, 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);
}

void AKQHUD::Rect(float X, float Y, float W, float H, const FLinearColor& Color)
{
	DrawRect(Color, OffsetX + X * Scale, OffsetY + Y * Scale, W * Scale, H * Scale);
}

void AKQHUD::Frame(float X, float Y, float W, float H, const FLinearColor& Fill, const FLinearColor& Border, float Thickness)
{
	Rect(X, Y, W, H, Fill);
	Rect(X, Y, W, Thickness, Border);
	Rect(X, Y + H - Thickness, W, Thickness, Border);
	Rect(X, Y, Thickness, H, Border);
	Rect(X + W - Thickness, Y, Thickness, H, Border);
}

void AKQHUD::Txt(const FString& Text, float X, float Y, float Size, const FLinearColor& Color, EKQAlign Align, bool bShadow)
{
	if (Text.IsEmpty())
	{
		return;
	}
	float FontScale = 1.f;
	UFont* Font = PickFont(Size * Scale, FontScale);
	if (!Font)
	{
		return;
	}
	float W = 0.f;
	float H = 0.f;
	GetTextSize(Text, W, H, Font, FontScale);

	float PX = OffsetX + X * Scale;
	const float PY = OffsetY + Y * Scale;
	if (Align == EKQAlign::Center)
	{
		PX -= W * 0.5f;
	}
	else if (Align == EKQAlign::Right)
	{
		PX -= W;
	}

	if (bShadow)
	{
		const float S = FMath::Max(1.f, 2.f * Scale);
		DrawText(Text, FLinearColor(0.f, 0.f, 0.f, Color.A * 0.85f), PX + S, PY + S, Font, FontScale);
	}
	DrawText(Text, Color, PX, PY, Font, FontScale);
}

float AKQHUD::TextWidth(const FString& Text, float Size)
{
	float FontScale = 1.f;
	UFont* Font = PickFont(Size * Scale, FontScale);
	if (!Font || Text.IsEmpty())
	{
		return 0.f;
	}
	float W = 0.f;
	float H = 0.f;
	GetTextSize(Text, W, H, Font, FontScale);
	return W / FMath::Max(Scale, 0.01f);
}

TArray<FString> AKQHUD::WrapText(const FString& Text, float Size, float MaxWidth)
{
	TArray<FString> Lines;
	TArray<FString> Words;
	Text.ParseIntoArray(Words, TEXT(" "), true);

	FString Current;
	for (const FString& Word : Words)
	{
		const FString Candidate = Current.IsEmpty() ? Word : Current + TEXT(" ") + Word;
		if (!Current.IsEmpty() && TextWidth(Candidate, Size) > MaxWidth)
		{
			Lines.Add(Current);
			Current = Word;
		}
		else
		{
			Current = Candidate;
		}
	}
	if (!Current.IsEmpty())
	{
		Lines.Add(Current);
	}
	return Lines;
}

float AKQHUD::WrappedTxt(const FString& Text, float X, float Y, float Size, float MaxWidth, const FLinearColor& Color, float LineSpacing)
{
	const TArray<FString> Lines = WrapText(Text, Size, MaxWidth);
	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		Txt(Lines[i], X, Y + i * Size * LineSpacing, Size, Color);
	}
	return Lines.Num() * Size * LineSpacing;
}

FString AKQHUD::Truncate(const FString& Text, float Size, float MaxWidth)
{
	if (TextWidth(Text, Size) <= MaxWidth)
	{
		return Text;
	}
	FString Result = Text;
	while (Result.Len() > 1 && TextWidth(Result + TEXT("..."), Size) > MaxWidth)
	{
		Result.LeftChopInline(1);
	}
	return Result + TEXT("...");
}

void AKQHUD::Bar(float X, float Y, float W, float H, float Ratio, const FLinearColor& Color, const FString& Label)
{
	Rect(X, Y, W, H, FLinearColor(0.f, 0.f, 0.f, 0.7f));
	Rect(X, Y, W * FMath::Clamp(Ratio, 0.f, 1.f), H, Color);
	Rect(X, Y, W * FMath::Clamp(Ratio, 0.f, 1.f), H * 0.35f, WithAlpha(FLinearColor::White, 0.18f));
	Rect(X, Y + H - 2.f, W, 2.f, WithAlpha(Color, 0.6f));
	if (!Label.IsEmpty())
	{
		Txt(Label, X + W * 0.5f, Y + H * 0.08f, H * 0.82f, ColWhite, EKQAlign::Center);
	}
}

void AKQHUD::DrawList(const TArray<FString>& Lines, int32 Cursor, float X, float Y, float W, float Size, float RowH,
	int32 MaxRows, const TArray<FLinearColor>* Colors)
{
	const int32 Num = Lines.Num();
	const int32 First = Cursor >= MaxRows ? Cursor - MaxRows + 1 : 0;
	for (int32 Row = 0; Row < MaxRows && First + Row < Num; ++Row)
	{
		const int32 Index = First + Row;
		const float RowY = Y + Row * RowH;
		const bool bSelected = Index == Cursor;
		FLinearColor Color = (Colors && Colors->IsValidIndex(Index)) ? (*Colors)[Index] : ColWhite;
		if (bSelected)
		{
			Rect(X - 12.f, RowY - 4.f, W, RowH - 4.f, WithAlpha(ColAccent, 0.16f));
			Rect(X - 12.f, RowY - 4.f, 4.f, RowH - 4.f, ColAccent);
			if (!Colors)
			{
				Color = ColYellow;
			}
		}
		Txt((bSelected ? TEXT("> ") : TEXT("  ")) + Truncate(Lines[Index], Size, W - 40.f), X, RowY, Size, Color);
	}
	if (First > 0)
	{
		Txt(TEXT("^"), X + W - 40.f, Y - RowH * 0.55f, Size * 0.8f, ColGrey);
	}
	if (First + MaxRows < Num)
	{
		Txt(TEXT("v"), X + W - 40.f, Y + MaxRows * RowH - RowH * 0.4f, Size * 0.8f, ColGrey);
	}
}

void AKQHUD::DrawBinaryRain(const FLinearColor& Color, float Speed)
{
	const int32 Columns = 48;
	const int32 Trail = 10;
	for (int32 Col = 0; Col < Columns; ++Col)
	{
		const float Seed = FMath::Frac(FMath::Sin(Col * 12.9898f) * 43758.5453f);
		const float ColumnSpeed = (90.f + Seed * 160.f) * Speed;
		const float HeadY = FMath::Fmod(Time * ColumnSpeed + Seed * 1400.f, 1400.f) - 200.f;
		for (int32 K = 0; K < Trail; ++K)
		{
			const float Y = HeadY - K * 34.f;
			if (Y < -40.f || Y > VH)
			{
				continue;
			}
			const bool bOne = ((Col * 31 + K * 17 + static_cast<int32>(Time * 5.f)) % 3) == 0;
			const float Alpha = K == 0 ? 0.85f : 0.45f * (1.f - static_cast<float>(K) / Trail);
			Txt(bOne ? TEXT("1") : TEXT("0"), 20.f + Col * 40.f, Y, 26.f, WithAlpha(Color, Alpha), EKQAlign::Left, false);
		}
	}
}

// ===========================================================================
// Écran titre et choix de classe
// ===========================================================================
void AKQHUD::DrawTitle()
{
	FillScreen(FLinearColor(0.f, 0.008f, 0.02f, 1.f));
	DrawBinaryRain(FLinearColor(0.1f, 0.9f, 0.4f, 1.f), 1.f);

	const float Pulse = 0.85f + 0.15f * FMath::Sin(Time * 2.f);
	Txt(TEXT("KERNEL QUEST"), VW * 0.5f, 190.f, 140.f, WithAlpha(ColAccent, Pulse), EKQAlign::Center);
	Txt(TEXT("Un RPG au coeur de la machine"), VW * 0.5f, 355.f, 36.f, ColGrey, EKQAlign::Center);

	const TArray<FString> Options = GM->GetTitleOptions();
	Frame(VW * 0.5f - 300.f, 470.f, 600.f, 80.f + Options.Num() * 70.f, ColPanel, ColBorder);
	for (int32 i = 0; i < Options.Num(); ++i)
	{
		const bool bSelected = i == GM->TitleCursor;
		const FString Label = bSelected ? FString::Printf(TEXT("> %s <"), *Options[i]) : Options[i];
		Txt(Label, VW * 0.5f, 505.f + i * 70.f, 42.f, bSelected ? ColYellow : ColWhite, EKQAlign::Center);
	}

	Txt(TEXT("ZQSD / Flèches : naviguer     Entrée / Espace : valider"), VW * 0.5f, 980.f, 24.f, ColGrey, EKQAlign::Center);
	Txt(TEXT("v1.0 - Unreal Engine 5"), VW - 30.f, 1035.f, 20.f, WithAlpha(ColGrey, 0.7f), EKQAlign::Right);
}

void AKQHUD::DrawClassSelect()
{
	FillScreen(FLinearColor(0.f, 0.008f, 0.02f, 1.f));
	DrawBinaryRain(FLinearColor(0.1f, 0.5f, 0.9f, 1.f), 0.5f);

	Txt(TEXT("Choisissez votre profil"), VW * 0.5f, 60.f, 60.f, ColAccent, EKQAlign::Center);

	const FKQDatabase& DB = FKQDatabase::Get();
	for (int32 i = 0; i < DB.ClassOrder.Num(); ++i)
	{
		const FKQClassDef* Class = DB.FindClass(DB.ClassOrder[i]);
		if (!Class)
		{
			continue;
		}
		const bool bSelected = i == GM->ClassCursor;
		const float X = 90.f + i * 590.f;
		const float Y = bSelected ? 160.f : 180.f;
		const float W = 560.f;
		const float H = 760.f;

		Frame(X, Y, W, H, ColPanel, bSelected ? Class->Color : WithAlpha(ColGrey, 0.4f), bSelected ? 5.f : 2.f);
		Rect(X, Y, W, 12.f, Class->Color);
		Txt(Class->Name, X + W * 0.5f, Y + 34.f, 36.f, bSelected ? ColWhite : ColGrey, EKQAlign::Center);
		WrappedTxt(Class->Desc, X + 30.f, Y + 95.f, 23.f, W - 60.f, ColGrey);

		const FKQStats& B = Class->Base;
		const FKQStats& G = Class->Growth;
		const TArray<FString> StatLines = {
			FString::Printf(TEXT("PV           %3d   (+%d / niveau)"), B.MaxHP, G.MaxHP),
			FString::Printf(TEXT("RAM          %3d   (+%d / niveau)"), B.MaxRAM, G.MaxRAM),
			FString::Printf(TEXT("CPU          %3d   (+%d / niveau)"), B.CPU, G.CPU),
			FString::Printf(TEXT("Pare-feu     %3d   (+%d / niveau)"), B.Firewall, G.Firewall),
			FString::Printf(TEXT("Bande pass.  %3d   (+%d / niveau)"), B.Bandwidth, G.Bandwidth),
			FString::Printf(TEXT("Chance       %3d   (+%d / niveau)"), B.Luck, G.Luck),
		};
		float LineY = Y + 230.f;
		for (const FString& Line : StatLines)
		{
			Txt(Line, X + 30.f, LineY, 24.f, bSelected ? ColWhite : ColGrey);
			LineY += 34.f;
		}

		LineY += 14.f;
		Txt(TEXT("Compétences"), X + 30.f, LineY, 26.f, ColYellow);
		LineY += 38.f;
		for (const FName& SkillId : Class->Skills)
		{
			if (const FKQSkillDef* Skill = DB.FindSkill(SkillId))
			{
				Txt(FString::Printf(TEXT("Niv.%2d   %s"), Skill->UnlockLevel, *Skill->Name), X + 30.f, LineY, 22.f,
					Skill->Element != EKQElement::None ? KQ::ElementColor(Skill->Element) : ColGrey);
				LineY += 30.f;
			}
		}

		if (bSelected)
		{
			const float Blink = FMath::Fmod(Time, 1.f) < 0.65f ? 1.f : 0.4f;
			Txt(TEXT("> Entrée pour valider <"), X + W * 0.5f, Y + H - 52.f, 28.f, WithAlpha(ColYellow, Blink), EKQAlign::Center);
		}
	}

	Txt(TEXT("Gauche / Droite : changer     Entrée : valider     Échap : retour"), VW * 0.5f, 1020.f, 24.f, ColGrey, EKQAlign::Center);
}

// ===========================================================================
// Exploration
// ===========================================================================
void AKQHUD::DrawExploration()
{
	const FKQGameData& D = GM->Data;
	const FKQStats Stats = GM->GetHeroStats();
	const FKQClassDef* Class = GM->GetHeroClass();

	// Panneau d'état
	Frame(20.f, 20.f, 520.f, 220.f, ColPanel, ColBorder);
	Txt(GM->GetCurrentMap().Name, 40.f, 32.f, 26.f, ColAccent);
	Txt(FString::Printf(TEXT("%s  -  Niv. %d  -  %s"), *D.HeroName, D.Level, Class ? *Class->Name : TEXT("")), 40.f, 68.f, 22.f, ColWhite);
	Bar(40.f, 102.f, 480.f, 26.f, SafeRatio(D.HP, Stats.MaxHP), D.HP * 4 < Stats.MaxHP ? ColRed : ColHP,
		FString::Printf(TEXT("PV  %d / %d"), D.HP, Stats.MaxHP));
	Bar(40.f, 136.f, 480.f, 26.f, SafeRatio(D.RAM, Stats.MaxRAM), ColRAM, FString::Printf(TEXT("RAM  %d / %d"), D.RAM, Stats.MaxRAM));
	const bool bMax = D.Level >= AKQGameMode::MaxLevel();
	Bar(40.f, 170.f, 480.f, 14.f, bMax ? 1.f : SafeRatio(D.XP, AKQGameMode::XPToNext(D.Level)), ColXP);
	Txt(FString::Printf(TEXT("%d octets"), D.Gold), 40.f, 194.f, 24.f, ColYellow);
	Txt(bMax ? FString(TEXT("XP MAX")) : FString::Printf(TEXT("XP %d / %d"), D.XP, AKQGameMode::XPToNext(D.Level)),
		520.f, 196.f, 20.f, ColGrey, EKQAlign::Right);

	// Suivi des quêtes : en cours ou à rendre. Les quêtes terminées disparaissent.
	struct FTrackerEntry
	{
		FString Title;
		FLinearColor TitleColor;
		TArray<FString> Lines;
		FLinearColor LineColor;
	};
	const FKQDatabase& DB = FKQDatabase::Get();
	const float TrackerTextW = 470.f;
	TArray<FTrackerEntry> Entries;
	const TArray<FName> Tracked = GM->GetTrackedQuests();

	bool bHasMain = false;
	for (const FName& Id : Tracked)
	{
		const FKQQuestDef* Def = DB.FindQuest(Id);
		bHasMain |= Def && Def->bMain;
	}
	const FString MainObjective = GM->GetMainObjective();
	if (!bHasMain && !GM->HasFlag(FKQDatabase::FlagBossFinal()))
	{
		// Aucune quête principale acceptée : on indique quoi faire ensuite.
		Entries.Add({ TEXT("Quête principale"), ColYellow, WrapText(MainObjective, 20.f, TrackerTextW), ColGrey });
	}

	for (const FName& Id : Tracked)
	{
		const FKQQuestDef* Def = DB.FindQuest(Id);
		const FKQQuestProgress* P = GM->FindQuestProgress(Id);
		if (!Def || !P)
		{
			continue;
		}
		FTrackerEntry Entry;
		Entry.Title = Def->Title;
		Entry.TitleColor = Def->bMain ? ColYellow : ColAccent;
		if (P->State == EKQQuestState::ReadyToTurnIn)
		{
			const FString Giver = GM->GetQuestGiverName(Id);
			Entry.Lines = WrapText(Giver.IsEmpty() ? FString(TEXT("Objectif atteint !"))
				: FString::Printf(TEXT("Objectif atteint ! Retournez voir %s."), *Giver), 20.f, TrackerTextW);
			Entry.LineColor = ColGreen;
		}
		else if (const FKQEnemyDef* Target = DB.FindEnemy(Def->TargetEnemy))
		{
			Entry.Lines.Add(FString::Printf(TEXT("%s supprimés : %d / %d"), *Target->Name, P->Progress, Def->Count));
			Entry.LineColor = ColWhite;
		}
		else
		{
			Entry.Lines = WrapText(Def->Desc, 20.f, TrackerTextW);
			Entry.LineColor = ColGrey;
		}
		Entries.Add(Entry);
	}

	if (Entries.Num() > 0)
	{
		float PanelH = 50.f;
		for (const FTrackerEntry& Entry : Entries)
		{
			PanelH += 30.f + Entry.Lines.Num() * 25.f + 10.f;
		}
		Frame(20.f, 252.f, 520.f, PanelH, ColPanel, WithAlpha(ColYellow, 0.7f), 2.f);
		Txt(TEXT("QUÊTES"), 40.f, 262.f, 22.f, ColYellow);
		float LineY = 298.f;
		for (const FTrackerEntry& Entry : Entries)
		{
			Txt(Entry.Title, 40.f, LineY, 23.f, Entry.TitleColor);
			LineY += 30.f;
			for (const FString& Line : Entry.Lines)
			{
				Txt(Line, 52.f, LineY, 20.f, Entry.LineColor);
				LineY += 25.f;
			}
			LineY += 10.f;
		}
	}

	DrawMinimap(1540.f, 20.f, 360.f, 260.f);

	Txt(TEXT("[ZQSD / Flèches] Se déplacer     [E / Entrée] Interagir     [Tab / Échap] Menu"),
		VW * 0.5f, 1036.f, 22.f, WithAlpha(ColWhite, 0.75f), EKQAlign::Center);
}

void AKQHUD::DrawMinimap(float X, float Y, float MaxW, float MaxH)
{
	const FKQMapDef& Map = GM->GetCurrentMap();
	const int32 W = Map.Width();
	const int32 H = Map.Height();
	if (W == 0 || H == 0)
	{
		return;
	}
	const float Tile = FMath::Min(MaxW / W, MaxH / H);
	const float MapW = Tile * W;
	const float MapH = Tile * H;
	const float MX = X + (MaxW - MapW);

	Frame(MX - 10.f, Y, MapW + 20.f, MapH + 20.f, ColPanel, ColBorder, 2.f);
	for (int32 TY = 0; TY < H; ++TY)
	{
		for (int32 TX = 0; TX < W; ++TX)
		{
			const TCHAR C = GM->GetTile(TX, TY);
			FLinearColor Color = WithAlpha(Map.FloorColor, 1.f);
			if (C == '#') { Color = FLinearColor(0.03f, 0.04f, 0.06f, 1.f); }
			else if (C == '~') { Color = FLinearColor(0.f, 0.45f, 0.8f, 1.f); }
			else if (C == ',') { Color = WithAlpha(Map.EncounterColor, 1.f); }
			else if (C == 'T') { Color = WithAlpha(Map.ObstacleColor * 0.7f, 1.f); }
			else if (C == 'C') { Color = FLinearColor(1.f, 0.75f, 0.1f, 1.f); }
			else if (C == 'S') { Color = ColGreen; }
			else if (C == 'B') { Color = ColRed; }
			else if (C >= '1' && C <= '9') { Color = ColYellow; }
			else if (AKQGameMode::IsWarpTile(C)) { Color = ColAccent; }
			Rect(MX + TX * Tile, Y + 10.f + TY * Tile, Tile, Tile, Color);
		}
	}
	if (FMath::Fmod(Time, 0.8f) < 0.55f)
	{
		Rect(MX + GM->Data.Pos.X * Tile - 1.f, Y + 10.f + GM->Data.Pos.Y * Tile - 1.f, Tile + 2.f, Tile + 2.f, ColWhite);
	}
}

void AKQHUD::DrawDialogue()
{
	if (!GM->DialogueLines.IsValidIndex(GM->DialogueIndex))
	{
		return;
	}
	FString Line = GM->DialogueLines[GM->DialogueIndex];
	FString Speaker;
	FString Body = Line;
	if (Line.Split(TEXT(" : "), &Speaker, &Body))
	{
		Speaker.TrimStartAndEndInline();
	}
	else
	{
		Speaker.Reset();
		Body = Line;
	}

	const bool bSystem = Speaker == TEXT("Système") || Speaker == TEXT("Terminal");
	Frame(160.f, 790.f, 1600.f, 230.f, ColPanel, bSystem ? ColGreen : ColBorder, 3.f);
	if (!Speaker.IsEmpty())
	{
		const float NameW = TextWidth(Speaker, 26.f) + 44.f;
		Frame(180.f, 744.f, NameW, 50.f, ColPanel, bSystem ? ColGreen : ColBorder, 3.f);
		Txt(Speaker, 202.f, 752.f, 26.f, ColYellow);
	}
	WrappedTxt(Body, 200.f, 828.f, 30.f, 1520.f, bSystem ? FLinearColor(0.7f, 1.f, 0.75f, 1.f) : ColWhite);

	Txt(FString::Printf(TEXT("%d / %d"), GM->DialogueIndex + 1, GM->DialogueLines.Num()), 200.f, 980.f, 20.f, ColGrey);
	if (FMath::Fmod(Time, 1.f) < 0.6f)
	{
		Txt(TEXT("Entrée >"), 1735.f, 976.f, 24.f, ColAccent, EKQAlign::Right);
	}
}

// ===========================================================================
// Menu principal
// ===========================================================================
void AKQHUD::DrawMenu()
{
	FillScreen(FLinearColor(0.f, 0.f, 0.f, 0.55f));
	const float X = 160.f;
	const float Y = 80.f;
	const float W = 1600.f;
	const float H = 920.f;
	Frame(X, Y, W, H, ColPanel, ColBorder, 3.f);

	const TArray<FString> Tabs = { TEXT("Statut"), TEXT("Objets"), TEXT("Équipement"), TEXT("Compétences"), TEXT("Quêtes"), TEXT("Système") };
	const float TabW = W / Tabs.Num();
	for (int32 i = 0; i < Tabs.Num(); ++i)
	{
		const bool bSelected = static_cast<int32>(GM->MenuTab) == i;
		if (bSelected)
		{
			Rect(X + i * TabW, Y, TabW, 64.f, WithAlpha(ColAccent, 0.85f));
		}
		Txt(Tabs[i], X + i * TabW + TabW * 0.5f, Y + 16.f, 28.f, bSelected ? FLinearColor(0.f, 0.05f, 0.08f, 1.f) : ColGrey,
			EKQAlign::Center, !bSelected);
	}
	Rect(X, Y + 64.f, W, 3.f, ColBorder);

	const float CX = X + 50.f;
	const float CY = Y + 100.f;
	const float CW = W - 100.f;
	const float CH = H - 170.f;
	switch (GM->MenuTab)
	{
	case EKQMenuTab::Status:    DrawMenuStatus(CX, CY, CW, CH); break;
	case EKQMenuTab::Items:     DrawMenuItems(CX, CY, CW, CH); break;
	case EKQMenuTab::Equipment: DrawMenuEquipment(CX, CY, CW, CH); break;
	case EKQMenuTab::Skills:    DrawMenuSkills(CX, CY, CW, CH); break;
	case EKQMenuTab::Quests:    DrawMenuQuests(CX, CY, CW, CH); break;
	case EKQMenuTab::System:    DrawMenuSystem(CX, CY, CW, CH); break;
	default: break;
	}

	Txt(TEXT("Gauche / Droite : onglet     Haut / Bas : sélection     Entrée : valider     Échap / Tab : fermer"),
		X + W * 0.5f, Y + H - 50.f, 22.f, ColGrey, EKQAlign::Center);
}

void AKQHUD::DrawMenuStatus(float X, float Y, float W, float H)
{
	const FKQDatabase& DB = FKQDatabase::Get();
	const FKQGameData& D = GM->Data;
	const FKQStats S = GM->GetHeroStats();
	const FKQClassDef* Class = GM->GetHeroClass();
	if (!Class)
	{
		return;
	}
	const FKQStats Base = Class->Base + Class->Growth * (D.Level - 1);

	Txt(FString::Printf(TEXT("%s  -  %s"), *D.HeroName, *Class->Name), X, Y, 40.f, Class->Color);
	Txt(FString::Printf(TEXT("Niveau %d"), D.Level), X, Y + 56.f, 30.f, ColWhite);
	const bool bMax = D.Level >= AKQGameMode::MaxLevel();
	Txt(bMax ? FString(TEXT("Niveau maximum atteint")) : FString::Printf(TEXT("XP : %d / %d"), D.XP, AKQGameMode::XPToNext(D.Level)),
		X + 220.f, Y + 60.f, 24.f, ColXP);

	Bar(X, Y + 110.f, 680.f, 32.f, SafeRatio(D.HP, S.MaxHP), ColHP, FString::Printf(TEXT("PV  %d / %d"), D.HP, S.MaxHP));
	Bar(X, Y + 152.f, 680.f, 32.f, SafeRatio(D.RAM, S.MaxRAM), ColRAM, FString::Printf(TEXT("RAM  %d / %d"), D.RAM, S.MaxRAM));

	struct FRow { const TCHAR* Label; int32 Total; int32 BaseValue; const TCHAR* Hint; };
	const FRow Rows[] = {
		{ TEXT("CPU"), S.CPU, Base.CPU, TEXT("puissance d'attaque") },
		{ TEXT("Pare-feu"), S.Firewall, Base.Firewall, TEXT("défense") },
		{ TEXT("Bande passante"), S.Bandwidth, Base.Bandwidth, TEXT("esquive et fuite") },
		{ TEXT("Chance"), S.Luck, Base.Luck, TEXT("% de critique") },
	};
	float RowY = Y + 220.f;
	for (const FRow& Row : Rows)
	{
		Txt(Row.Label, X, RowY, 28.f, ColWhite);
		Txt(FString::Printf(TEXT("%d"), Row.Total), X + 330.f, RowY, 28.f, ColAccent, EKQAlign::Right);
		if (Row.Total != Row.BaseValue)
		{
			Txt(FString::Printf(TEXT("(+%d équip.)"), Row.Total - Row.BaseValue), X + 350.f, RowY + 3.f, 22.f, ColGreen);
		}
		Txt(Row.Hint, X + 500.f, RowY + 3.f, 22.f, ColGrey);
		RowY += 46.f;
	}

	const FKQItemDef* Weapon = DB.FindItem(D.Weapon);
	const FKQItemDef* Armor = DB.FindItem(D.Armor);
	Txt(TEXT("Équipement"), X, RowY + 20.f, 28.f, ColYellow);
	Txt(FString::Printf(TEXT("Arme      %s"), Weapon ? *Weapon->Name : TEXT("-")), X, RowY + 62.f, 26.f, ColWhite);
	Txt(FString::Printf(TEXT("Armure    %s"), Armor ? *Armor->Name : TEXT("-")), X, RowY + 100.f, 26.f, ColWhite);

	// Colonne de droite
	const float RX = X + 860.f;
	Frame(RX, Y, W - 860.f, 560.f, FLinearColor(0.f, 0.f, 0.f, 0.3f), WithAlpha(ColBorder, 0.4f), 2.f);
	Txt(TEXT("Journal système"), RX + 30.f, Y + 24.f, 28.f, ColYellow);
	const TArray<FString> Info = {
		FString::Printf(TEXT("Octets           %d"), D.Gold),
		FString::Printf(TEXT("Temps de jeu     %s"), *KQ::FormatTime(D.PlayTime)),
		FString::Printf(TEXT("Combats gagnés   %d"), D.Battles),
		FString::Printf(TEXT("Menaces suppr.   %d"), D.Kills),
	};
	for (int32 i = 0; i < Info.Num(); ++i)
	{
		Txt(Info[i], RX + 30.f, Y + 76.f + i * 40.f, 26.f, ColWhite);
	}
	WrappedTxt(Class->Desc, RX + 30.f, Y + 260.f, 24.f, W - 920.f, ColGrey);
	Txt(TEXT("Sauvegarde : terminaux verts (SAVE)."), RX + 30.f, Y + 500.f, 22.f, ColGreen);
}

void AKQHUD::DrawMenuItems(float X, float Y, float W, float H)
{
	const FKQDatabase& DB = FKQDatabase::Get();
	const TArray<FName> Items = GM->GetMenuItems();
	if (Items.Num() == 0)
	{
		Txt(TEXT("Inventaire vide."), X, Y, 30.f, ColGrey);
		return;
	}
	TArray<FString> Lines;
	TArray<FLinearColor> Colors;
	for (const FName& Id : Items)
	{
		const FKQItemDef* Item = DB.FindItem(Id);
		Lines.Add(FString::Printf(TEXT("%-28s x%d"), Item ? *Item->Name : *Id.ToString(), GM->GetItemCount(Id)));
		Colors.Add(Item && Item->Type == EKQItemType::Key ? ColYellow : ColWhite);
	}
	DrawList(Lines, GM->MenuCursor, X + 12.f, Y, 760.f, 28.f, 50.f, 13, &Colors);

	if (Items.IsValidIndex(GM->MenuCursor))
	{
		if (const FKQItemDef* Item = DB.FindItem(Items[GM->MenuCursor]))
		{
			const float RX = X + 820.f;
			Frame(RX, Y, W - 820.f, 300.f, FLinearColor(0.f, 0.f, 0.f, 0.3f), WithAlpha(ColBorder, 0.4f), 2.f);
			Txt(Item->Name, RX + 30.f, Y + 24.f, 32.f, Item->Type == EKQItemType::Key ? ColYellow : ColAccent);
			WrappedTxt(Item->Desc, RX + 30.f, Y + 80.f, 24.f, W - 880.f, ColWhite);
			Txt(Item->Type == EKQItemType::Key ? TEXT("Objet clé") : TEXT("Entrée : utiliser"), RX + 30.f, Y + 250.f, 22.f, ColGrey);
		}
	}
}

void AKQHUD::DrawMenuEquipment(float X, float Y, float W, float H)
{
	const FKQDatabase& DB = FKQDatabase::Get();
	const FKQItemDef* Weapon = DB.FindItem(GM->Data.Weapon);
	const FKQItemDef* Armor = DB.FindItem(GM->Data.Armor);

	Txt(TEXT("Équipé"), X, Y, 30.f, ColYellow);
	Txt(FString::Printf(TEXT("Arme    : %s  (CPU +%d)"), Weapon ? *Weapon->Name : TEXT("-"), Weapon ? Weapon->Value : 0), X, Y + 46.f, 26.f, ColWhite);
	Txt(FString::Printf(TEXT("Armure  : %s  (Pare-feu +%d)"), Armor ? *Armor->Name : TEXT("-"), Armor ? Armor->Value : 0), X, Y + 84.f, 26.f, ColWhite);

	Txt(TEXT("Dans l'inventaire"), X, Y + 150.f, 30.f, ColYellow);
	const TArray<FName> Owned = GM->GetOwnedEquipment();
	if (Owned.Num() == 0)
	{
		Txt(TEXT("Aucun équipement de rechange. Visitez les marchands !"), X, Y + 200.f, 26.f, ColGrey);
		return;
	}

	TArray<FString> Lines;
	TArray<FLinearColor> Colors;
	for (const FName& Id : Owned)
	{
		const FKQItemDef* Item = DB.FindItem(Id);
		if (!Item)
		{
			Lines.Add(Id.ToString());
			Colors.Add(ColGrey);
			continue;
		}
		const bool bWeapon = Item->Type == EKQItemType::Weapon;
		const FKQItemDef* Current = bWeapon ? Weapon : Armor;
		const int32 Delta = Item->Value - (Current ? Current->Value : 0);
		Lines.Add(FString::Printf(TEXT("%s  (%s +%d)  %s%d"), *Item->Name, bWeapon ? TEXT("CPU") : TEXT("Pare-feu"), Item->Value,
			Delta >= 0 ? TEXT("+") : TEXT(""), Delta));
		Colors.Add(Delta > 0 ? ColGreen : (Delta < 0 ? ColRed : ColWhite));
	}
	DrawList(Lines, GM->MenuCursor, X + 12.f, Y + 200.f, 900.f, 26.f, 46.f, 10, &Colors);

	if (Owned.IsValidIndex(GM->MenuCursor))
	{
		if (const FKQItemDef* Item = DB.FindItem(Owned[GM->MenuCursor]))
		{
			const float RX = X + 960.f;
			Frame(RX, Y + 200.f, W - 960.f, 260.f, FLinearColor(0.f, 0.f, 0.f, 0.3f), WithAlpha(ColBorder, 0.4f), 2.f);
			Txt(Item->Name, RX + 24.f, Y + 220.f, 28.f, ColAccent);
			WrappedTxt(Item->Desc, RX + 24.f, Y + 270.f, 22.f, W - 1010.f, ColWhite);
			Txt(TEXT("Entrée : équiper"), RX + 24.f, Y + 420.f, 22.f, ColGrey);
		}
	}
}

void AKQHUD::DrawMenuSkills(float X, float Y, float W, float H)
{
	const FKQDatabase& DB = FKQDatabase::Get();
	const FKQClassDef* Class = GM->GetHeroClass();
	if (!Class)
	{
		return;
	}
	TArray<FString> Lines;
	TArray<FLinearColor> Colors;
	for (const FName& Id : Class->Skills)
	{
		const FKQSkillDef* Skill = DB.FindSkill(Id);
		if (!Skill)
		{
			continue;
		}
		const bool bUnlocked = Skill->UnlockLevel <= GM->Data.Level;
		Lines.Add(bUnlocked
			? FString::Printf(TEXT("%s   (%d RAM)"), *Skill->Name, Skill->Cost)
			: FString::Printf(TEXT("[verrouillé - niveau %d]  %s"), Skill->UnlockLevel, *Skill->Name));
		Colors.Add(bUnlocked ? (Skill->Element != EKQElement::None ? KQ::ElementColor(Skill->Element) : ColWhite) : WithAlpha(ColGrey, 0.6f));
	}
	DrawList(Lines, GM->MenuCursor, X + 12.f, Y, 820.f, 28.f, 54.f, 12, &Colors);

	if (Class->Skills.IsValidIndex(GM->MenuCursor))
	{
		if (const FKQSkillDef* Skill = DB.FindSkill(Class->Skills[GM->MenuCursor]))
		{
			const float RX = X + 880.f;
			Frame(RX, Y, W - 880.f, 340.f, FLinearColor(0.f, 0.f, 0.f, 0.3f), WithAlpha(ColBorder, 0.4f), 2.f);
			Txt(Skill->Name, RX + 24.f, Y + 22.f, 32.f, ColAccent);
			WrappedTxt(Skill->Desc, RX + 24.f, Y + 76.f, 24.f, W - 930.f, ColWhite);
			Txt(FString::Printf(TEXT("Coût : %d RAM"), Skill->Cost), RX + 24.f, Y + 210.f, 24.f, ColRAM);
			Txt(FString::Printf(TEXT("Type : %s"), *KQ::ElementName(Skill->Element)), RX + 24.f, Y + 246.f, 24.f, KQ::ElementColor(Skill->Element));
			Txt(FString::Printf(TEXT("Disponible au niveau %d"), Skill->UnlockLevel), RX + 24.f, Y + 282.f, 24.f, ColGrey);
		}
	}
}

void AKQHUD::DrawMenuQuests(float X, float Y, float W, float H)
{
	const FKQDatabase& DB = FKQDatabase::Get();
	float RowY = Y;
	int32 Shown = 0;

	// Les quêtes en cours d'abord, puis les terminées.
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		for (const FName& Id : DB.QuestOrder)
		{
			const FKQQuestDef* Def = DB.FindQuest(Id);
			const FKQQuestProgress* P = GM->FindQuestProgress(Id);
			if (!Def || !P || P->State == EKQQuestState::NotStarted)
			{
				continue;
			}
			const bool bDone = P->State == EKQQuestState::Completed;
			if ((Pass == 0) == bDone)
			{
				continue;
			}

			FString Tag = TEXT("[EN COURS]");
			FLinearColor TagColor = ColYellow;
			if (P->State == EKQQuestState::ReadyToTurnIn) { Tag = TEXT("[À RENDRE]"); TagColor = ColGreen; }
			else if (bDone) { Tag = TEXT("[TERMINÉE]"); TagColor = ColGrey; }

			Txt(Tag, X, RowY, 24.f, TagColor);
			Txt(FString::Printf(TEXT("%s%s"), Def->bMain ? TEXT("(Principale) ") : TEXT(""), *Def->Title), X + 190.f, RowY - 2.f, 28.f,
				bDone ? ColGrey : ColWhite);
			FString Desc = Def->Desc;
			if (!Def->TargetEnemy.IsNone() && !bDone)
			{
				Desc += FString::Printf(TEXT("  [%d/%d]"), P->Progress, Def->Count);
			}
			RowY += 38.f;
			RowY += WrappedTxt(Desc, X + 190.f, RowY, 21.f, W - 200.f, bDone ? WithAlpha(ColGrey, 0.6f) : ColGrey);
			RowY += 16.f;
			++Shown;
			if (RowY > Y + H - 40.f)
			{
				return;
			}
		}
	}
	if (Shown == 0)
	{
		Txt(TEXT("Aucune quête. Parlez aux personnages marqués d'un \"!\"."), X, Y, 28.f, ColGrey);
	}
}

void AKQHUD::DrawMenuSystem(float X, float Y, float W, float H)
{
	DrawList(GM->GetSystemOptions(), GM->MenuCursor, X + 12.f, Y, 800.f, 32.f, 64.f, 5);
	WrappedTxt(TEXT("La sauvegarde se fait aux terminaux verts marqués SAVE, présents dans chaque zone. Ils restaurent aussi vos PV et votre RAM."),
		X, Y + 260.f, 24.f, 900.f, ColGrey);
	Txt(GM->HasSaveGame() ? TEXT("Une sauvegarde existe.") : TEXT("Aucune sauvegarde pour l'instant."), X, Y + 360.f, 24.f,
		GM->HasSaveGame() ? ColGreen : ColYellow);
}

// ===========================================================================
// Boutique
// ===========================================================================
void AKQHUD::DrawShop()
{
	FillScreen(FLinearColor(0.f, 0.f, 0.f, 0.55f));
	const FKQDatabase& DB = FKQDatabase::Get();
	const float X = 220.f;
	const float Y = 100.f;
	const float W = 1480.f;
	const float H = 880.f;
	Frame(X, Y, W, H, ColPanel, ColYellow, 3.f);
	Txt(GM->ShopName, X + 40.f, Y + 24.f, 40.f, ColYellow);
	Txt(FString::Printf(TEXT("Vos octets : %d"), GM->Data.Gold), X + W - 40.f, Y + 32.f, 30.f, ColYellow, EKQAlign::Right);

	const TArray<FString> Tabs = { TEXT("Acheter"), TEXT("Vendre") };
	for (int32 i = 0; i < 2; ++i)
	{
		const bool bSelected = (i == 1) == GM->bShopSelling;
		const float TX = X + 40.f + i * 240.f;
		if (bSelected)
		{
			Rect(TX, Y + 90.f, 220.f, 52.f, WithAlpha(ColYellow, 0.85f));
		}
		Txt(Tabs[i], TX + 110.f, Y + 100.f, 28.f, bSelected ? FLinearColor(0.05f, 0.04f, 0.f, 1.f) : ColGrey, EKQAlign::Center, !bSelected);
	}

	const TArray<FName> List = GM->GetShopList();
	if (List.Num() == 0)
	{
		Txt(GM->bShopSelling ? TEXT("Rien à vendre.") : TEXT("Rupture de stock."), X + 60.f, Y + 190.f, 28.f, ColGrey);
	}
	else
	{
		TArray<FString> Lines;
		TArray<FLinearColor> Colors;
		for (const FName& Id : List)
		{
			const FKQItemDef* Item = DB.FindItem(Id);
			if (!Item)
			{
				Lines.Add(Id.ToString());
				Colors.Add(ColGrey);
				continue;
			}
			const int32 Price = GM->bShopSelling ? Item->SellPrice() : Item->Price;
			Lines.Add(FString::Printf(TEXT("%s   -   %d o   (possédé : %d)"), *Item->Name, Price, GM->GetItemCount(Id)));
			Colors.Add(!GM->bShopSelling && Price > GM->Data.Gold ? WithAlpha(ColRed, 0.8f) : ColWhite);
		}
		DrawList(Lines, GM->ShopCursor, X + 60.f, Y + 190.f, 780.f, 26.f, 50.f, 11, &Colors);

		if (List.IsValidIndex(GM->ShopCursor))
		{
			if (const FKQItemDef* Item = DB.FindItem(List[GM->ShopCursor]))
			{
				const float RX = X + 880.f;
				Frame(RX, Y + 180.f, W - 920.f, 420.f, FLinearColor(0.f, 0.f, 0.f, 0.3f), WithAlpha(ColYellow, 0.4f), 2.f);
				Txt(Item->Name, RX + 24.f, Y + 200.f, 30.f, ColAccent);
				float DescY = Y + 252.f;
				DescY += WrappedTxt(Item->Desc, RX + 24.f, DescY, 22.f, W - 970.f, ColWhite);
				if (Item->IsEquipment())
				{
					const FKQItemDef* Current = DB.FindItem(Item->Type == EKQItemType::Weapon ? GM->Data.Weapon : GM->Data.Armor);
					const int32 CurrentValue = Current ? Current->Value : 0;
					const int32 Delta = Item->Value - CurrentValue;
					Txt(FString::Printf(TEXT("Équipé actuellement : %s (+%d)"), Current ? *Current->Name : TEXT("-"), CurrentValue),
						RX + 24.f, DescY + 20.f, 22.f, ColGrey);
					Txt(FString::Printf(TEXT("Différence : %s%d %s"), Delta >= 0 ? TEXT("+") : TEXT(""), Delta,
						Item->Type == EKQItemType::Weapon ? TEXT("CPU") : TEXT("Pare-feu")),
						RX + 24.f, DescY + 56.f, 24.f, Delta > 0 ? ColGreen : (Delta < 0 ? ColRed : ColWhite));
				}
			}
		}
	}

	Txt(TEXT("Gauche / Droite : acheter / vendre     Haut / Bas : choisir     Entrée : confirmer     Échap : quitter"),
		X + W * 0.5f, Y + H - 50.f, 22.f, ColGrey, EKQAlign::Center);
}

// ===========================================================================
// Combat
// ===========================================================================
void AKQHUD::DrawStatuses(const FKQCombatant& C, float X, float Y)
{
	float CX = X;
	for (const FKQStatusInstance& S : C.Statuses)
	{
		if (S.Turns <= 0)
		{
			continue;
		}
		const FString Tag = S.Type == EKQStatus::Gele
			? FString::Printf(TEXT("[%s]"), *KQ::StatusName(S.Type))
			: FString::Printf(TEXT("[%s %d]"), *KQ::StatusName(S.Type), S.Turns);
		Txt(Tag, CX, Y, 20.f, KQ::StatusColor(S.Type));
		CX += TextWidth(Tag, 20.f) + 12.f;
	}
}

void AKQHUD::DrawEnemyWindow(const FKQCombatant& Enemy, int32 Index, float X, float Y, float W, float H, bool bTargeted)
{
	const UKQCombat* Combat = GM->Combat;
	const bool bAlive = Enemy.IsAlive();
	const bool bHit = Combat && Combat->Now() - Enemy.FlashTime < 0.35f;
	if (bHit)
	{
		X += FMath::Sin(Time * 70.f) * 8.f;
	}

	const float Blink = FMath::Fmod(Time, 0.6f) < 0.35f ? 1.f : 0.5f;
	const FLinearColor Border = bTargeted ? WithAlpha(ColYellow, Blink) : (bAlive ? Enemy.Color : WithAlpha(ColGrey, 0.35f));
	Frame(X, Y, W, H, FLinearColor(0.02f, 0.03f, 0.06f, 0.95f), Border, bTargeted ? 5.f : 3.f);

	// Barre de titre façon fenêtre de logiciel
	Rect(X + 3.f, Y + 3.f, W - 6.f, 40.f, bAlive ? WithAlpha(Enemy.Color * 0.35f, 1.f) : FLinearColor(0.1f, 0.1f, 0.12f, 1.f));
	Txt(Truncate(Enemy.Name + (Enemy.bBoss ? TEXT(".exe") : TEXT(".tmp")), 22.f, W - 120.f), X + 14.f, Y + 10.f, 22.f,
		bAlive ? ColWhite : ColGrey);
	Txt(TEXT("_  o  x"), X + W - 14.f, Y + 8.f, 22.f, ColGrey, EKQAlign::Right);

	const float FaceSize = Enemy.bBoss ? 72.f : 52.f;
	if (bAlive)
	{
		const float Bob = FMath::Sin(Time * 2.5f + Index) * 6.f;
		Txt(Enemy.Face, X + W * 0.5f, Y + 43.f + (H - 43.f) * 0.5f - FaceSize * 0.6f + Bob, FaceSize, bHit ? ColRed : Enemy.Color, EKQAlign::Center);
	}
	else
	{
		Txt(TEXT("[processus terminé]"), X + W * 0.5f, Y + H * 0.5f, 24.f, WithAlpha(ColGrey, 0.6f), EKQAlign::Center);
	}

	if (bTargeted)
	{
		Txt(TEXT("v  CIBLE  v"), X + W * 0.5f, Y - 38.f, 26.f, WithAlpha(ColYellow, Blink), EKQAlign::Center);
	}

	if (bAlive)
	{
		Bar(X, Y + H + 10.f, W, 24.f, SafeRatio(Enemy.HP, Enemy.Stats.MaxHP), FLinearColor(0.9f, 0.25f, 0.25f, 1.f),
			FString::Printf(TEXT("PV %d / %d"), Enemy.HP, Enemy.Stats.MaxHP));
		Txt(FString::Printf(TEXT("Faiblesse : %s"), *KQ::ElementName(Enemy.Weakness)), X, Y + H + 42.f, 20.f, KQ::ElementColor(Enemy.Weakness));
		DrawStatuses(Enemy, X, Y + H + 68.f);
	}
}

void AKQHUD::DrawCombat()
{
	const UKQCombat* C = GM->Combat;
	if (!C)
	{
		return;
	}
	const FKQDatabase& DB = FKQDatabase::Get();

	// Fond : grille défilante
	FillScreen(C->bBossFight ? FLinearColor(0.04f, 0.005f, 0.015f, 1.f) : FLinearColor(0.008f, 0.014f, 0.035f, 1.f));
	const FLinearColor GridColor = C->bBossFight ? FLinearColor(0.6f, 0.1f, 0.2f, 0.12f) : FLinearColor(0.1f, 0.6f, 0.6f, 0.1f);
	const float Scroll = FMath::Fmod(Time * 25.f, 80.f);
	for (float GX = -80.f + Scroll; GX < VW; GX += 80.f)
	{
		Rect(GX, 0.f, 2.f, VH, GridColor);
	}
	for (float GY = -80.f + Scroll; GY < VH; GY += 80.f)
	{
		Rect(0.f, GY, VW, 2.f, GridColor);
	}

	Txt(C->bBossFight ? TEXT("!!  MENACE CRITIQUE  !!") : TEXT("INTRUSION DÉTECTÉE"), VW * 0.5f, 18.f, 32.f,
		C->bBossFight ? WithAlpha(ColRed, 0.7f + 0.3f * FMath::Sin(Time * 6.f)) : ColAccent, EKQAlign::Center);
	Txt(FString::Printf(TEXT("Tour %d"), C->Round), VW - 40.f, 22.f, 24.f, ColGrey, EKQAlign::Right);

	// Menaces
	const int32 Num = C->Enemies.Num();
	if (Num > 0)
	{
		const bool bBossLayout = C->bBossFight;
		const float EW = bBossLayout ? 620.f : 400.f;
		const float EH = bBossLayout ? 380.f : 300.f;
		const float Gap = 60.f;
		const float Total = Num * EW + (Num - 1) * Gap;
		const float StartX = VW * 0.5f - Total * 0.5f;
		for (int32 i = 0; i < Num; ++i)
		{
			const bool bTargeted = C->Phase == EKQCombatPhase::TargetSelect && C->TargetCursor == i;
			DrawEnemyWindow(C->Enemies[i], i, StartX + i * (EW + Gap), 120.f, EW, EH, bTargeted);
		}
	}

	// Héros
	const FKQCombatant& Hero = C->Hero;
	float HX = 30.f;
	if (C->Now() - Hero.FlashTime < 0.35f)
	{
		HX += FMath::Sin(Time * 70.f) * 8.f;
		Rect(0.f, 0.f, VW, VH, FLinearColor(1.f, 0.f, 0.f, 0.08f));
	}
	const FKQClassDef* Class = GM->GetHeroClass();
	Frame(HX, 680.f, 570.f, 370.f, ColPanel, Hero.Color, 3.f);
	Txt(FString::Printf(TEXT("%s  -  Niv. %d"), *Hero.Name, GM->Data.Level), HX + 22.f, 696.f, 32.f, ColWhite);
	Txt(Class ? Class->Name : FString(), HX + 22.f, 740.f, 22.f, ColGrey);
	Bar(HX + 22.f, 780.f, 526.f, 34.f, SafeRatio(Hero.HP, Hero.Stats.MaxHP), Hero.HP * 4 < Hero.Stats.MaxHP ? ColRed : ColHP,
		FString::Printf(TEXT("PV  %d / %d"), Hero.HP, Hero.Stats.MaxHP));
	Bar(HX + 22.f, 824.f, 526.f, 34.f, SafeRatio(Hero.RAM, Hero.Stats.MaxRAM), ColRAM,
		FString::Printf(TEXT("RAM  %d / %d"), Hero.RAM, Hero.Stats.MaxRAM));
	Txt(FString::Printf(TEXT("CPU %d    Pare-feu %d    Bande p. %d    Chance %d"), Hero.Stats.CPU, Hero.Stats.Firewall,
		Hero.Stats.Bandwidth, Hero.Stats.Luck), HX + 22.f, 874.f, 21.f, ColGrey);
	DrawStatuses(Hero, HX + 22.f, 912.f);

	// Commandes
	const float CX = 620.f;
	Frame(CX, 680.f, 640.f, 370.f, ColPanel, ColBorder, 3.f);
	switch (C->Phase)
	{
	case EKQCombatPhase::Command:
	{
		Txt(TEXT("COMMANDES"), CX + 24.f, 694.f, 26.f, ColYellow);
		DrawList(UKQCombat::GetCommandNames(), C->Cursor, CX + 40.f, 744.f, 580.f, 34.f, 62.f, 4);
		break;
	}
	case EKQCombatPhase::SkillSelect:
	{
		Txt(TEXT("COMPÉTENCES"), CX + 24.f, 694.f, 26.f, ColYellow);
		Txt(FString::Printf(TEXT("RAM : %d"), Hero.RAM), CX + 616.f, 696.f, 22.f, ColRAM, EKQAlign::Right);
		TArray<FString> Lines;
		TArray<FLinearColor> Colors;
		for (const FName& Id : C->SkillList)
		{
			const FKQSkillDef* Skill = DB.FindSkill(Id);
			if (!Skill)
			{
				continue;
			}
			Lines.Add(FString::Printf(TEXT("%s  (%d RAM)"), *Skill->Name, Skill->Cost));
			const FLinearColor Base = Skill->Element != EKQElement::None ? KQ::ElementColor(Skill->Element) : ColWhite;
			Colors.Add(Hero.RAM >= Skill->Cost ? Base : WithAlpha(ColGrey, 0.5f));
		}
		DrawList(Lines, C->SubCursor, CX + 40.f, 738.f, 580.f, 26.f, 42.f, 5, &Colors);
		if (C->SkillList.IsValidIndex(C->SubCursor))
		{
			if (const FKQSkillDef* Skill = DB.FindSkill(C->SkillList[C->SubCursor]))
			{
				WrappedTxt(Skill->Desc, CX + 24.f, 960.f, 20.f, 590.f, ColGrey, 1.2f);
			}
		}
		break;
	}
	case EKQCombatPhase::ItemSelect:
	{
		Txt(TEXT("OBJETS"), CX + 24.f, 694.f, 26.f, ColYellow);
		TArray<FString> Lines;
		for (const FName& Id : C->ItemList)
		{
			const FKQItemDef* Item = DB.FindItem(Id);
			Lines.Add(FString::Printf(TEXT("%s  x%d"), Item ? *Item->Name : *Id.ToString(), GM->GetItemCount(Id)));
		}
		DrawList(Lines, C->SubCursor, CX + 40.f, 738.f, 580.f, 26.f, 42.f, 5);
		if (C->ItemList.IsValidIndex(C->SubCursor))
		{
			if (const FKQItemDef* Item = DB.FindItem(C->ItemList[C->SubCursor]))
			{
				WrappedTxt(Item->Desc, CX + 24.f, 960.f, 20.f, 590.f, ColGrey, 1.2f);
			}
		}
		break;
	}
	case EKQCombatPhase::TargetSelect:
	{
		Txt(TEXT("CIBLE"), CX + 24.f, 694.f, 26.f, ColYellow);
		if (C->Enemies.IsValidIndex(C->TargetCursor))
		{
			const FKQCombatant& Target = C->Enemies[C->TargetCursor];
			Txt(Target.Name, CX + 320.f, 780.f, 36.f, Target.Color, EKQAlign::Center);
			Txt(FString::Printf(TEXT("Faiblesse : %s"), *KQ::ElementName(Target.Weakness)), CX + 320.f, 840.f, 24.f,
				KQ::ElementColor(Target.Weakness), EKQAlign::Center);
		}
		Txt(TEXT("Gauche / Droite : changer de cible"), CX + 320.f, 920.f, 22.f, ColGrey, EKQAlign::Center);
		Txt(TEXT("Entrée : valider     Échap : retour"), CX + 320.f, 956.f, 22.f, ColGrey, EKQAlign::Center);
		break;
	}
	default:
		Txt(TEXT("..."), CX + 320.f, 820.f, 40.f, ColGrey, EKQAlign::Center);
		break;
	}

	// Journal
	const float LX = 1280.f;
	const float LW = 610.f;
	Frame(LX, 680.f, LW, 370.f, ColPanel, WithAlpha(ColBorder, 0.6f), 3.f);
	Txt(TEXT("JOURNAL"), LX + 22.f, 694.f, 24.f, ColYellow);
	TArray<FString> LogLines;
	for (const FString& Entry : C->Log)
	{
		const TArray<FString> Wrapped = WrapText(Entry, 19.f, LW - 50.f);
		for (int32 i = 0; i < Wrapped.Num(); ++i)
		{
			LogLines.Add((i == 0 ? TEXT("> ") : TEXT("  ")) + Wrapped[i]);
		}
	}
	const int32 MaxLogLines = 11;
	const int32 FirstLog = FMath::Max(0, LogLines.Num() - MaxLogLines);
	for (int32 i = FirstLog; i < LogLines.Num(); ++i)
	{
		const bool bLatest = i >= LogLines.Num() - 2;
		Txt(LogLines[i], LX + 22.f, 734.f + (i - FirstLog) * 28.f, 19.f, bLatest ? ColWhite : ColGrey);
	}

	// Résultat
	if (C->Phase == EKQCombatPhase::Victory || C->Phase == EKQCombatPhase::Defeat || C->Phase == EKQCombatPhase::Fled)
	{
		FillScreen(FLinearColor(0.f, 0.f, 0.f, 0.45f));
		FString Title = TEXT("VICTOIRE");
		FLinearColor TitleColor = ColGreen;
		TArray<FString> Lines = C->ResultLines;
		if (C->Phase == EKQCombatPhase::Defeat)
		{
			Title = TEXT("ÉCHEC CRITIQUE");
			TitleColor = ColRed;
			Lines = { TEXT("Votre processus a été terminé par la menace.") };
		}
		else if (C->Phase == EKQCombatPhase::Fled)
		{
			Title = TEXT("CONNEXION COUPÉE");
			TitleColor = ColYellow;
			Lines = { TEXT("Vous avez réussi à fuir le combat.") };
		}
		const float PH = 200.f + Lines.Num() * 42.f;
		const float PY = VH * 0.5f - PH * 0.5f;
		Frame(460.f, PY, 1000.f, PH, ColPanel, TitleColor, 4.f);
		Txt(Title, VW * 0.5f, PY + 26.f, 56.f, TitleColor, EKQAlign::Center);
		for (int32 i = 0; i < Lines.Num(); ++i)
		{
			const bool bLevel = Lines[i].StartsWith(TEXT("MISE À JOUR")) || Lines[i].StartsWith(TEXT("Nouvelle compétence"));
			Txt(Lines[i], VW * 0.5f, PY + 110.f + i * 42.f, 26.f, bLevel ? ColYellow : ColWhite, EKQAlign::Center);
		}
		if (FMath::Fmod(Time, 1.f) < 0.65f)
		{
			Txt(TEXT("Entrée : continuer"), VW * 0.5f, PY + PH - 50.f, 24.f, ColAccent, EKQAlign::Center);
		}
	}
}

// ===========================================================================
// Fin de partie
// ===========================================================================
void AKQHUD::DrawGameOver()
{
	FillScreen(FLinearColor(0.01f, 0.08f, 0.45f, 1.f));
	Txt(TEXT(":("), 220.f, 110.f, 220.f, ColWhite, EKQAlign::Left, false);
	WrappedTxt(TEXT("Votre processus a rencontré un problème et doit être redémarré. Les menaces ont pris le contrôle de ce secteur du réseau."),
		220.f, 400.f, 40.f, 1450.f, ColWhite, 1.3f);
	Txt(TEXT("Code d'arrêt : KERNEL_QUEST_PROCESS_TERMINATED"), 220.f, 580.f, 26.f, WithAlpha(ColWhite, 0.85f), EKQAlign::Left, false);

	const TArray<FString> Options = GM->GetGameOverOptions();
	for (int32 i = 0; i < Options.Num(); ++i)
	{
		const bool bSelected = i == GM->GameOverCursor;
		if (bSelected)
		{
			Rect(200.f, 676.f + i * 70.f, 1100.f, 58.f, FLinearColor(1.f, 1.f, 1.f, 0.15f));
		}
		Txt((bSelected ? TEXT("> ") : TEXT("  ")) + Options[i], 220.f, 684.f + i * 70.f, 34.f, ColWhite, EKQAlign::Left, false);
	}
}

void AKQHUD::DrawEnding()
{
	FillScreen(FLinearColor(0.f, 0.01f, 0.015f, 1.f));
	DrawBinaryRain(FLinearColor(0.2f, 1.f, 0.6f, 1.f), 0.4f);
	FillScreen(FLinearColor(0.f, 0.f, 0.f, 0.45f));

	const FKQGameData& D = GM->Data;
	Txt(TEXT("SYSTÈME SÉCURISÉ"), VW * 0.5f, 110.f, 96.f, ColAccent, EKQAlign::Center);
	const TArray<FString> Story = {
		TEXT("Le Zéro-Day a été neutralisé. Un correctif est déployé sur toutes les machines du monde."),
		TEXT("Les ventilateurs du Datacenter ronronnent à nouveau, et Kévin a enfin vidé sa boîte de réception."),
		TEXT("Quelque part dans le Noyau, un processus orphelin a trouvé un foyer."),
		TEXT("Quant à toi, Root... tu restes en veille. Au cas où.") };
	for (int32 i = 0; i < Story.Num(); ++i)
	{
		Txt(Story[i], VW * 0.5f, 290.f + i * 50.f, 28.f, ColWhite, EKQAlign::Center);
	}

	Frame(560.f, 530.f, 800.f, 300.f, ColPanel, ColBorder, 3.f);
	const FKQClassDef* Class = GM->GetHeroClass();
	const TArray<FString> Stats = {
		FString::Printf(TEXT("Profil            %s"), Class ? *Class->Name : TEXT("-")),
		FString::Printf(TEXT("Niveau final      %d"), D.Level),
		FString::Printf(TEXT("Temps de jeu      %s"), *KQ::FormatTime(D.PlayTime)),
		FString::Printf(TEXT("Combats gagnés    %d"), D.Battles),
		FString::Printf(TEXT("Menaces suppr.    %d"), D.Kills),
		FString::Printf(TEXT("Octets            %d"), D.Gold) };
	for (int32 i = 0; i < Stats.Num(); ++i)
	{
		Txt(Stats[i], 610.f, 556.f + i * 42.f, 28.f, ColWhite);
	}

	Txt(TEXT("Merci d'avoir joué à KERNEL QUEST !"), VW * 0.5f, 880.f, 40.f, ColYellow, EKQAlign::Center);
	if (FMath::Fmod(Time, 1.f) < 0.65f)
	{
		Txt(TEXT("Entrée : retour à l'écran titre"), VW * 0.5f, 970.f, 24.f, ColGrey, EKQAlign::Center);
	}
}

void AKQHUD::DrawToasts()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	for (int32 i = 0; i < GM->Toasts.Num(); ++i)
	{
		const FKQToast& Toast = GM->Toasts[i];
		const float Age = Now - Toast.Time;
		const float Alpha = FMath::Clamp(4.f - Age, 0.f, 1.f) * FMath::Clamp(Age * 6.f, 0.f, 1.f);
		const float W = TextWidth(Toast.Text, 24.f) + 60.f;
		const float Y = 24.f + i * 58.f;
		Frame(VW * 0.5f - W * 0.5f, Y, W, 48.f, WithAlpha(ColPanel, 0.9f * Alpha), WithAlpha(ColAccent, Alpha), 2.f);
		Txt(Toast.Text, VW * 0.5f, Y + 10.f, 24.f, WithAlpha(ColWhite, Alpha), EKQAlign::Center);
	}
}
