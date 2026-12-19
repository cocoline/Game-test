// Kernel Quest - mode de jeu : machine à états et règles du RPG
#include "KQGameMode.h"
#include "KQAudio.h"
#include "KQUtils.h"
#include "KernelQuest.h"
#include "KQDatabase.h"
#include "KQHUD.h"
#include "KQPlayerController.h"
#include "KQPlayerPawn.h"
#include "KQSaveGame.h"
#include "KQWorldBuilder.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

namespace
{
	int32 WrapIndex(int32 Value, int32 Num)
	{
		return Num <= 0 ? 0 : (Value % Num + Num) % Num;
	}
}

AKQGameMode::AKQGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;

	// Le pion est créé et possédé manuellement (pas de PlayerStart dans la map vide).
	DefaultPawnClass = nullptr;
	PlayerControllerClass = AKQPlayerController::StaticClass();
	HUDClass = AKQHUD::StaticClass();
}

// ===========================================================================
// Initialisation et boucle
// ===========================================================================
void AKQGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bInitialized)
	{
		InitializeWorld();
		return;
	}

	if (State != EKQGameState::Title && State != EKQGameState::ClassSelect && State != EKQGameState::Ending)
	{
		Data.PlayTime += DeltaSeconds;
	}

	FadeAlpha = FMath::Max(0.f, FadeAlpha - DeltaSeconds * 1.8f);
	UpdateMusic();

	const float Now = GetWorld()->GetTimeSeconds();
	Toasts.RemoveAll([Now](const FKQToast& T) { return Now - T.Time > 4.f; });
}

void AKQGameMode::InitializeWorld()
{
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!PC)
	{
		return; // on réessaie à la prochaine frame
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	WorldBuilder = World->SpawnActor<AKQWorldBuilder>(AKQWorldBuilder::StaticClass(), FTransform::Identity, Params);
	HeroPawn = World->SpawnActor<AKQPlayerPawn>(AKQPlayerPawn::StaticClass(), FTransform::Identity, Params);
	if (!WorldBuilder || !HeroPawn)
	{
		UE_LOG(LogKernelQuest, Error, TEXT("Impossible de créer le monde de Kernel Quest."));
		return;
	}
	PC->Possess(HeroPawn);
	Audio = World->SpawnActor<AKQAudioManager>(AKQAudioManager::StaticClass(), FTransform::Identity, Params);

	Combat = NewObject<UKQCombat>(this);

	// Décor derrière l'écran titre : le Bureau.
	const FKQMapDef& Hub = FKQDatabase::Get().Maps[0];
	Data = FKQGameData();
	Data.MapIndex = 0;
	Data.Pos = Hub.StartPos;
	RebuildWorld();
	HeroPawn->TeleportToTile(Data.Pos);
	HeroPawn->SetActorHiddenInGame(true);

	bInitialized = true;
	SetState(EKQGameState::Title);
	UE_LOG(LogKernelQuest, Log, TEXT("Kernel Quest initialisé."));
}

void AKQGameMode::SetState(EKQGameState NewState)
{
	State = NewState;
	if (NewState == EKQGameState::Exploration)
	{
		InputBlockedUntil = GetWorld()->GetTimeSeconds() + 0.2f;
		if (bWorldDirty)
		{
			bWorldDirty = false;
			RebuildWorld();
		}
	}
}

// ===========================================================================
// Son
// ===========================================================================
void AKQGameMode::PlaySfx(KQSynth::Sfx Effect, float Delay)
{
	bSfxPlayedThisInput = true;
	if (Audio)
	{
		Audio->PlaySfx(Effect, Delay);
	}
}

void AKQGameMode::UpdateMusic()
{
	if (!Audio)
	{
		return;
	}
	using KQSynth::Music;
	Music Track = Music::Title;
	switch (State)
	{
	case EKQGameState::Title:
	case EKQGameState::ClassSelect:
		Track = Music::Title;
		break;
	case EKQGameState::GameOver:
		Track = Music::GameOver;
		break;
	case EKQGameState::Ending:
		Track = Music::Ending;
		break;
	case EKQGameState::Combat:
		if (Combat && Combat->Phase == EKQCombatPhase::Victory)
		{
			Track = Music::Victory;
		}
		else if (Combat && Combat->Phase == EKQCombatPhase::Defeat)
		{
			Track = Music::GameOver;
		}
		else
		{
			Track = bCurrentFightIsBoss ? Music::Boss : Music::Battle;
		}
		break;
	default:
	{
		// Dialogue juste après une victoire de boss : on laisse finir le jingle.
		if (State == EKQGameState::Dialogue && Audio->GetMusic() == Music::Victory)
		{
			return;
		}
		static const Music ZoneTracks[] = { Music::Hub, Music::Lan, Music::Datacenter, Music::Kernel };
		Track = ZoneTracks[FMath::Clamp(Data.MapIndex, 0, 3)];
		break;
	}
	}
	Audio->PlayMusic(Track);
}

void AKQGameMode::CycleVolume(bool bMusic)
{
	if (!Audio)
	{
		return;
	}
	const float Current = bMusic ? Audio->GetMusicVolume() : Audio->GetSfxVolume();
	// 100 -> 75 -> 50 -> 25 -> 0 -> 100
	int32 Step = FMath::RoundToInt(Current * 4.f) - 1;
	if (Step < 0)
	{
		Step = 4;
	}
	const float NewVolume = static_cast<float>(Step) / 4.f;
	if (bMusic)
	{
		Audio->SetMusicVolume(NewVolume);
	}
	else
	{
		Audio->SetSfxVolume(NewVolume);
	}
}

void AKQGameMode::Notify(const FString& Text)
{
	FKQToast Toast;
	Toast.Text = Text;
	Toast.Time = GetWorld()->GetTimeSeconds();
	Toasts.Add(Toast);
	while (Toasts.Num() > 4)
	{
		Toasts.RemoveAt(0);
	}
}

// ===========================================================================
// Requêtes
// ===========================================================================
const FKQMapDef& AKQGameMode::GetCurrentMap() const
{
	const TArray<FKQMapDef>& Maps = FKQDatabase::Get().Maps;
	return Maps[FMath::Clamp(Data.MapIndex, 0, Maps.Num() - 1)];
}

const FKQClassDef* AKQGameMode::GetHeroClass() const
{
	return FKQDatabase::Get().FindClass(Data.ClassId);
}

