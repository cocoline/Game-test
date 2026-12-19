// Kernel Quest - combat au tour par tour
#include "KQCombat.h"
#include "KQUtils.h"
#include "KQGameMode.h"
#include "KQDatabase.h"
#include "Engine/World.h"

// ---------------------------------------------------------------------------
// FKQCombatant
// ---------------------------------------------------------------------------
bool FKQCombatant::HasStatus(EKQStatus S) const
{
	for (const FKQStatusInstance& I : Statuses)
	{
		if (I.Type == S && I.Turns > 0)
		{
			return true;
		}
	}
	return false;
}

void FKQCombatant::AddStatus(EKQStatus S, int32 Turns)
{
	for (FKQStatusInstance& I : Statuses)
	{
		if (I.Type == S)
		{
			I.Turns = FMath::Max(I.Turns, Turns);
			return;
		}
	}
	FKQStatusInstance New;
	New.Type = S;
	New.Turns = Turns;
	Statuses.Add(New);
}

void FKQCombatant::RemoveStatus(EKQStatus S)
{
	Statuses.RemoveAll([S](const FKQStatusInstance& I) { return I.Type == S; });
}

// ---------------------------------------------------------------------------
// UKQCombat
// ---------------------------------------------------------------------------
TArray<FString> UKQCombat::GetCommandNames()
{
	return { TEXT("Attaquer"), TEXT("Compétences"), TEXT("Objets"), TEXT("Fuir") };
}

float UKQCombat::Now() const
{
	const UWorld* World = GameMode ? GameMode->GetWorld() : nullptr;
	return World ? World->GetTimeSeconds() : 0.f;
}

void UKQCombat::Begin(AKQGameMode* InGameMode, const TArray<FName>& EnemyIds, bool bInBossFight)
{
	GameMode = InGameMode;
	bBossFight = bInBossFight;
	Phase = EKQCombatPhase::Command;
	Cursor = 0;
	SubCursor = 0;
	TargetCursor = 0;
	Round = 1;
	Log.Reset();
	ResultLines.Reset();
	Enemies.Reset();

	// --- Héros
	const FKQGameData& Data = GameMode->Data;
	Hero = FKQCombatant();
	Hero.bPlayer = true;
	Hero.Name = Data.HeroName;
	Hero.Stats = GameMode->GetHeroStats();
	Hero.HP = FMath::Clamp(Data.HP, 1, Hero.Stats.MaxHP);
	Hero.RAM = FMath::Clamp(Data.RAM, 0, Hero.Stats.MaxRAM);
	if (const FKQClassDef* Class = GameMode->GetHeroClass())
	{
		Hero.Color = Class->Color;
	}

	// --- Menaces (on suffixe A, B, C... les doublons)
	const FKQDatabase& DB = FKQDatabase::Get();
	TMap<FName, int32> TotalPerId;
	for (const FName& Id : EnemyIds)
	{
		TotalPerId.FindOrAdd(Id)++;
	}
	TMap<FName, int32> SeenPerId;
	for (const FName& Id : EnemyIds)
	{
		const FKQEnemyDef* Def = DB.FindEnemy(Id);
		if (!Def)
		{
			continue;
		}
		FKQCombatant E;
		E.DefId = Id;
		E.Name = Def->Name;
		if (TotalPerId[Id] > 1)
		{
			const int32 Index = SeenPerId.FindOrAdd(Id)++;
			E.Name += FString::Printf(TEXT(" %c"), TCHAR('A' + Index));
		}
		E.Face = Def->Face;
		E.Stats = Def->Stats;
		E.HP = Def->Stats.MaxHP;
		E.Weakness = Def->Weakness;
		E.Color = Def->Color;
		E.bBoss = Def->bBoss;
		Enemies.Add(E);
	}

	if (bBossFight && Enemies.Num() > 0)
	{
		AddLog(FString::Printf(TEXT("ALERTE CRITIQUE : %s bloque le passage !"), *Enemies[0].Name));
	}
	else
	{
		AddLog(Enemies.Num() > 1 ? TEXT("Des menaces surgissent du flux de données !") : TEXT("Une menace surgit du flux de données !"));
	}
	RefreshLists();
}

