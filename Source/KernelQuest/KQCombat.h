// Kernel Quest - combat au tour par tour
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "KQTypes.h"
#include "KQSynth.h"
#include "KQCombat.generated.h"

class AKQGameMode;

UENUM()
enum class EKQCombatPhase : uint8
{
	Command,      // Attaquer / Compétences / Objets / Fuir
	SkillSelect,
	ItemSelect,
	TargetSelect,
	Victory,
	Defeat,
	Fled
};

UENUM()
enum class EKQActionType : uint8
{
	Attack,
	Skill,
	Item,
	Flee
};

struct FKQStatusInstance
{
	EKQStatus Type = EKQStatus::None;
	int32 Turns = 0;
};

struct FKQCombatant
{
	FName DefId;
	FString Name;
	FString Face;
	FKQStats Stats;
	int32 HP = 0;
	int32 RAM = 0;
	EKQElement Weakness = EKQElement::None;
	FLinearColor Color = FLinearColor::White;
	bool bBoss = false;
	bool bPlayer = false;
	/** Empêche d'enchaîner deux gels de suite sur le héros. */
	bool bFreezeImmune = false;
	TArray<FKQStatusInstance> Statuses;
	/** Instant du dernier coup reçu (effet de secousse dans le HUD). */
	float FlashTime = -100.f;

	bool IsAlive() const { return HP > 0; }
	bool HasStatus(EKQStatus S) const;
	void AddStatus(EKQStatus S, int32 Turns);
	void RemoveStatus(EKQStatus S);
};

UCLASS()
class UKQCombat : public UObject
{
	GENERATED_BODY()

public:
	void Begin(AKQGameMode* InGameMode, const TArray<FName>& EnemyIds, bool bInBossFight);
	void HandleInput(EKQInput Input);

	static TArray<FString> GetCommandNames();
	int32 GetAliveEnemyCount() const;
	float Now() const;

	// --- État lu par le HUD
	EKQCombatPhase Phase = EKQCombatPhase::Command;
	int32 Cursor = 0;
	int32 SubCursor = 0;
	int32 TargetCursor = 0;
	FKQCombatant Hero;
	TArray<FKQCombatant> Enemies;
	TArray<FString> Log;
	TArray<FString> ResultLines;
	TArray<FName> SkillList;
	TArray<FName> ItemList;
	bool bBossFight = false;
	int32 Round = 1;

private:
	UPROPERTY()
	TObjectPtr<AKQGameMode> GameMode;

	EKQActionType PendingAction = EKQActionType::Attack;
	/** Décalage des bruitages d'un même tour, pour qu'ils s'enchaînent au lieu de se superposer. */
	float SfxDelay = 0.f;
	void Sfx(KQSynth::Sfx Effect);
	FName PendingId;

	void AddLog(const FString& Line);
	void RefreshLists();
	void ChooseCommand();
	void ChooseSkill();
	void ChooseItem();
	void BeginTargeting();
	int32 FirstAliveIndex() const;
	void MoveTarget(int32 Dir);

	void ExecuteRound(int32 TargetIndex);
	void ResolveHeroAction(int32 TargetIndex);
	void EnemyTurn(FKQCombatant& Enemy);
	void EndOfRound();
	void StartHeroTurn();
	bool CheckEnd();

	int32 DealDamage(FKQCombatant& Attacker, FKQCombatant& Target, float Power, EKQElement Element, const FString& ActionName);
	void ApplyStatus(FKQCombatant& Target, EKQStatus Status, int32 Turns);
	void HealCombatant(FKQCombatant& Target, int32 Amount);
	void CureCombatant(FKQCombatant& Target);

	void OnVictory();
	void SyncHeroToGame();
};