FKQStats AKQGameMode::GetHeroStats() const
{
	const FKQDatabase& DB = FKQDatabase::Get();
	const FKQClassDef* Class = GetHeroClass();
	if (!Class)
	{
		return FKQStats(100, 30, 10, 8, 8, 5);
	}
	FKQStats Stats = Class->Base + Class->Growth * (Data.Level - 1);
	if (const FKQItemDef* Weapon = DB.FindItem(Data.Weapon))
	{
		Stats.CPU += Weapon->Value;
	}
	if (const FKQItemDef* Armor = DB.FindItem(Data.Armor))
	{
		Stats.Firewall += Armor->Value;
	}
	return Stats;
}

TArray<FName> AKQGameMode::GetUnlockedSkills() const
{
	TArray<FName> Result;
	if (const FKQClassDef* Class = GetHeroClass())
	{
		for (const FName& Id : Class->Skills)
		{
			const FKQSkillDef* Skill = FKQDatabase::Get().FindSkill(Id);
			if (Skill && Skill->UnlockLevel <= Data.Level)
			{
				Result.Add(Id);
			}
		}
	}
	return Result;
}

TArray<FName> AKQGameMode::GetConsumables() const
{
	TArray<FName> Result;
	for (const FKQInventoryEntry& E : Data.Inventory)
	{
		const FKQItemDef* Item = FKQDatabase::Get().FindItem(E.ItemId);
		if (Item && E.Count > 0 && Item->Type == EKQItemType::Consumable)
		{
			Result.Add(E.ItemId);
		}
	}
	return Result;
}

TArray<FName> AKQGameMode::GetOwnedEquipment() const
{
	TArray<FName> Result;
	for (const FKQInventoryEntry& E : Data.Inventory)
	{
		const FKQItemDef* Item = FKQDatabase::Get().FindItem(E.ItemId);
		if (Item && E.Count > 0 && Item->IsEquipment())
		{
			Result.Add(E.ItemId);
		}
	}
	return Result;
}

TArray<FName> AKQGameMode::GetMenuItems() const
{
	TArray<FName> Result = GetConsumables();
	for (const FKQInventoryEntry& E : Data.Inventory)
	{
		const FKQItemDef* Item = FKQDatabase::Get().FindItem(E.ItemId);
		if (Item && E.Count > 0 && Item->Type == EKQItemType::Key)
		{
			Result.Add(E.ItemId);
		}
	}
	return Result;
}

TArray<FName> AKQGameMode::GetShopList() const
{
	if (!bShopSelling)
	{
		return ShopStock;
	}
	TArray<FName> Result;
	for (const FKQInventoryEntry& E : Data.Inventory)
	{
		const FKQItemDef* Item = FKQDatabase::Get().FindItem(E.ItemId);
		if (Item && E.Count > 0 && Item->Type != EKQItemType::Key)
		{
			Result.Add(E.ItemId);
		}
	}
	return Result;
}

TArray<FString> AKQGameMode::GetTitleOptions() const
{
	TArray<FString> Options;
	if (HasSaveGame())
	{
		Options.Add(TEXT("Continuer"));
	}
	Options.Add(TEXT("Nouvelle partie"));
	Options.Add(TEXT("Quitter"));
	return Options;
}

TArray<FString> AKQGameMode::GetGameOverOptions() const
{
	TArray<FString> Options;
	Options.Add(TEXT("Redémarrer au Bureau (perte de 50 % des octets)"));
	if (HasSaveGame())
	{
		Options.Add(TEXT("Charger la dernière sauvegarde"));
	}
	Options.Add(TEXT("Retour à l'écran titre"));
	return Options;
}

TArray<FString> AKQGameMode::GetSystemOptions() const
{
	const float MusicVol = Audio ? Audio->GetMusicVolume() : 0.f;
	const float SfxVol = Audio ? Audio->GetSfxVolume() : 0.f;
	return {
		TEXT("Charger la dernière sauvegarde"),
		FString::Printf(TEXT("Volume musique : %d %%"), FMath::RoundToInt(MusicVol * 100.f)),
		FString::Printf(TEXT("Volume effets : %d %%"), FMath::RoundToInt(SfxVol * 100.f)),
		TEXT("Retour à l'écran titre"),
		TEXT("Quitter le jeu") };
}

int32 AKQGameMode::XPToNext(int32 Level)
{
	return 10 * Level * Level + 20 * Level;
}

int32 AKQGameMode::GetItemCount(FName ItemId) const
{
	for (const FKQInventoryEntry& E : Data.Inventory)
	{
		if (E.ItemId == ItemId)
		{
			return E.Count;
		}
	}
	return 0;
}

void AKQGameMode::AddItem(FName ItemId, int32 Count)
{
	if (ItemId.IsNone() || Count <= 0)
	{
		return;
	}
	for (FKQInventoryEntry& E : Data.Inventory)
	{
		if (E.ItemId == ItemId)
		{
			E.Count = FMath::Min(99, E.Count + Count);
			return;
		}
	}
	FKQInventoryEntry Entry;
	Entry.ItemId = ItemId;
	Entry.Count = FMath::Min(99, Count);
	Data.Inventory.Add(Entry);
}

bool AKQGameMode::RemoveItem(FName ItemId, int32 Count)
{
	for (int32 i = 0; i < Data.Inventory.Num(); ++i)
	{
		FKQInventoryEntry& E = Data.Inventory[i];
		if (E.ItemId == ItemId)
		{
			if (E.Count < Count)
			{
				return false;
			}
			E.Count -= Count;
			if (E.Count <= 0)
			{
				Data.Inventory.RemoveAt(i);
			}
			return true;
		}
	}
	return false;
}

void AKQGameMode::SetFlag(FName Flag)
{
	if (Flag.IsNone())
	{
		return;
	}
	Data.Flags.AddUnique(Flag);
	RefreshFlagQuests();
}

EKQQuestState AKQGameMode::GetQuestState(FName QuestId) const
{
	const FKQQuestProgress* P = FindQuestProgress(QuestId);
	return P ? P->State : EKQQuestState::NotStarted;
}

const FKQQuestProgress* AKQGameMode::FindQuestProgress(FName QuestId) const
{
	return Data.Quests.FindByPredicate([QuestId](const FKQQuestProgress& P) { return P.QuestId == QuestId; });
}

FKQQuestProgress& AKQGameMode::GetOrAddQuest(FName QuestId)
{
	if (FKQQuestProgress* P = Data.Quests.FindByPredicate([QuestId](const FKQQuestProgress& Q) { return Q.QuestId == QuestId; }))
	{
		return *P;
	}
	FKQQuestProgress New;
	New.QuestId = QuestId;
	return Data.Quests.Add_GetRef(New);
}