int32 UKQCombat::GetAliveEnemyCount() const
{
	int32 Count = 0;
	for (const FKQCombatant& E : Enemies)
	{
		Count += E.IsAlive() ? 1 : 0;
	}
	return Count;
}

void UKQCombat::AddLog(const FString& Line)
{
	Log.Add(Line);
	while (Log.Num() > 7)
	{
		Log.RemoveAt(0);
	}
}

void UKQCombat::RefreshLists()
{
	SkillList = GameMode->GetUnlockedSkills();
	ItemList = GameMode->GetConsumables();
}

int32 UKQCombat::FirstAliveIndex() const
{
	for (int32 i = 0; i < Enemies.Num(); ++i)
	{
		if (Enemies[i].IsAlive())
		{
			return i;
		}
	}
	return INDEX_NONE;
}

void UKQCombat::MoveTarget(int32 Dir)
{
	if (Enemies.Num() == 0)
	{
		return;
	}
	int32 Index = TargetCursor;
	for (int32 Step = 0; Step < Enemies.Num(); ++Step)
	{
		Index = (Index + Dir + Enemies.Num()) % Enemies.Num();
		if (Enemies[Index].IsAlive())
		{
			TargetCursor = Index;
			return;
		}
	}
}

// ---------------------------------------------------------------------------
// Entrées
// ---------------------------------------------------------------------------
void UKQCombat::HandleInput(EKQInput Input)
{
	auto Wrap = [](int32 Value, int32 Num) { return Num <= 0 ? 0 : (Value % Num + Num) % Num; };

	switch (Phase)
	{
	case EKQCombatPhase::Command:
		if (Input == EKQInput::Up) { Cursor = Wrap(Cursor - 1, 4); }
		else if (Input == EKQInput::Down) { Cursor = Wrap(Cursor + 1, 4); }
		else if (Input == EKQInput::Confirm) { ChooseCommand(); }
		break;

	case EKQCombatPhase::SkillSelect:
		if (Input == EKQInput::Up) { SubCursor = Wrap(SubCursor - 1, SkillList.Num()); }
		else if (Input == EKQInput::Down) { SubCursor = Wrap(SubCursor + 1, SkillList.Num()); }
		else if (Input == EKQInput::Cancel || Input == EKQInput::Menu) { Phase = EKQCombatPhase::Command; }
		else if (Input == EKQInput::Confirm) { ChooseSkill(); }
		break;

	case EKQCombatPhase::ItemSelect:
		if (Input == EKQInput::Up) { SubCursor = Wrap(SubCursor - 1, ItemList.Num()); }
		else if (Input == EKQInput::Down) { SubCursor = Wrap(SubCursor + 1, ItemList.Num()); }
		else if (Input == EKQInput::Cancel || Input == EKQInput::Menu) { Phase = EKQCombatPhase::Command; }
		else if (Input == EKQInput::Confirm) { ChooseItem(); }
		break;

	case EKQCombatPhase::TargetSelect:
		if (Input == EKQInput::Left || Input == EKQInput::Up) { MoveTarget(-1); }
		else if (Input == EKQInput::Right || Input == EKQInput::Down) { MoveTarget(1); }
		else if (Input == EKQInput::Cancel || Input == EKQInput::Menu)
		{
			Phase = PendingAction == EKQActionType::Skill ? EKQCombatPhase::SkillSelect : EKQCombatPhase::Command;
		}
		else if (Input == EKQInput::Confirm) { ExecuteRound(TargetCursor); }
		break;

	case EKQCombatPhase::Victory:
	case EKQCombatPhase::Defeat:
	case EKQCombatPhase::Fled:
		if (Input == EKQInput::Confirm)
		{
			GameMode->OnCombatFinished(Phase);
		}
		break;
	}
}

void UKQCombat::Sfx(KQSynth::Sfx Effect)
{
	if (GameMode)
	{
		GameMode->PlaySfx(Effect, SfxDelay);
	}
	SfxDelay += 0.22f;
}

