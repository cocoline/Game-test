// Kernel Quest - mode de jeu : machine à états et règles du RPG
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "KQTypes.h"
#include "KQCombat.h"
#include "KQSynth.h"
#include "KQGameMode.generated.h"

class AKQPlayerPawn;
class AKQWorldBuilder;
class AKQAudioManager;
struct FKQMapDef;
struct FKQClassDef;
struct FKQNpcDef;

/** Onglets du menu principal. */
UENUM()
enum class EKQMenuTab : uint8
{
	Status,
	Items,
	Equipment,
	Skills,
	Quests,
	System,
	Count
};

struct FKQToast
{
	FString Text;
	float Time = 0.f;
};

UCLASS()
class KERNELQUEST_API AKQGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AKQGameMode();

	virtual void Tick(float DeltaSeconds) override;

	// ------------------------------------------------------------------ Entrées
	void HandleInput(EKQInput Input);
	/** Appelé chaque frame par le contrôleur tant qu'une direction est maintenue. */
	void TryMove(FIntPoint Dir, bool bFreshPress);
	/** Appelé par le pion quand il a atteint sa case. */
	void OnStepFinished();

	// ------------------------------------------------------------------ Données
	UPROPERTY()
	FKQGameData Data;

	EKQGameState State = EKQGameState::Title;

	UPROPERTY()
	TObjectPtr<UKQCombat> Combat;

	// Dialogue
	TArray<FString> DialogueLines;
	int32 DialogueIndex = 0;
	EKQDialogueAction DialogueAction = EKQDialogueAction::None;

	// Menus
	int32 TitleCursor = 0;
	int32 ClassCursor = 0;
	int32 GameOverCursor = 0;
	EKQMenuTab MenuTab = EKQMenuTab::Status;
	int32 MenuCursor = 0;
	TArray<FName> ShopStock;
	FString ShopName;
	int32 ShopCursor = 0;
	bool bShopSelling = false;

	TArray<FKQToast> Toasts;
	float FadeAlpha = 1.f;
	FIntPoint Facing = FIntPoint(0, 1);

	// ------------------------------------------------------------------ Requêtes
	const FKQMapDef& GetCurrentMap() const;
	const FKQClassDef* GetHeroClass() const;
	FKQStats GetHeroStats() const;
	TArray<FName> GetUnlockedSkills() const;
	TArray<FName> GetConsumables() const;
	TArray<FName> GetOwnedEquipment() const;
	TArray<FName> GetMenuItems() const;
	TArray<FName> GetShopList() const;
	TArray<FString> GetTitleOptions() const;
	TArray<FString> GetGameOverOptions() const;
	TArray<FString> GetSystemOptions() const;
	static int32 XPToNext(int32 Level);
	static int32 MaxLevel() { return 20; }

	int32 GetItemCount(FName ItemId) const;
	void AddItem(FName ItemId, int32 Count);
	bool RemoveItem(FName ItemId, int32 Count);

	bool HasFlag(FName Flag) const { return Data.Flags.Contains(Flag); }
	void SetFlag(FName Flag);

	EKQQuestState GetQuestState(FName QuestId) const;
	const FKQQuestProgress* FindQuestProgress(FName QuestId) const;
	/** Texte de l'objectif principal en cours, pour le HUD. */
	FString GetMainObjective() const;
	/** Quêtes à afficher à l'écran : en cours ou à rendre (les terminées disparaissent). */
	TArray<FName> GetTrackedQuests() const;
	/** Nom du PNJ qui donne la quête (pour "retourner voir ..."). */
	FString GetQuestGiverName(FName QuestId) const;
	/** "!" = quête disponible, "?" = quête à rendre, vide sinon. */
	FString GetNpcQuestMarker(const FKQNpcDef& Npc) const;

	/** Tuile effective (coffres ouverts et boss vaincus remplacés par du sol). */
	TCHAR GetTile(int32 X, int32 Y) const;
	FName GetChestFlag(int32 MapIndex, int32 X, int32 Y) const;
	static bool IsWarpTile(TCHAR C) { return C >= 'a' && C <= 'z'; }
	static bool IsWalkableTile(TCHAR C) { return C == '.' || C == ',' || IsWarpTile(C); }

	bool HasSaveGame() const;
	void Notify(const FString& Text);

	// ------------------------------------------------------------------ Son
	/** Joue un bruitage (Delay en secondes). */
	void PlaySfx(KQSynth::Sfx Effect, float Delay = 0.f);
	/** Choisit la musique selon l'écran et la zone en cours. */
	void UpdateMusic();

	// ------------------------------------------------------------------ Combat
	void ApplyVictory(const TArray<FName>& Killed, int32 XP, int32 Gold, const TArray<FName>& Drops, TArray<FString>& OutLines);
	void OnCombatFinished(EKQCombatPhase Result);

private:
	UPROPERTY()
	TObjectPtr<AKQPlayerPawn> HeroPawn;

	UPROPERTY()
	TObjectPtr<AKQWorldBuilder> WorldBuilder;

	UPROPERTY()
	TObjectPtr<AKQAudioManager> Audio;

	/** Un bruitage précis a déjà été joué pour l'entrée en cours (sinon : son d'interface générique). */
	bool bSfxPlayedThisInput = false;

	bool bInitialized = false;
	/** Les marqueurs des PNJ doivent être redessinés au retour en exploration. */
	bool bWorldDirty = false;
	mutable bool bSaveExistsCache = false;
	mutable float SaveCheckTime = -100.f;
	bool bCurrentFightIsBoss = false;
	int32 StepsSinceBattle = 0;
	float InputBlockedUntil = 0.f;

	void InitializeWorld();
	void SetState(EKQGameState NewState);

	// Partie
	void StartNewGame(FName ClassId);
	void ChangeMap(int32 MapIndex, FIntPoint Pos);
	void RebuildWorld();
	void RestoreHero();
	void GrantXP(int32 Amount, TArray<FString>& OutLines);
	void SaveGame();
	bool LoadGame();

	// Exploration
	void Interact(FIntPoint Tile);
	void InteractNpc(int32 NpcIndex);
	void OpenChest(FIntPoint Tile);
	void TriggerBoss();
	void TryRandomEncounter();
	void StartCombat(const TArray<FName>& EnemyIds, bool bBoss);

	// Dialogue
	void StartDialogue(const TArray<FString>& Lines, EKQDialogueAction Action = EKQDialogueAction::None);
	void AdvanceDialogue();

	// Quêtes
	FKQQuestProgress& GetOrAddQuest(FName QuestId);
	void AcceptQuest(FName QuestId, TArray<FString>& OutLines);
	void CompleteQuest(FName QuestId, TArray<FString>& OutLines);
	void RefreshFlagQuests();

	// Écrans
	void HandleTitleInput(EKQInput Input);
	void HandleClassSelectInput(EKQInput Input);
	void HandleExplorationInput(EKQInput Input);
	void HandleMenuInput(EKQInput Input);
	void HandleShopInput(EKQInput Input);
	void HandleGameOverInput(EKQInput Input);
	void HandleEndingInput(EKQInput Input);

	void UseItemFromMenu(FName ItemId);
	void EquipItem(FName ItemId);
	void BuyItem(FName ItemId);
	void SellItem(FName ItemId);
	void QuitGame();
	void CycleVolume(bool bMusic);
};