FString AKQGameMode::GetMainObjective() const
{
	const FKQDatabase& DB = FKQDatabase::Get();
	for (const FName& Id : DB.QuestOrder)
	{
		const FKQQuestDef* Def = DB.FindQuest(Id);
		if (!Def || !Def->bMain)
		{
			continue;
		}
		switch (GetQuestState(Id))
		{
		case EKQQuestState::NotStarted:
			return TEXT("Parler à Ada, l'administratrice système, au Bureau.");
		case EKQQuestState::Active:
			return Def->Desc;
		case EKQQuestState::ReadyToTurnIn:
			return FString::Printf(TEXT("%s : retourner voir Ada au Bureau."), *Def->Title);
		default:
			break;
		}
	}
	return TEXT("Le système est sécurisé.");
}

TArray<FName> AKQGameMode::GetTrackedQuests() const
{
	const FKQDatabase& DB = FKQDatabase::Get();
	TArray<FName> Result;
	// Quêtes principales d'abord, puis secondaires.
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		for (const FName& Id : DB.QuestOrder)
		{
			const FKQQuestDef* Def = DB.FindQuest(Id);
			const EKQQuestState QS = GetQuestState(Id);
			if (Def && Def->bMain == (Pass == 0) && (QS == EKQQuestState::Active || QS == EKQQuestState::ReadyToTurnIn))
			{
				Result.Add(Id);
			}
		}
	}
	return Result;
}

FString AKQGameMode::GetQuestGiverName(FName QuestId) const
{
	for (const FKQMapDef& Map : FKQDatabase::Get().Maps)
	{
		for (const FKQNpcDef& Npc : Map.Npcs)
		{
			if (Npc.Quests.Contains(QuestId))
			{
				return Npc.Name;
			}
		}
	}
	return FString();
}

FString AKQGameMode::GetNpcQuestMarker(const FKQNpcDef& Npc) const
{
	// Même logique que InteractNpc : la première quête non terminée du PNJ décide.
	for (const FName& QuestId : Npc.Quests)
	{
		const FKQQuestDef* Def = FKQDatabase::Get().FindQuest(QuestId);
		if (!Def)
		{
			continue;
		}
		switch (GetQuestState(QuestId))
		{
		case EKQQuestState::Completed:
			continue;
		case EKQQuestState::ReadyToTurnIn:
			return TEXT("?");
		case EKQQuestState::Active:
			return FString();
		case EKQQuestState::NotStarted:
			return (Def->Prereq.IsNone() || GetQuestState(Def->Prereq) == EKQQuestState::Completed) ? FString(TEXT("!")) : FString();
		}
	}
	return FString();
}

TCHAR AKQGameMode::GetTile(int32 X, int32 Y) const
{
	const FKQMapDef& Map = GetCurrentMap();
	const TCHAR C = Map.At(X, Y);
	if (C == 'C' && HasFlag(GetChestFlag(Data.MapIndex, X, Y)))
	{
		return '.';
	}
	if (C == 'B' && HasFlag(Map.BossFlag))
	{
		return '.';
	}
	return C;
}

FName AKQGameMode::GetChestFlag(int32 MapIndex, int32 X, int32 Y) const
{
	return FName(*FString::Printf(TEXT("CHEST_%d_%d_%d"), MapIndex, X, Y));
}

bool AKQGameMode::HasSaveGame() const
{
	// Le HUD interroge cette valeur à chaque image : on évite d'accéder au disque trop souvent.
	const UWorld* World = GetWorld();
	const float Now = World ? World->GetRealTimeSeconds() : 0.f;
	if (Now - SaveCheckTime > 1.f || Now < SaveCheckTime)
	{
		bSaveExistsCache = UGameplayStatics::DoesSaveGameExist(UKQSaveGame::SlotName(), 0);
		SaveCheckTime = Now;
	}
	return bSaveExistsCache;
}

// ===========================================================================
// Partie
// ===========================================================================
void AKQGameMode::StartNewGame(FName ClassId)
{
	const FKQDatabase& DB = FKQDatabase::Get();
	const FKQClassDef* Class = DB.FindClass(ClassId);
	if (!Class)
	{
		return;
	}

	Data = FKQGameData();
	Data.ClassId = ClassId;
	Data.HeroName = TEXT("Root");
	Data.Level = 1;
	Data.Gold = 50;
	Data.Weapon = Class->StartWeapon;
	Data.Armor = Class->StartArmor;
	AddItem(FName(TEXT("I_CAFE")), 3);
	AddItem(FName(TEXT("I_ENERGY")), 1);
	RestoreHero();

	HeroPawn->SetBodyColor(Class->Color);
	HeroPawn->SetActorHiddenInGame(false);
	ChangeMap(0, DB.Maps[0].StartPos);
	Facing = FIntPoint(0, -1);
	HeroPawn->SetFacing(Facing);

	StartDialogue({
		TEXT("Système : Démarrage du noyau... OK. Montage des systèmes de fichiers... OK."),
		FString::Printf(TEXT("Système : Bienvenue, Root. Profil chargé : %s."), *Class->Name),
		TEXT("Système : Tu es le dernier processus de sécurité encore actif chez NeoCorp. Le réseau est infesté."),
		TEXT("Système : ZQSD / WASD / flèches : se déplacer. Entrée / Espace / E : interagir. Tab / Échap : menu."),
		TEXT("Système : Les terminaux verts sauvegardent la partie et restaurent tes PV et ta RAM."),
		TEXT("Système : Commence par parler à Ada, l'administratrice système, en haut à gauche de l'open space.") });
}

void AKQGameMode::ChangeMap(int32 MapIndex, FIntPoint Pos)
{
	const TArray<FKQMapDef>& Maps = FKQDatabase::Get().Maps;
	Data.MapIndex = FMath::Clamp(MapIndex, 0, Maps.Num() - 1);
	Data.Pos = Pos;
	StepsSinceBattle = 0;
	RebuildWorld();
	HeroPawn->TeleportToTile(Pos);
	FadeAlpha = 1.f;
	Notify(GetCurrentMap().Name);
}

void AKQGameMode::RebuildWorld()
{
	if (WorldBuilder)
	{
		WorldBuilder->Build(this);
	}
}

void AKQGameMode::RestoreHero()
{
	const FKQStats Stats = GetHeroStats();
	Data.HP = Stats.MaxHP;
	Data.RAM = Stats.MaxRAM;
}