void UKQCombat::ChooseCommand()
{
	switch (Cursor)
	{
	case 0:
		PendingAction = EKQActionType::Attack;
		PendingId = NAME_None;
		BeginTargeting();
		break;
	case 1:
		RefreshLists();
		if (SkillList.Num() == 0)
		{
			AddLog(TEXT("Aucune compétence disponible."));
			GameMode->PlaySfx(KQSynth::Sfx::Error);
			return;
		}
		SubCursor = FMath::Clamp(SubCursor, 0, SkillList.Num() - 1);
		Phase = EKQCombatPhase::SkillSelect;
		break;
	case 2:
		RefreshLists();
		if (ItemList.Num() == 0)
		{
			AddLog(TEXT("Inventaire vide : aucun consommable."));
			GameMode->PlaySfx(KQSynth::Sfx::Error);
			return;
		}
		SubCursor = FMath::Clamp(SubCursor, 0, ItemList.Num() - 1);
		Phase = EKQCombatPhase::ItemSelect;
		break;
	default:
		if (bBossFight)
		{
			AddLog(TEXT("Impossible de fuir : le processus est verrouillé !"));
			GameMode->PlaySfx(KQSynth::Sfx::Error);
			return;
		}
		PendingAction = EKQActionType::Flee;
		ExecuteRound(INDEX_NONE);
		break;
	}
}

void UKQCombat::ChooseSkill()
{
	if (!SkillList.IsValidIndex(SubCursor))
	{
		return;
	}
	const FKQSkillDef* Skill = FKQDatabase::Get().FindSkill(SkillList[SubCursor]);
	if (!Skill)
	{
		return;
	}
	if (Hero.RAM < Skill->Cost)
	{
		AddLog(FString::Printf(TEXT("RAM insuffisante pour %s (%d requis)."), *Skill->Name, Skill->Cost));
		GameMode->PlaySfx(KQSynth::Sfx::Error);
		return;
	}
	PendingAction = EKQActionType::Skill;
	PendingId = Skill->Id;
	if (Skill->NeedsTarget())
	{
		BeginTargeting();
	}
	else
	{
		ExecuteRound(INDEX_NONE);
	}
}

void UKQCombat::ChooseItem()
{
	if (!ItemList.IsValidIndex(SubCursor))
	{
		return;
	}
	PendingAction = EKQActionType::Item;
	PendingId = ItemList[SubCursor];
	ExecuteRound(INDEX_NONE);
}

void UKQCombat::BeginTargeting()
{
	if (!Enemies.IsValidIndex(TargetCursor) || !Enemies[TargetCursor].IsAlive())
	{
		TargetCursor = FirstAliveIndex();
	}
	if (GetAliveEnemyCount() <= 1)
	{
		ExecuteRound(TargetCursor);
		return;
	}
	Phase = EKQCombatPhase::TargetSelect;
}

// ---------------------------------------------------------------------------
// Déroulement d'un tour
// ---------------------------------------------------------------------------
void UKQCombat::ExecuteRound(int32 TargetIndex)
{
	SfxDelay = 0.f;
	ResolveHeroAction(TargetIndex);
	if (Phase == EKQCombatPhase::Fled)
	{
		return;
	}
	Hero.bFreezeImmune = false;
	if (CheckEnd())
	{
		return;
	}

	for (FKQCombatant& Enemy : Enemies)
	{
		EnemyTurn(Enemy);
		if (CheckEnd())
		{
			return;
		}
	}

	EndOfRound();
	if (CheckEnd())
	{
		return;
	}
	StartHeroTurn();
}

void UKQCombat::StartHeroTurn()
{
	++Round;
	Phase = EKQCombatPhase::Command;
	RefreshLists();

	if (Hero.HasStatus(EKQStatus::Gele))
	{
		// Écran bleu : le héros perd son tour, les menaces rejouent.
		Hero.RemoveStatus(EKQStatus::Gele);
		Hero.bFreezeImmune = true;
		AddLog(FString::Printf(TEXT("ÉCRAN BLEU ! %s est gelé et perd son tour."), *Hero.Name));
		for (FKQCombatant& Enemy : Enemies)
		{
			EnemyTurn(Enemy);
			if (CheckEnd())
			{
				return;
			}
		}
		EndOfRound();
		if (CheckEnd())
		{
			return;
		}
		++Round;
		Phase = EKQCombatPhase::Command;
	}
}

