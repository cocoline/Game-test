// Kernel Quest - types partagés (énumérations, statistiques, données de sauvegarde)
#pragma once

#include "CoreMinimal.h"
#include "KQTypes.generated.h"

/** Type de dégâts. Chaque menace possède une faiblesse (+50 % de dégâts). */
UENUM()
enum class EKQElement : uint8
{
	None,
	Logiciel,
	Reseau,
	Materiel
};

/** Altérations d'état en combat. */
UENUM()
enum class EKQStatus : uint8
{
	None,
	Infecte,   // perd 6 % de ses PV max à chaque fin de tour
	Gele,      // "écran bleu" : passe son prochain tour
	Bouclier,  // pare-feu renforcé : défense x1.8
	Overclock  // CPU x1.35
};

UENUM()
enum class EKQSkillEffect : uint8
{
	Damage,    // une cible
	DamageAll, // toutes les menaces
	Heal,      // soigne Power * PV max
	BuffSelf,  // applique Status sur soi
	Debuff,    // dégâts + applique Status sur la cible
	Cure       // retire Infecté/Gelé + soigne Power * PV max
};

UENUM()
enum class EKQItemType : uint8
{
	Consumable,
	Weapon,
	Armor,
	Key
};

UENUM()
enum class EKQItemEffect : uint8
{
	None,
	HealHP,
	HealRAM,
	Cure,
	FullRestore,
	DamageAll
};

UENUM()
enum class EKQEnemyAbility : uint8
{
	None,
	Infect,
	Freeze,
	DrainRAM,
	HeavyHit,
	HealSelf
};

UENUM()
enum class EKQGameState : uint8
{
	Title,
	ClassSelect,
	Exploration,
	Dialogue,
	Combat,
	Menu,
	Shop,
	GameOver,
	Ending
};

UENUM()
enum class EKQQuestState : uint8
{
	NotStarted,
	Active,
	ReadyToTurnIn,
	Completed
};

UENUM()
enum class EKQNpcRole : uint8
{
	Lore,
	QuestGiver,
	Shop,
	Healer
};

UENUM()
enum class EKQInput : uint8
{
	Up,
	Down,
	Left,
	Right,
	Confirm,
	Cancel,
	Menu
};

UENUM()
enum class EKQDialogueAction : uint8
{
	None,
	OpenShop,
	StartBoss,
	GameEnding
};

/** Statistiques d'un combattant. */
struct FKQStats
{
	int32 MaxHP = 0;
	int32 MaxRAM = 0;
	int32 CPU = 0;       // attaque
	int32 Firewall = 0;  // défense
	int32 Bandwidth = 0; // vitesse / esquive / fuite
	int32 Luck = 0;      // % de coup critique

	FKQStats() {}
	FKQStats(int32 InHP, int32 InRAM, int32 InCPU, int32 InFW, int32 InBW, int32 InLuck)
		: MaxHP(InHP), MaxRAM(InRAM), CPU(InCPU), Firewall(InFW), Bandwidth(InBW), Luck(InLuck)
	{
	}

	FKQStats operator+(const FKQStats& O) const
	{
		return FKQStats(MaxHP + O.MaxHP, MaxRAM + O.MaxRAM, CPU + O.CPU, Firewall + O.Firewall, Bandwidth + O.Bandwidth, Luck + O.Luck);
	}

	FKQStats operator*(int32 K) const
	{
		return FKQStats(MaxHP * K, MaxRAM * K, CPU * K, Firewall * K, Bandwidth * K, Luck * K);
	}
};

// ---------------------------------------------------------------------------
// Données de sauvegarde (sérialisées par UKQSaveGame)
// ---------------------------------------------------------------------------

USTRUCT()
struct FKQInventoryEntry
{
	GENERATED_BODY()

	UPROPERTY()
	FName ItemId;

	UPROPERTY()
	int32 Count = 0;
};

USTRUCT()
struct FKQQuestProgress
{
	GENERATED_BODY()

	UPROPERTY()
	FName QuestId;

	UPROPERTY()
	EKQQuestState State = EKQQuestState::NotStarted;

	UPROPERTY()
	int32 Progress = 0;
};

USTRUCT()
struct FKQGameData
{
	GENERATED_BODY()

	UPROPERTY()
	FName ClassId;

	UPROPERTY()
	FString HeroName = TEXT("Root");

	UPROPERTY()
	int32 Level = 1;

	UPROPERTY()
	int32 XP = 0;

	UPROPERTY()
	int32 HP = 1;

	UPROPERTY()
	int32 RAM = 0;

	/** Monnaie du jeu : les octets. */
	UPROPERTY()
	int32 Gold = 0;

	UPROPERTY()
	FName Weapon;

	UPROPERTY()
	FName Armor;

	UPROPERTY()
	TArray<FKQInventoryEntry> Inventory;

	UPROPERTY()
	TArray<FKQQuestProgress> Quests;

	/** Drapeaux de progression : boss vaincus, coffres ouverts... */
	UPROPERTY()
	TArray<FName> Flags;

	UPROPERTY()
	int32 MapIndex = 0;

	UPROPERTY()
	FIntPoint Pos = FIntPoint(0, 0);

	UPROPERTY()
	int32 Kills = 0;

	UPROPERTY()
	int32 Battles = 0;

	UPROPERTY()
	float PlayTime = 0.f;
};