void AKQGameMode::GrantXP(int32 Amount, TArray<FString>& OutLines)
{
	if (Amount <= 0 || Data.Level >= MaxLevel())
	{
		return;
	}
	Data.XP += Amount;
	const FKQClassDef* Class = GetHeroClass();
	while (Data.Level < MaxLevel() && Data.XP >= XPToNext(Data.Level))
	{
		Data.XP -= XPToNext(Data.Level);
		++Data.Level;
		RestoreHero();
		OutLines.Add(FString::Printf(TEXT("MISE À JOUR ! Niveau %d atteint. PV et RAM restaurés."), Data.Level));
		PlaySfx(KQSynth::Sfx::LevelUp, 0.9f);
		if (Class)
		{
			for (const FName& Id : Class->Skills)
			{
				const FKQSkillDef* Skill = FKQDatabase::Get().FindSkill(Id);
				if (Skill && Skill->UnlockLevel == Data.Level)
				{
					OutLines.Add(FString::Printf(TEXT("Nouvelle compétence installée : %s"), *Skill->Name));
				}
			}
		}
	}
	if (Data.Level >= MaxLevel())
	{
		Data.XP = 0;
	}
}

void AKQGameMode::SaveGame()
{
	UKQSaveGame* Save = Cast<UKQSaveGame>(UGameplayStatics::CreateSaveGameObject(UKQSaveGame::StaticClass()));
	if (!Save)
	{
		return;
	}
	Save->Data = Data;
	if (UGameplayStatics::SaveGameToSlot(Save, UKQSaveGame::SlotName(), 0))
	{
		bSaveExistsCache = true;
		SaveCheckTime = GetWorld()->GetRealTimeSeconds();
		Notify(TEXT("Partie sauvegardée."));
		PlaySfx(KQSynth::Sfx::Save);
	}
	else
	{
		Notify(TEXT("Erreur d'écriture : sauvegarde impossible."));
		PlaySfx(KQSynth::Sfx::Error);
	}
}

bool AKQGameMode::LoadGame()
{
	if (!HasSaveGame())
	{
		return false;
	}
	const UKQSaveGame* Save = Cast<UKQSaveGame>(UGameplayStatics::LoadGameFromSlot(UKQSaveGame::SlotName(), 0));
	if (!Save || !FKQDatabase::Get().FindClass(Save->Data.ClassId))
	{
		Notify(TEXT("Sauvegarde corrompue."));
		return false;
	}
	Data = Save->Data;
	if (const FKQClassDef* Class = GetHeroClass())
	{
		HeroPawn->SetBodyColor(Class->Color);
	}
	HeroPawn->SetActorHiddenInGame(false);
	ChangeMap(Data.MapIndex, Data.Pos);
	SetState(EKQGameState::Exploration);
	Notify(TEXT("Sauvegarde chargée."));
	return true;
}

void AKQGameMode::QuitGame()
{
	UKismetSystemLibrary::QuitGame(this, GetWorld()->GetFirstPlayerController(), EQuitPreference::Quit, false);
}

// ===========================================================================
// Entrées
// ===========================================================================
void AKQGameMode::HandleInput(EKQInput Input)
{
	if (!bInitialized)
	{
		return;
	}

	const EKQGameState StateBefore = State;
	bSfxPlayedThisInput = false;

	switch (State)
	{
	case EKQGameState::Title:        HandleTitleInput(Input); break;
	case EKQGameState::ClassSelect:  HandleClassSelectInput(Input); break;
	case EKQGameState::Exploration:  HandleExplorationInput(Input); break;
	case EKQGameState::Dialogue:
		if (Input == EKQInput::Confirm || Input == EKQInput::Cancel)
		{
			AdvanceDialogue();
		}
		break;
	case EKQGameState::Combat:
		if (Combat)
		{
			Combat->HandleInput(Input);
		}
		break;
	case EKQGameState::Menu:         HandleMenuInput(Input); break;
	case EKQGameState::Shop:         HandleShopInput(Input); break;
	case EKQGameState::GameOver:     HandleGameOverInput(Input); break;
	case EKQGameState::Ending:       HandleEndingInput(Input); break;
	}

	// Son d'interface générique si l'action n'a pas joué de bruitage précis.
	if (bSfxPlayedThisInput)
	{
		return;
	}
	const bool bDirection = Input == EKQInput::Up || Input == EKQInput::Down || Input == EKQInput::Left || Input == EKQInput::Right;
	if (StateBefore == EKQGameState::Exploration)
	{
		if (State == EKQGameState::Menu)
		{
			PlaySfx(KQSynth::Sfx::Confirm);
		}
		else if (State == EKQGameState::Dialogue)
		{
			PlaySfx(KQSynth::Sfx::Talk);
		}
		return;
	}
	if (StateBefore == EKQGameState::Dialogue)
	{
		if (Input == EKQInput::Confirm || Input == EKQInput::Cancel)
		{
			PlaySfx(KQSynth::Sfx::Talk);
		}
		return;
	}
	if (bDirection)
	{
		PlaySfx(KQSynth::Sfx::Cursor);
	}
	else if (Input == EKQInput::Confirm)
	{
		PlaySfx(KQSynth::Sfx::Confirm);
	}
	else if (Input == EKQInput::Cancel || Input == EKQInput::Menu)
	{
		PlaySfx(KQSynth::Sfx::Cancel);
	}
}

void AKQGameMode::HandleTitleInput(EKQInput Input)
{
	const TArray<FString> Options = GetTitleOptions();
	if (Input == EKQInput::Up)
	{
		TitleCursor = WrapIndex(TitleCursor - 1, Options.Num());
	}
	else if (Input == EKQInput::Down)
	{
		TitleCursor = WrapIndex(TitleCursor + 1, Options.Num());
	}
	else if (Input == EKQInput::Confirm && Options.IsValidIndex(TitleCursor))
	{
		const FString& Choice = Options[TitleCursor];
		if (Choice == TEXT("Continuer"))
		{
			LoadGame();
		}
		else if (Choice == TEXT("Nouvelle partie"))
		{
			ClassCursor = 0;
			SetState(EKQGameState::ClassSelect);
		}
		else
		{
			QuitGame();
		}
	}
}

void AKQGameMode::HandleClassSelectInput(EKQInput Input)
{
	const TArray<FName>& Classes = FKQDatabase::Get().ClassOrder;
	if (Input == EKQInput::Left || Input == EKQInput::Up)
	{
		ClassCursor = WrapIndex(ClassCursor - 1, Classes.Num());
	}
	else if (Input == EKQInput::Right || Input == EKQInput::Down)
	{
		ClassCursor = WrapIndex(ClassCursor + 1, Classes.Num());
	}
	else if (Input == EKQInput::Cancel)
	{
		SetState(EKQGameState::Title);
	}
	else if (Input == EKQInput::Confirm && Classes.IsValidIndex(ClassCursor))
	{
		StartNewGame(Classes[ClassCursor]);
	}
}