void UKQCombat::ResolveHeroAction(int32 TargetIndex)
{
	const FKQDatabase& DB = FKQDatabase::Get();
	FKQCombatant* Target = Enemies.IsValidIndex(TargetIndex) ? &Enemies[TargetIndex] : nullptr;
	if (Target && !Target->IsAlive())
	{
		const int32 Alive = FirstAliveIndex();
		Target = Alive != INDEX_NONE ? &Enemies[Alive] : nullptr;
	}

	switch (PendingAction)
	{
	case EKQActionType::Attack:
		if (Target)
		{
			DealDamage(Hero, *Target, 1.f, EKQElement::None, TEXT("Attaque"));
		}
		break;

	case EKQActionType::Skill:
	{
		const FKQSkillDef* Skill = DB.FindSkill(PendingId);
		if (!Skill)
		{
			break;
		}
		Hero.RAM -= Skill->Cost;
		switch (Skill->Effect)
		{
		case EKQSkillEffect::Damage:
			if (Target)
			{
				DealDamage(Hero, *Target, Skill->Power, Skill->Element, Skill->Name);
			}
			break;
		case EKQSkillEffect::DamageAll:
			AddLog(FString::Printf(TEXT("%s lance %s !"), *Hero.Name, *Skill->Name));
			for (FKQCombatant& E : Enemies)
			{
				if (E.IsAlive())
				{
					DealDamage(Hero, E, Skill->Power, Skill->Element, Skill->Name);
				}
			}
			break;
		case EKQSkillEffect::Heal:
			AddLog(FString::Printf(TEXT("%s utilise %s."), *Hero.Name, *Skill->Name));
			HealCombatant(Hero, FMath::RoundToInt(Hero.Stats.MaxHP * Skill->Power));
			break;
		case EKQSkillEffect::BuffSelf:
			AddLog(FString::Printf(TEXT("%s utilise %s."), *Hero.Name, *Skill->Name));
			ApplyStatus(Hero, Skill->Status, 3);
			break;
		case EKQSkillEffect::Debuff:
			if (Target)
			{
				const int32 Damage = DealDamage(Hero, *Target, Skill->Power, Skill->Element, Skill->Name);
				if (Damage > 0 && Target->IsAlive())
				{
					if (Skill->Status == EKQStatus::Gele && Target->bBoss && FMath::RandRange(0, 99) < 50)
					{
						AddLog(FString::Printf(TEXT("%s résiste au gel !"), *Target->Name));
					}
					else
					{
						ApplyStatus(*Target, Skill->Status, Skill->Status == EKQStatus::Gele ? 1 : 3);
					}
				}
			}
			break;
		case EKQSkillEffect::Cure:
			AddLog(FString::Printf(TEXT("%s utilise %s."), *Hero.Name, *Skill->Name));
			CureCombatant(Hero);
			HealCombatant(Hero, FMath::RoundToInt(Hero.Stats.MaxHP * Skill->Power));
			break;
		}
		break;
	}

	case EKQActionType::Item:
	{
		const FKQItemDef* Item = DB.FindItem(PendingId);
		if (!Item || !GameMode->RemoveItem(PendingId, 1))
		{
			AddLog(TEXT("Objet introuvable."));
			break;
		}
		AddLog(FString::Printf(TEXT("%s utilise : %s."), *Hero.Name, *Item->Name));
		Sfx(KQSynth::Sfx::Item);
		switch (Item->Effect)
		{
		case EKQItemEffect::HealHP:
			HealCombatant(Hero, Item->Value);
			break;
		case EKQItemEffect::HealRAM:
		{
			const int32 Before = Hero.RAM;
			Hero.RAM = FMath::Min(Hero.Stats.MaxRAM, Hero.RAM + Item->Value);
			AddLog(FString::Printf(TEXT("+%d RAM."), Hero.RAM - Before));
			Sfx(KQSynth::Sfx::Heal);
			break;
		}
		case EKQItemEffect::Cure:
			CureCombatant(Hero);
			break;
		case EKQItemEffect::FullRestore:
			CureCombatant(Hero);
			Hero.HP = Hero.Stats.MaxHP;
			Hero.RAM = Hero.Stats.MaxRAM;
			AddLog(TEXT("PV et RAM entièrement restaurés."));
			Sfx(KQSynth::Sfx::Heal);
			break;
		case EKQItemEffect::DamageAll:
			for (FKQCombatant& E : Enemies)
			{
				if (E.IsAlive())
				{
					E.HP = FMath::Max(0, E.HP - Item->Value);
					E.FlashTime = Now();
					AddLog(FString::Printf(TEXT("%s subit %d dégâts."), *E.Name, Item->Value));
					Sfx(KQSynth::Sfx::Hit);
					if (!E.IsAlive())
					{
						AddLog(FString::Printf(TEXT("%s est supprimé !"), *E.Name));
						Sfx(KQSynth::Sfx::EnemyDie);
					}
				}
			}
			break;
		default:
			break;
		}
		RefreshLists();
		break;
	}

	case EKQActionType::Flee:
	{
		int32 EnemySpeed = 0;
		int32 Alive = 0;
		for (const FKQCombatant& E : Enemies)
		{
			if (E.IsAlive())
			{
				EnemySpeed += E.Stats.Bandwidth;
				++Alive;
			}
		}
		EnemySpeed = Alive > 0 ? EnemySpeed / Alive : 0;
		const int32 Chance = FMath::Clamp(55 + (Hero.Stats.Bandwidth - EnemySpeed) * 4, 20, 95);
		if (FMath::RandRange(0, 99) < Chance)
		{
			AddLog(TEXT("Vous coupez la connexion et prenez la fuite !"));
			Sfx(KQSynth::Sfx::Warp);
			SyncHeroToGame();
			Phase = EKQCombatPhase::Fled;
		}
		else
		{
			AddLog(TEXT("Échec de la fuite : le port est bloqué !"));
			Sfx(KQSynth::Sfx::Error);
		}
		break;
	}
	}
}

