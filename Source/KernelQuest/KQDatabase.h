// Kernel Quest - base de données du contenu (classes, compétences, objets, menaces, quêtes, cartes)
#pragma once

#include "CoreMinimal.h"
#include "KQTypes.h"

struct FKQSkillDef
{
	FName Id;
	FString Name;
	FString Desc;
	EKQSkillEffect Effect = EKQSkillEffect::Damage;
	EKQElement Element = EKQElement::None;
	int32 Cost = 0;
	float Power = 1.f;
	EKQStatus Status = EKQStatus::None;
	int32 UnlockLevel = 1;

	bool NeedsTarget() const { return Effect == EKQSkillEffect::Damage || Effect == EKQSkillEffect::Debuff; }
};

struct FKQClassDef
{
	FName Id;
	FString Name;
	FString Desc;
	FKQStats Base;
	FKQStats Growth;
	TArray<FName> Skills;
	FLinearColor Color = FLinearColor::White;
	FName StartWeapon;
	FName StartArmor;
};

struct FKQItemDef
{
	FName Id;
	FString Name;
	FString Desc;
	EKQItemType Type = EKQItemType::Consumable;
	EKQItemEffect Effect = EKQItemEffect::None;
	/** Soin / dégâts pour un consommable, bonus de CPU (arme) ou de Pare-feu (armure). */
	int32 Value = 0;
	int32 Price = 0;

	bool IsEquipment() const { return Type == EKQItemType::Weapon || Type == EKQItemType::Armor; }
	int32 SellPrice() const { return FMath::Max(1, Price / 2); }
};

struct FKQEnemyAbilityDef
{
	EKQEnemyAbility Type = EKQEnemyAbility::None;
	int32 Chance = 0;
	FString Name;

	FKQEnemyAbilityDef() {}
	FKQEnemyAbilityDef(EKQEnemyAbility InType, int32 InChance, const TCHAR* InName) : Type(InType), Chance(InChance), Name(InName) {}
};

struct FKQEnemyDef
{
	FName Id;
	FString Name;
	FString Face;
	FKQStats Stats;
	EKQElement Weakness = EKQElement::None;
	TArray<FKQEnemyAbilityDef> Abilities;
	int32 XP = 0;
	int32 Gold = 0;
	FName Drop;
	int32 DropChance = 0;
	FLinearColor Color = FLinearColor::White;
	bool bBoss = false;
};

struct FKQQuestDef
{
	FName Id;
	FString Title;
	FString Desc;
	FName Prereq;
	FName TargetEnemy; // quête de type "éliminer N menaces"
	FName TargetFlag;  // quête de type "atteindre un drapeau" (boss vaincu...)
	int32 Count = 1;
	TArray<FString> IntroLines;
	FString ProgressLine;
	TArray<FString> CompleteLines;
	int32 RewardXP = 0;
	int32 RewardGold = 0;
	FName RewardItem;
	int32 RewardItemCount = 0;
	bool bMain = false;
};

struct FKQNpcDef
{
	FString Name;
	EKQNpcRole Role = EKQNpcRole::Lore;
	TArray<FString> Lines;
	TArray<FName> Quests;
	TArray<FName> ShopItems;
	FLinearColor Color = FLinearColor::White;
};

struct FKQWarpDef
{
	TCHAR Symbol = 'a';
	int32 TargetMap = 0;
	FIntPoint TargetPos = FIntPoint(1, 1);
	FName RequiredItem;
	FString LockedMessage;
};

struct FKQChestDef
{
	FName ItemId;
	int32 Count = 0;
	int32 Gold = 0;
};

/**
 * Carte en ASCII :
 *  #  mur          .  sol           ,  zone de rencontres aléatoires
 *  ~  flux de données (infranchissable)  T  baie de câbles (obstacle)
 *  C  coffre       S  terminal de sauvegarde    B  boss
 *  1-9 PNJ (index dans Npcs)   a-z téléporteurs (voir Warps)
 */
struct FKQMapDef
{
	FString Name;
	TArray<FString> Rows;
	TArray<FKQNpcDef> Npcs;
	TArray<FKQWarpDef> Warps;
	TArray<FKQChestDef> Chests;
	TArray<FName> EnemyPool;
	int32 MaxGroup = 3;
	int32 EncounterRate = 9;
	FName BossId;
	FName BossFlag;
	TArray<FString> BossIntro;
	FIntPoint StartPos = FIntPoint(1, 1);
	FLinearColor FloorColor = FLinearColor::Gray;
	FLinearColor AltFloorColor = FLinearColor::Gray;
	FLinearColor EncounterColor = FLinearColor::Green;
	FLinearColor WallColor = FLinearColor::Black;
	FLinearColor ObstacleColor = FLinearColor::Green;
	float WallHeight = 1.5f;

	int32 Height() const { return Rows.Num(); }
	int32 Width() const { return Rows.Num() > 0 ? Rows[0].Len() : 0; }

	TCHAR At(int32 X, int32 Y) const
	{
		if (Y < 0 || Y >= Rows.Num() || X < 0 || X >= Rows[Y].Len())
		{
			return '#';
		}
		return Rows[Y][X];
	}

	const FKQWarpDef* FindWarp(TCHAR Symbol) const
	{
		for (const FKQWarpDef& W : Warps)
		{
			if (W.Symbol == Symbol)
			{
				return &W;
			}
		}
		return nullptr;
	}

	/** Index (ordre de lecture) du coffre situé en X,Y, ou INDEX_NONE. */
	int32 ChestIndexAt(int32 X, int32 Y) const
	{
		int32 Index = 0;
		for (int32 Row = 0; Row < Rows.Num(); ++Row)
		{
			for (int32 Col = 0; Col < Rows[Row].Len(); ++Col)
			{
				if (Rows[Row][Col] == 'C')
				{
					if (Row == Y && Col == X)
					{
						return Index;
					}
					++Index;
				}
			}
		}
		return INDEX_NONE;
	}
};

/** Tout le contenu du jeu, construit une seule fois en mémoire. */
class FKQDatabase
{
public:
	static const FKQDatabase& Get();

	const FKQClassDef* FindClass(FName Id) const { return Classes.Find(Id); }
	const FKQSkillDef* FindSkill(FName Id) const { return Skills.Find(Id); }
	const FKQItemDef* FindItem(FName Id) const { return Items.Find(Id); }
	const FKQEnemyDef* FindEnemy(FName Id) const { return Enemies.Find(Id); }
	const FKQQuestDef* FindQuest(FName Id) const { return Quests.Find(Id); }

	TArray<FName> ClassOrder;
	TMap<FName, FKQClassDef> Classes;
	TMap<FName, FKQSkillDef> Skills;
	TMap<FName, FKQItemDef> Items;
	TMap<FName, FKQEnemyDef> Enemies;
	TArray<FName> QuestOrder;
	TMap<FName, FKQQuestDef> Quests;
	TArray<FKQMapDef> Maps;

	/** Drapeau posé quand le boss final est vaincu. */
	static FName FlagBossFinal() { return FName(TEXT("BOSS_FINAL")); }

private:
	FKQDatabase();
	void BuildSkills();
	void BuildClasses();
	void BuildItems();
	void BuildEnemies();
	void BuildQuests();
	void BuildMaps();
};