void AKQGameMode::HandleExplorationInput(EKQInput Input)
{
	if (Input == EKQInput::Confirm)
	{
		if (HeroPawn && !HeroPawn->IsMoving())
		{
			Interact(Data.Pos + Facing);
		}
	}
	else if (Input == EKQInput::Menu || Input == EKQInput::Cancel)
	{
		MenuTab = EKQMenuTab::Status;
		MenuCursor = 0;
		SetState(EKQGameState::Menu);
	}
}

void AKQGameMode::HandleGameOverInput(EKQInput Input)
{
	const TArray<FString> Options = GetGameOverOptions();
	if (Input == EKQInput::Up)
	{
		GameOverCursor = WrapIndex(GameOverCursor - 1, Options.Num());
	}
	else if (Input == EKQInput::Down)
	{
		GameOverCursor = WrapIndex(GameOverCursor + 1, Options.Num());
	}
	else if (Input == EKQInput::Confirm && Options.IsValidIndex(GameOverCursor))
	{
		const FString& Choice = Options[GameOverCursor];
		if (Choice.StartsWith(TEXT("Redémarrer")))
		{
			Data.Gold /= 2;
			RestoreHero();
			ChangeMap(0, FKQDatabase::Get().Maps[0].StartPos);
			SetState(EKQGameState::Exploration);
			Notify(TEXT("Redémarrage d'urgence effectué. La moitié de vos octets a été perdue."));
		}
		else if (Choice.StartsWith(TEXT("Charger")))
		{
			LoadGame();
		}
		else
		{
			HeroPawn->SetActorHiddenInGame(true);
			TitleCursor = 0;
			SetState(EKQGameState::Title);
		}
	}
}

void AKQGameMode::HandleEndingInput(EKQInput Input)
{
	if (Input == EKQInput::Confirm)
	{
		HeroPawn->SetActorHiddenInGame(true);
		TitleCursor = 0;
		SetState(EKQGameState::Title);
	}
}

// ===========================================================================
// Exploration
// ===========================================================================
void AKQGameMode::TryMove(FIntPoint Dir, bool bFreshPress)
{
	if (State != EKQGameState::Exploration || !HeroPawn || HeroPawn->IsMoving())
	{
		return;
	}
	if (GetWorld()->GetTimeSeconds() < InputBlockedUntil)
	{
		return;
	}

	Facing = Dir;
	HeroPawn->SetFacing(Dir);

	const FIntPoint Target = Data.Pos + Dir;
	const TCHAR C = GetTile(Target.X, Target.Y);

	if (IsWarpTile(C))
	{
		const FKQWarpDef* Warp = GetCurrentMap().FindWarp(C);
		if (!Warp)
		{
			return;
		}
		if (!Warp->RequiredItem.IsNone() && GetItemCount(Warp->RequiredItem) <= 0)
		{
			if (bFreshPress)
			{
				PlaySfx(KQSynth::Sfx::Error);
				StartDialogue({ Warp->LockedMessage });
			}
			return;
		}
		PlaySfx(KQSynth::Sfx::Warp);
		ChangeMap(Warp->TargetMap, Warp->TargetPos);
		InputBlockedUntil = GetWorld()->GetTimeSeconds() + 0.25f;
		return;
	}

	const bool bInteractive = (C >= '1' && C <= '9') || C == 'C' || C == 'S' || C == 'B';
	if (bInteractive)
	{
		if (bFreshPress)
		{
			Interact(Target);
		}
		return;
	}

	if (!IsWalkableTile(C))
	{
		return;
	}

	Data.Pos = Target;
	HeroPawn->MoveToTile(Target);
}

void AKQGameMode::OnStepFinished()
{
	if (State != EKQGameState::Exploration)
	{
		return;
	}
	if (GetTile(Data.Pos.X, Data.Pos.Y) == ',')
	{
		++StepsSinceBattle;
		TryRandomEncounter();
	}
}

void AKQGameMode::TryRandomEncounter()
{
	const FKQMapDef& Map = GetCurrentMap();
	if (Map.EncounterRate <= 0 || Map.EnemyPool.Num() == 0 || StepsSinceBattle < 4)
	{
		return;
	}
	if (FMath::RandRange(0, 99) >= Map.EncounterRate)
	{
		return;
	}

	const int32 Roll = FMath::RandRange(0, 99);
	const int32 Size = FMath::Clamp(Roll < 40 ? 1 : (Roll < 80 ? 2 : 3), 1, FMath::Max(1, Map.MaxGroup));
	TArray<FName> Group;
	for (int32 i = 0; i < Size; ++i)
	{
		Group.Add(Map.EnemyPool[FMath::RandRange(0, Map.EnemyPool.Num() - 1)]);
	}
	StartCombat(Group, false);
}

void AKQGameMode::Interact(FIntPoint Tile)
{
	const TCHAR C = GetTile(Tile.X, Tile.Y);
	if (C >= '1' && C <= '9')
	{
		InteractNpc(C - '1');
	}
	else if (C == 'C')
	{
		OpenChest(Tile);
	}
	else if (C == 'S')
	{
		RestoreHero();
		SaveGame();
		StartDialogue({ TEXT("Terminal : Point de restauration créé. Partie sauvegardée, PV et RAM restaurés.") });
	}
	else if (C == 'B')
	{
		TriggerBoss();
	}
}

