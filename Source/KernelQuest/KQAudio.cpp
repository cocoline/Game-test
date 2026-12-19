// Kernel Quest - gestion du son
#include "KQAudio.h"

#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "Misc/ConfigCacheIni.h"
#include "KernelQuest.h"

namespace
{
	constexpr int32 KQAudioSfxChannels = 8;
	/** Quantité de musique gardée d'avance dans le tampon (en secondes). */
	constexpr float KQAudioMusicLead = 0.2f;
	constexpr int32 KQAudioMusicChunk = 1024;
	const TCHAR* const KQAudioSection = TEXT("KernelQuest.Audio");
}

AKQAudioManager::AKQAudioManager()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	SetCanBeDamaged(false);

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
}

USoundWaveProcedural* AKQAudioManager::CreateWave(UObject* Outer)
{
	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(Outer);
	Wave->SetSampleRate(KQSynth::SampleRate);
	Wave->NumChannels = 1;
	Wave->Duration = INDEFINITELY_LOOPING_DURATION;
	Wave->bLooping = false;
	return Wave;
}

UAudioComponent* AKQAudioManager::CreateChannel(const TCHAR* Name, USoundWaveProcedural* Wave)
{
	UAudioComponent* Comp = NewObject<UAudioComponent>(this, Name);
	Comp->bAutoActivate = false;
	Comp->bIsUISound = true;
	Comp->bAllowSpatialization = false;
	Comp->SetupAttachment(RootComponent);
	Comp->RegisterComponent();
	Comp->SetSound(Wave);
	return Comp;
}

void AKQAudioManager::BeginPlay()
{
	Super::BeginPlay();
	LoadSettings();

	// Pré-calcul de tous les bruitages (quelques centaines de ms de son, rendu instantané).
	SfxCache.SetNum(static_cast<int32>(KQSynth::Sfx::Count));
	for (int32 i = 0; i < SfxCache.Num(); ++i)
	{
		const std::vector<int16_t> Samples = KQSynth::RenderSfx(static_cast<KQSynth::Sfx>(i));
		SfxCache[i].SetNumUninitialized(static_cast<int32>(Samples.size() * sizeof(int16_t)));
		if (!Samples.empty())
		{
			FMemory::Memcpy(SfxCache[i].GetData(), Samples.data(), SfxCache[i].Num());
		}
	}

	MusicWave = CreateWave(this);
	MusicComponent = CreateChannel(TEXT("MusicChannel"), MusicWave);
	MusicComponent->SetVolumeMultiplier(FMath::Max(MusicVolume, 0.001f));

	for (int32 i = 0; i < KQAudioSfxChannels; ++i)
	{
		USoundWaveProcedural* Wave = CreateWave(this);
		SfxWaves.Add(Wave);
		UAudioComponent* Comp = CreateChannel(*FString::Printf(TEXT("SfxChannel%d"), i), Wave);
		Comp->SetVolumeMultiplier(FMath::Max(SfxVolume, 0.001f));
		SfxComponents.Add(Comp);
		SfxBusyUntil.Add(0.f);
	}
	MusicBuffer.SetNumZeroed(KQAudioMusicChunk);
	UE_LOG(LogKernelQuest, Log, TEXT("Audio : %d bruitages synthétisés."), SfxCache.Num());
}

void AKQAudioManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (MusicComponent)
	{
		MusicComponent->Stop();
	}
	for (UAudioComponent* Comp : SfxComponents)
	{
		if (Comp)
		{
			Comp->Stop();
		}
	}
	Super::EndPlay(EndPlayReason);
}

void AKQAudioManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Clock += DeltaSeconds;

	PumpMusic();

	for (int32 i = PendingSfx.Num() - 1; i >= 0; --i)
	{
		if (PendingSfx[i].Time <= Clock)
		{
			const KQSynth::Sfx Effect = PendingSfx[i].Effect;
			PendingSfx.RemoveAt(i);
			StartSfxNow(Effect);
		}
	}
}