void UKQCombat::EnemyTurn(FKQCombatant& Enemy)
{
	if (!Enemy.IsAlive() || !Hero.IsAlive())
	{
		return;
	}
	if (Enemy.HasStatus(EKQStatus::Gele))
	{
		Enemy.RemoveStatus(EKQStatus::Gele);
		AddLog(FString::Printf(TEXT("%s est gelé et ne peut pas agir."), *Enemy.Name));
		return;
	}

	const FKQEnemyDef* Def = FKQDatabase::Get().FindEnemy(Enemy.DefId);
	const FKQEnemyAbilityDef* Chosen = nullptr;
	if (Def)
	{
		for (const FKQEnemyAbilityDef& Ability : Def->Abilities)
		{
			if (Ability.Type == EKQEnemyAbility::HealSelf && Enemy.HP > Enemy.Stats.MaxHP / 2)
			{
				continue;
			}
			if (FMath::RandRange(0, 99) < Ability.Chance)
			{
				Chosen = &Ability;
				break;
			}
		}
	}

	if (!Chosen)
	{
		DealDamage(Enemy, Hero, 1.f, EKQElement::None, Enemy.Name);
		return;
	}

	const FString Action = FString::Printf(TEXT("%s [%s]"), *Enemy.Name, *Chosen->Name);
	switch (Chosen->Type)
	{
	case EKQEnemyAbility::Infect:
		if (DealDamage(Enemy, Hero, 0.8f, EKQElement::None, Action) > 0 && Hero.IsAlive())
		{
			ApplyStatus(Hero, EKQStatus::Infecte, 3);
		}
		break;
	case EKQEnemyAbility::Freeze:
		if (DealDamage(Enemy, Hero, 0.7f, EKQElement::None, Action) > 0 && Hero.IsAlive() && !Hero.bFreezeImmune)
		{
			ApplyStatus(Hero, EKQStatus::Gele, 1);
		}
		break;
	case EKQEnemyAbility::DrainRAM:
		if (DealDamage(Enemy, Hero, 0.8f, EKQElement::None, Action) > 0)
		{
			const int32 Drain = FMath::Min(Hero.RAM, 8);
			Hero.RAM -= Drain;
			if (Drain > 0)
			{
				AddLog(FString::Printf(TEXT("%s aspire %d RAM !"), *Enemy.Name, Drain));
			}
		}
		break;
	case EKQEnemyAbility::HeavyHit:
		DealDamage(Enemy, Hero, 1.6f, EKQElement::None, Action);
		break;
	case EKQEnemyAbility::HealSelf:
		AddLog(FString::Printf(TEXT("%s utilise %s."), *Enemy.Name, *Chosen->Name));
		HealCombatant(Enemy, FMath::RoundToInt(Enemy.Stats.MaxHP * 0.15f));
		break;
	default:
		DealDamage(Enemy, Hero, 1.f, EKQElement::None, Enemy.Name);
		break;
	}
}