void AKQGameMode::InteractNpc(int32 NpcIndex)
{
	const FKQMapDef& Map = GetCurrentMap();
	if (!Map.Npcs.IsValidIndex(NpcIndex))
	{
		return;
	}
	const FKQNpcDef& Npc = Map.Npcs[NpcIndex];
	const FKQDatabase& DB = FKQDatabase::Get();

	switch (Npc.Role)
	{
	case EKQNpcRole::Lore:
		StartDialogue(Npc.Lines);
		break;

	case EKQNpcRole::Healer:
	{
		RestoreHero();
		PlaySfx(KQSynth::Sfx::Heal);
		TArray<FString> Lines = Npc.Lines;
		Lines.Add(TEXT("Système : PV et RAM entièrement restaurés."));
		StartDialogue(Lines);
		break;
	}

	case EKQNpcRole::Shop:
		ShopStock = Npc.ShopItems;
		ShopName = Npc.Name;
		ShopCursor = 0;
		bShopSelling = false;
		StartDialogue(Npc.Lines, EKQDialogueAction::OpenShop);
		break;

	case EKQNpcRole::QuestGiver:
	{
		TArray<FString> Lines;
		bool bHandled = false;
		for (const FName& QuestId : Npc.Quests)
		{
			const FKQQuestDef* Def = DB.FindQuest(QuestId);
			if (!Def)
			{
				continue;
			}
			const EKQQuestState QS = GetQuestState(QuestId);
			if (QS == EKQQuestState::Completed)
			{
				continue;
			}
			if (QS == EKQQuestState::ReadyToTurnIn)
			{
				CompleteQuest(QuestId, Lines);
				bHandled = true;
				continue; // enchaîne éventuellement sur la quête suivante
			}
			if (QS == EKQQuestState::Active)
			{
				if (!bHandled)
				{
					FString Line = Def->ProgressLine;
					if (!Def->TargetEnemy.IsNone())
					{
						const FKQQuestProgress* P = FindQuestProgress(QuestId);
						Line += FString::Printf(TEXT(" (%d/%d)"), P ? P->Progress : 0, Def->Count);
					}
					Lines.Add(Line);
					bHandled = true;
				}
				break;
			}
			// Pas encore commencée
			if (Def->Prereq.IsNone() || GetQuestState(Def->Prereq) == EKQQuestState::Completed)
			{
				AcceptQuest(QuestId, Lines);
				bHandled = true;
			}
			break;
		}
		if (!bHandled)
		{
			PlaySfx(KQSynth::Sfx::Talk);
		}
		StartDialogue(bHandled ? Lines : Npc.Lines);
		break;
	}
	}
}

void AKQGameMode::OpenChest(FIntPoint Tile)
{
	const FKQMapDef& Map = GetCurrentMap();
	const int32 Index = Map.ChestIndexAt(Tile.X, Tile.Y);
	const FName Flag = GetChestFlag(Data.MapIndex, Tile.X, Tile.Y);
	if (HasFlag(Flag))
	{
		return;
	}

	TArray<FString> Lines;
	PlaySfx(KQSynth::Sfx::Chest);
	Lines.Add(TEXT("Vous ouvrez une archive compressée... Extraction en cours."));
	if (Map.Chests.IsValidIndex(Index))
	{
		const FKQChestDef& Chest = Map.Chests[Index];
		if (const FKQItemDef* Item = FKQDatabase::Get().FindItem(Chest.ItemId))
		{
			AddItem(Chest.ItemId, Chest.Count);
			Lines.Add(FString::Printf(TEXT("Obtenu : %s x%d"), *Item->Name, Chest.Count));
		}
		if (Chest.Gold > 0)
		{
			Data.Gold += Chest.Gold;
			Lines.Add(FString::Printf(TEXT("Obtenu : %d octets"), Chest.Gold));
		}
	}
	else
	{
		Lines.Add(TEXT("L'archive était vide... (fichier.zip, 0 octet)"));
	}
	SetFlag(Flag);
	RebuildWorld();
	StartDialogue(Lines);
}

void AKQGameMode::TriggerBoss()
{
	const FKQMapDef& Map = GetCurrentMap();
	if (Map.BossId.IsNone() || HasFlag(Map.BossFlag))
	{
		return;
	}
	StartDialogue(Map.BossIntro, EKQDialogueAction::StartBoss);
}

void AKQGameMode::StartCombat(const TArray<FName>& EnemyIds, bool bBoss)
{
	if (!Combat || EnemyIds.Num() == 0)
	{
		return;
	}
	bCurrentFightIsBoss = bBoss;
	StepsSinceBattle = 0;
	PlaySfx(KQSynth::Sfx::Encounter);
	Combat->Begin(this, EnemyIds, bBoss);
	FadeAlpha = 0.7f;
	SetState(EKQGameState::Combat);
}

// ===========================================================================
// Dialogue
// ===========================================================================
void AKQGameMode::StartDialogue(const TArray<FString>& Lines, EKQDialogueAction Action)
{
	DialogueLines = Lines;
	DialogueIndex = 0;
	DialogueAction = Action;
	if (DialogueLines.Num() == 0)
	{
		DialogueLines.Add(TEXT("..."));
	}
	SetState(EKQGameState::Dialogue);
}

void AKQGameMode::AdvanceDialogue()
{
	++DialogueIndex;
	if (DialogueIndex < DialogueLines.Num())
	{
		return;
	}

	switch (DialogueAction)
	{
	case EKQDialogueAction::OpenShop:
		SetState(EKQGameState::Shop);
		break;
	case EKQDialogueAction::StartBoss:
		StartCombat({ GetCurrentMap().BossId }, true);
		break;
	case EKQDialogueAction::GameEnding:
		SetState(EKQGameState::Ending);
		break;
	default:
		SetState(EKQGameState::Exploration);
		break;
	}
}

// ===========================================================================
// Quêtes
// ===========================================================================
void AKQGameMode::AcceptQuest(FName QuestId, TArray<FString>& OutLines)
{
	const FKQQuestDef* Def = FKQDatabase::Get().FindQuest(QuestId);
	if (!Def)
	{
		return;
	}
	OutLines.Append(Def->IntroLines);
	FKQQuestProgress& P = GetOrAddQuest(QuestId);
	P.State = EKQQuestState::Active;
	P.Progress = 0;
	bWorldDirty = true;
	OutLines.Add(FString::Printf(TEXT("Nouvelle quête : %s"), *Def->Title));
	PlaySfx(KQSynth::Sfx::Item);
	if (!Def->TargetFlag.IsNone() && HasFlag(Def->TargetFlag))
	{
		P.State = EKQQuestState::ReadyToTurnIn;
	}
	Notify(FString::Printf(TEXT("Nouvelle quête : %s"), *Def->Title));
}

void AKQGameMode::CompleteQuest(FName QuestId, TArray<FString>& OutLines)
{
	const FKQDatabase& DB = FKQDatabase::Get();
	const FKQQuestDef* Def = DB.FindQuest(QuestId);
	if (!Def)
	{
		return;
	}
	OutLines.Append(Def->CompleteLines);
	GetOrAddQuest(QuestId).State = EKQQuestState::Completed;
	bWorldDirty = true;
	OutLines.Add(FString::Printf(TEXT("Quête terminée : %s"), *Def->Title));
	PlaySfx(KQSynth::Sfx::QuestDone);

	TArray<FString> Rewards;
	if (Def->RewardGold > 0)
	{
		Data.Gold += Def->RewardGold;
		Rewards.Add(FString::Printf(TEXT("%d octets"), Def->RewardGold));
	}
	if (Def->RewardXP > 0)
	{
		Rewards.Add(FString::Printf(TEXT("%d XP"), Def->RewardXP));
	}
	if (const FKQItemDef* Item = DB.FindItem(Def->RewardItem))
	{
		AddItem(Def->RewardItem, Def->RewardItemCount);
		Rewards.Add(FString::Printf(TEXT("%s x%d"), *Item->Name, Def->RewardItemCount));
	}
	if (Rewards.Num() > 0)
	{
		OutLines.Add(TEXT("Récompense : ") + FString::Join(Rewards, TEXT(", ")));
	}
	GrantXP(Def->RewardXP, OutLines);
}