void AKQAudioManager::PumpMusic()
{
	if (!MusicWave || !MusicComponent)
	{
		return;
	}
	if (!bMusicStarted)
	{
		if (Sequencer.GetTrack() == KQSynth::Music::None)
		{
			return;
		}
		bMusicStarted = true;
		MusicComponent->Play();
	}

	// On garde toujours un peu d'avance dans le tampon, sans trop en mettre
	// (sinon les changements de morceau arriveraient en retard).
	const int32 TargetBytes = static_cast<int32>(KQAudioMusicLead * KQSynth::SampleRate) * static_cast<int32>(sizeof(int16));
	int32 Guard = 0;
	while (MusicWave->GetAvailableAudioByteCount() < TargetBytes && Guard++ < 16)
	{
		Sequencer.Render(MusicBuffer.GetData(), MusicBuffer.Num());
		MusicWave->QueueAudio(reinterpret_cast<const uint8*>(MusicBuffer.GetData()), MusicBuffer.Num() * sizeof(int16));
	}
	if (!MusicComponent->IsPlaying())
	{
		MusicComponent->Play();
	}
}

void AKQAudioManager::PlayMusic(KQSynth::Music Track)
{
	if (Sequencer.GetTrack() != Track)
	{
		Sequencer.SetTrack(Track);
	}
}

void AKQAudioManager::PlaySfx(KQSynth::Sfx Effect, float Delay)
{
	if (Delay > 0.f)
	{
		FKQPendingSfx Entry;
		Entry.Effect = Effect;
		Entry.Time = Clock + Delay;
		PendingSfx.Add(Entry);
		return;
	}
	StartSfxNow(Effect);
}

void AKQAudioManager::StartSfxNow(KQSynth::Sfx Effect)
{
	const int32 Index = static_cast<int32>(Effect);
	if (SfxVolume <= 0.f || !SfxCache.IsValidIndex(Index) || SfxCache[Index].Num() == 0 || SfxComponents.Num() == 0)
	{
		return;
	}

	// Canal libre, sinon celui qui se libère le plus tôt.
	int32 Channel = 0;
	for (int32 i = 0; i < SfxBusyUntil.Num(); ++i)
	{
		if (SfxBusyUntil[i] <= Clock)
		{
			Channel = i;
			break;
		}
		if (SfxBusyUntil[i] < SfxBusyUntil[Channel])
		{
			Channel = i;
		}
	}

	USoundWaveProcedural* Wave = SfxWaves[Channel];
	UAudioComponent* Comp = SfxComponents[Channel];
	if (!Wave || !Comp)
	{
		return;
	}
	Wave->ResetAudio();
	Wave->QueueAudio(SfxCache[Index].GetData(), SfxCache[Index].Num());
	SfxBusyUntil[Channel] = Clock + static_cast<float>(SfxCache[Index].Num() / 2) / KQSynth::SampleRate + 0.05f;
	if (!Comp->IsPlaying())
	{
		Comp->Play();
	}
}

void AKQAudioManager::SetMusicVolume(float Volume)
{
	MusicVolume = FMath::Clamp(Volume, 0.f, 1.f);
	if (MusicComponent)
	{
		MusicComponent->SetVolumeMultiplier(FMath::Max(MusicVolume, 0.001f));
	}
	SaveSettings();
}

void AKQAudioManager::SetSfxVolume(float Volume)
{
	SfxVolume = FMath::Clamp(Volume, 0.f, 1.f);
	for (UAudioComponent* Comp : SfxComponents)
	{
		if (Comp)
		{
			Comp->SetVolumeMultiplier(FMath::Max(SfxVolume, 0.001f));
		}
	}
	SaveSettings();
}

void AKQAudioManager::LoadSettings()
{
	if (!GConfig)
	{
		return;
	}
	float Value = 0.f;
	if (GConfig->GetFloat(KQAudioSection, TEXT("MusicVolume"), Value, GGameUserSettingsIni))
	{
		MusicVolume = FMath::Clamp(Value, 0.f, 1.f);
	}
	if (GConfig->GetFloat(KQAudioSection, TEXT("SfxVolume"), Value, GGameUserSettingsIni))
	{
		SfxVolume = FMath::Clamp(Value, 0.f, 1.f);
	}
}

void AKQAudioManager::SaveSettings() const
{
	if (!GConfig)
	{
		return;
	}
	GConfig->SetFloat(KQAudioSection, TEXT("MusicVolume"), MusicVolume, GGameUserSettingsIni);
	GConfig->SetFloat(KQAudioSection, TEXT("SfxVolume"), SfxVolume, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}