void UKQCombat::EndOfRound()
{
	auto Tick = [this](FKQCombatant& C)
	{
		if (!C.IsAlive())
		{
			return;
		}
		if (C.HasStatus(EKQStatus::Infecte))
		{
			const int32 Damage = FMath::Max(1, FMath::RoundToInt(C.Stats.MaxHP * 0.06f));
			C.HP = FMath::Max(0, C.HP - Damage);
			C.FlashTime = Now();
			AddLog(FString::Printf(TEXT("L'infection ronge %s : -%d PV."), *C.Name, Damage));
			Sfx(C.bPlayer ? KQSynth::Sfx::Hurt : KQSynth::Sfx::Debuff);
			if (!C.IsAlive())
			{
				AddLog(FString::Printf(TEXT("%s succombe à l'infection !"), *C.Name));
				if (!C.bPlayer)
				{
					Sfx(KQSynth::Sfx::EnemyDie);
				}
			}
		}
		for (FKQStatusInstance& S : C.Statuses)
		{
			if (S.Type != EKQStatus::Gele)
			{
				--S.Turns;
				if (S.Turns <= 0)
				{
					AddLog(FString::Printf(TEXT("%s : %s se dissipe."), *C.Name, *KQ::StatusName(S.Type)));
				}
			}
		}
		C.Statuses.RemoveAll([](const FKQStatusInstance& S) { return S.Turns <= 0; });
	};

	Tick(Hero);
	for (FKQCombatant& E : Enemies)
	{
		Tick(E);
	}
}

bool UKQCombat::CheckEnd()
{
	if (!Hero.IsAlive())
	{
		Phase = EKQCombatPhase::Defeat;
		AddLog(FString::Printf(TEXT("%s a été terminé... KERNEL PANIC."), *Hero.Name));
		SyncHeroToGame();
		return true;
	}
	if (GetAliveEnemyCount() == 0)
	{
		OnVictory();
		return true;
	}
	return false;
}