void AKQGameMode::RefreshFlagQuests()
{
	const FKQDatabase& DB = FKQDatabase::Get();
	for (FKQQuestProgress& P : Data.Quests)
	{
		if (P.State != EKQQuestState::Active)
		{
			continue;
		}
		const FKQQuestDef* Def = DB.FindQuest(P.QuestId);
		if (Def && !Def->TargetFlag.IsNone() && HasFlag(Def->TargetFlag))
		{
			P.State = EKQQuestState::ReadyToTurnIn;
			bWorldDirty = true;
			Notify(FString::Printf(TEXT("Objectif accompli : %s"), *Def->Title));
			PlaySfx(KQSynth::Sfx::Item, 0.3f);
		}
	}
}

// ===========================================================================
// Combat
// ===========================================================================
void AKQGameMode::ApplyVictory(const TArray<FName>& Killed, int32 XP, int32 Gold, const TArray<FName>& Drops, TArray<FString>& OutLines)
{
	const FKQDatabase& DB = FKQDatabase::Get();
	++Data.Battles;
	Data.Kills += Killed.Num();
	Data.Gold += Gold;
	if (XP > 0 || Gold > 0)
	{
		OutLines.Add(FString::Printf(TEXT("+%d XP    +%d octets"), XP, Gold));
	}

	for (const FName& Drop : Drops)
	{
		if (const FKQItemDef* Item = DB.FindItem(Drop))
		{
			AddItem(Drop, 1);
			PlaySfx(KQSynth::Sfx::Coin, 0.7f);
			OutLines.Add(FString::Printf(TEXT("Butin récupéré : %s"), *Item->Name));
		}
	}

	// Progression des quêtes d'élimination
	TArray<FName> Changed;
	for (const FName& Id : Killed)
	{
		for (FKQQuestProgress& P : Data.Quests)
		{
			if (P.State != EKQQuestState::Active)
			{
				continue;
			}
			const FKQQuestDef* Def = DB.FindQuest(P.QuestId);
			if (Def && Def->TargetEnemy == Id)
			{
				P.Progress = FMath::Min(P.Progress + 1, Def->Count);
				if (P.Progress >= Def->Count)
				{
					P.State = EKQQuestState::ReadyToTurnIn;
					bWorldDirty = true;
				}
				Changed.AddUnique(P.QuestId);
			}
		}
	}
	for (const FName& QuestId : Changed)
	{
		const FKQQuestDef* Def = DB.FindQuest(QuestId);
		const FKQQuestProgress* P = FindQuestProgress(QuestId);
		if (!Def || !P)
		{
			continue;
		}
		if (P->State == EKQQuestState::ReadyToTurnIn)
		{
			OutLines.Add(FString::Printf(TEXT("Quête \"%s\" : objectif atteint !"), *Def->Title));
		}
		else
		{
			OutLines.Add(FString::Printf(TEXT("Quête \"%s\" : %d/%d"), *Def->Title, P->Progress, Def->Count));
		}
	}

	GrantXP(XP, OutLines);
}

void AKQGameMode::OnCombatFinished(EKQCombatPhase Result)
{
	StepsSinceBattle = 0;

	if (Result == EKQCombatPhase::Defeat)
	{
		GameOverCursor = 0;
		SetState(EKQGameState::GameOver);
		return;
	}

	if (Result == EKQCombatPhase::Victory && bCurrentFightIsBoss)
	{
		bCurrentFightIsBoss = false;
		const FKQMapDef& Map = GetCurrentMap();
		SetFlag(Map.BossFlag);
		RebuildWorld();

		if (Map.BossFlag == FKQDatabase::FlagBossFinal())
		{
			GetOrAddQuest(FName(TEXT("Q_MAIN3"))).State = EKQQuestState::Completed;
			StartDialogue({
				TEXT("Le Zéro-Day : Impossible... Un correctif... pour moi ?"),
				TEXT("Le Zéro-Day : Je n'étais... qu'une faille... que personne n'avait vue..."),
				TEXT("Système : Vulnérabilité corrigée. Bulletin de sécurité publié dans le monde entier."),
				TEXT("Système : Redémarrage du noyau en cours... Tous les services sont opérationnels.") },
				EKQDialogueAction::GameEnding);
			return;
		}
		StartDialogue({ TEXT("Système : Menace majeure éliminée. Retourne au Bureau faire ton rapport à Ada.") });
		return;
	}

	SetState(EKQGameState::Exploration);
}

// ===========================================================================
// Menu principal
// ===========================================================================
void AKQGameMode::HandleMenuInput(EKQInput Input)
{
	const int32 TabCount = static_cast<int32>(EKQMenuTab::Count);
	int32 ListSize = 0;
	switch (MenuTab)
	{
	case EKQMenuTab::Items:     ListSize = GetMenuItems().Num(); break;
	case EKQMenuTab::Equipment: ListSize = GetOwnedEquipment().Num(); break;
	case EKQMenuTab::Skills:    ListSize = GetHeroClass() ? GetHeroClass()->Skills.Num() : 0; break;
	case EKQMenuTab::System:    ListSize = GetSystemOptions().Num(); break;
	default: break;
	}

	switch (Input)
	{
	case EKQInput::Left:
		MenuTab = static_cast<EKQMenuTab>(WrapIndex(static_cast<int32>(MenuTab) - 1, TabCount));
		MenuCursor = 0;
		break;
	case EKQInput::Right:
		MenuTab = static_cast<EKQMenuTab>(WrapIndex(static_cast<int32>(MenuTab) + 1, TabCount));
		MenuCursor = 0;
		break;
	case EKQInput::Up:
		MenuCursor = WrapIndex(MenuCursor - 1, ListSize);
		break;
	case EKQInput::Down:
		MenuCursor = WrapIndex(MenuCursor + 1, ListSize);
		break;
	case EKQInput::Cancel:
	case EKQInput::Menu:
		SetState(EKQGameState::Exploration);
		break;
	case EKQInput::Confirm:
		if (MenuTab == EKQMenuTab::Items)
		{
			const TArray<FName> Items = GetMenuItems();
			if (Items.IsValidIndex(MenuCursor))
			{
				UseItemFromMenu(Items[MenuCursor]);
			}
			MenuCursor = FMath::Clamp(MenuCursor, 0, FMath::Max(0, GetMenuItems().Num() - 1));
		}
		else if (MenuTab == EKQMenuTab::Equipment)
		{
			const TArray<FName> Items = GetOwnedEquipment();
			if (Items.IsValidIndex(MenuCursor))
			{
				EquipItem(Items[MenuCursor]);
			}
			MenuCursor = FMath::Clamp(MenuCursor, 0, FMath::Max(0, GetOwnedEquipment().Num() - 1));
		}
		else if (MenuTab == EKQMenuTab::System)
		{
			if (MenuCursor == 0)
			{
				if (!LoadGame())
				{
					PlaySfx(KQSynth::Sfx::Error);
					Notify(TEXT("Aucune sauvegarde trouvée."));
				}
			}
			else if (MenuCursor == 1 || MenuCursor == 2)
			{
				CycleVolume(MenuCursor == 1);
				PlaySfx(KQSynth::Sfx::Cursor);
			}
			else if (MenuCursor == 3)
			{
				HeroPawn->SetActorHiddenInGame(true);
				TitleCursor = 0;
				SetState(EKQGameState::Title);
			}
			else
			{
				QuitGame();
			}
		}
		break;
	}
}

void AKQGameMode::UseItemFromMenu(FName ItemId)
{
	const FKQItemDef* Item = FKQDatabase::Get().FindItem(ItemId);
	if (!Item)
	{
		return;
	}
	const FKQStats Stats = GetHeroStats();

	switch (Item->Effect)
	{
	case EKQItemEffect::HealHP:
		if (Data.HP >= Stats.MaxHP)
		{
			PlaySfx(KQSynth::Sfx::Error);
			Notify(TEXT("Vos PV sont déjà au maximum."));
			return;
		}
		Data.HP = FMath::Min(Stats.MaxHP, Data.HP + Item->Value);
		break;
	case EKQItemEffect::HealRAM:
		if (Data.RAM >= Stats.MaxRAM)
		{
			PlaySfx(KQSynth::Sfx::Error);
			Notify(TEXT("Votre RAM est déjà au maximum."));
			return;
		}
		Data.RAM = FMath::Min(Stats.MaxRAM, Data.RAM + Item->Value);
		break;
	case EKQItemEffect::FullRestore:
		if (Data.HP >= Stats.MaxHP && Data.RAM >= Stats.MaxRAM)
		{
			PlaySfx(KQSynth::Sfx::Error);
			Notify(TEXT("Vos ressources sont déjà au maximum."));
			return;
		}
		RestoreHero();
		break;
	case EKQItemEffect::Cure:
	case EKQItemEffect::DamageAll:
		PlaySfx(KQSynth::Sfx::Error);
			Notify(TEXT("Cet objet ne s'utilise qu'en combat."));
		return;
	default:
		Notify(Item->Desc);
		return;
	}
	RemoveItem(ItemId, 1);
	PlaySfx(KQSynth::Sfx::Heal);
	Notify(FString::Printf(TEXT("%s utilisé."), *Item->Name));
}

void AKQGameMode::EquipItem(FName ItemId)
{
	const FKQItemDef* Item = FKQDatabase::Get().FindItem(ItemId);
	if (!Item || !Item->IsEquipment() || !RemoveItem(ItemId, 1))
	{
		return;
	}
	FName& Slot = Item->Type == EKQItemType::Weapon ? Data.Weapon : Data.Armor;
	if (!Slot.IsNone())
	{
		AddItem(Slot, 1);
	}
	Slot = ItemId;

	const FKQStats Stats = GetHeroStats();
	Data.HP = FMath::Min(Data.HP, Stats.MaxHP);
	Data.RAM = FMath::Min(Data.RAM, Stats.MaxRAM);
	PlaySfx(KQSynth::Sfx::Buff);
	Notify(FString::Printf(TEXT("Équipé : %s"), *Item->Name));
}

// ===========================================================================
// Boutique
// ===========================================================================
void AKQGameMode::HandleShopInput(EKQInput Input)
{
	const TArray<FName> List = GetShopList();
	switch (Input)
	{
	case EKQInput::Left:
	case EKQInput::Right:
		bShopSelling = !bShopSelling;
		ShopCursor = 0;
		break;
	case EKQInput::Up:
		ShopCursor = WrapIndex(ShopCursor - 1, List.Num());
		break;
	case EKQInput::Down:
		ShopCursor = WrapIndex(ShopCursor + 1, List.Num());
		break;
	case EKQInput::Confirm:
		if (List.IsValidIndex(ShopCursor))
		{
			if (bShopSelling)
			{
				SellItem(List[ShopCursor]);
			}
			else
			{
				BuyItem(List[ShopCursor]);
			}
		}
		ShopCursor = FMath::Clamp(ShopCursor, 0, FMath::Max(0, GetShopList().Num() - 1));
		break;
	case EKQInput::Cancel:
	case EKQInput::Menu:
		SetState(EKQGameState::Exploration);
		break;
	}
}

void AKQGameMode::BuyItem(FName ItemId)
{
	const FKQItemDef* Item = FKQDatabase::Get().FindItem(ItemId);
	if (!Item)
	{
		return;
	}
	if (Data.Gold < Item->Price)
	{
		PlaySfx(KQSynth::Sfx::Error);
		Notify(TEXT("Octets insuffisants."));
		return;
	}
	if (GetItemCount(ItemId) >= 99)
	{
		PlaySfx(KQSynth::Sfx::Error);
		Notify(TEXT("Inventaire plein pour cet objet."));
		return;
	}
	Data.Gold -= Item->Price;
	AddItem(ItemId, 1);
	PlaySfx(KQSynth::Sfx::Coin);
	Notify(FString::Printf(TEXT("Acheté : %s (-%d o)"), *Item->Name, Item->Price));
}

void AKQGameMode::SellItem(FName ItemId)
{
	const FKQItemDef* Item = FKQDatabase::Get().FindItem(ItemId);
	if (!Item || Item->Type == EKQItemType::Key || !RemoveItem(ItemId, 1))
	{
		return;
	}
	Data.Gold += Item->SellPrice();
	PlaySfx(KQSynth::Sfx::Coin);
	Notify(FString::Printf(TEXT("Vendu : %s (+%d o)"), *Item->Name, Item->SellPrice()));
}