// ---------------------------------------------------------------------------
// Calculs
// ---------------------------------------------------------------------------
int32 UKQCombat::DealDamage(FKQCombatant& Attacker, FKQCombatant& Target, float Power, EKQElement Element, const FString& ActionName)
{
	// Esquive : dépend de l'écart de bande passante.
	const int32 Dodge = FMath::Clamp((Target.Stats.Bandwidth - Attacker.Stats.Bandwidth) * 2 + 4, 2, 25);
	if (FMath::RandRange(0, 99) < Dodge)
	{
		AddLog(FString::Printf(TEXT("%s : %s esquive !"), *ActionName, *Target.Name));
		Sfx(KQSynth::Sfx::Miss);
		return 0;
	}

	float Attack = Attacker.Stats.CPU * Power;
	if (Attacker.HasStatus(EKQStatus::Overclock))
	{
		Attack *= 1.35f;
	}
	float Defense = static_cast<float>(Target.Stats.Firewall);
	if (Target.HasStatus(EKQStatus::Bouclier))
	{
		Defense *= 1.8f;
	}

	// Formule "ratio" : dégâts = A² / (A + D)
	float Damage = Attack * Attack / FMath::Max(1.f, Attack + Defense);
	Damage *= FMath::FRandRange(0.9f, 1.1f);

	const bool bWeak = Element != EKQElement::None && Element == Target.Weakness;
	if (bWeak)
	{
		Damage *= 1.5f;
	}
	const bool bCrit = FMath::RandRange(0, 99) < FMath::Clamp(Attacker.Stats.Luck, 1, 50);
	if (bCrit)
	{
		Damage *= 1.6f;
	}

	const int32 Final = FMath::Max(1, FMath::RoundToInt(Damage));
	Target.HP = FMath::Max(0, Target.HP - Final);
	Target.FlashTime = Now();

	FString Line = FString::Printf(TEXT("%s : %s perd %d PV"), *ActionName, *Target.Name, Final);
	if (bCrit)
	{
		Line += TEXT(" - CRITIQUE");
	}
	if (bWeak)
	{
		Line += TEXT(" - FAIBLESSE");
	}
	AddLog(Line + TEXT("."));
	Sfx(Target.bPlayer ? KQSynth::Sfx::Hurt : (bCrit ? KQSynth::Sfx::Crit : KQSynth::Sfx::Hit));

	if (!Target.IsAlive())
	{
		AddLog(Target.bPlayer
			? FString::Printf(TEXT("%s est hors service !"), *Target.Name)
			: FString::Printf(TEXT("%s est supprimé ! (rm -f)"), *Target.Name));
		if (!Target.bPlayer)
		{
			Sfx(KQSynth::Sfx::EnemyDie);
		}
	}
	return Final;
}

void UKQCombat::ApplyStatus(FKQCombatant& Target, EKQStatus Status, int32 Turns)
{
	if (Status == EKQStatus::None)
	{
		return;
	}
	Target.AddStatus(Status, Turns);
	Sfx(Status == EKQStatus::Bouclier || Status == EKQStatus::Overclock ? KQSynth::Sfx::Buff : KQSynth::Sfx::Debuff);
	AddLog(FString::Printf(TEXT("%s : %s !"), *Target.Name, *KQ::StatusName(Status)));
}

void UKQCombat::HealCombatant(FKQCombatant& Target, int32 Amount)
{
	const int32 Before = Target.HP;
	Target.HP = FMath::Min(Target.Stats.MaxHP, Target.HP + FMath::Max(0, Amount));
	Sfx(KQSynth::Sfx::Heal);
	AddLog(FString::Printf(TEXT("%s récupère %d PV."), *Target.Name, Target.HP - Before));
}

void UKQCombat::CureCombatant(FKQCombatant& Target)
{
	const bool bHad = Target.HasStatus(EKQStatus::Infecte) || Target.HasStatus(EKQStatus::Gele);
	Target.RemoveStatus(EKQStatus::Infecte);
	Target.RemoveStatus(EKQStatus::Gele);
	if (bHad)
	{
		AddLog(FString::Printf(TEXT("%s est désinfecté."), *Target.Name));
	}
}

// ---------------------------------------------------------------------------
// Fin de combat
// ---------------------------------------------------------------------------
void UKQCombat::SyncHeroToGame()
{
	GameMode->Data.HP = FMath::Max(0, Hero.HP);
	GameMode->Data.RAM = FMath::Max(0, Hero.RAM);
}

void UKQCombat::OnVictory()
{
	Phase = EKQCombatPhase::Victory;
	SyncHeroToGame();

	const FKQDatabase& DB = FKQDatabase::Get();
	TArray<FName> Killed;
	TArray<FName> Drops;
	int32 XP = 0;
	int32 Gold = 0;
	for (const FKQCombatant& E : Enemies)
	{
		const FKQEnemyDef* Def = DB.FindEnemy(E.DefId);
		if (!Def)
		{
			continue;
		}
		Killed.Add(E.DefId);
		XP += Def->XP;
		Gold += Def->Gold;
		if (!Def->Drop.IsNone() && FMath::RandRange(0, 99) < Def->DropChance)
		{
			Drops.Add(Def->Drop);
		}
	}

	ResultLines.Reset();
	ResultLines.Add(TEXT("Toutes les menaces ont été éradiquées."));
	GameMode->ApplyVictory(Killed, XP, Gold, Drops, ResultLines);
}
