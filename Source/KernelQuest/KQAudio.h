// Kernel Quest - gestion du son : musique en flux continu et bruitages, tous synthétisés à l'exécution.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KQSynth.h"
#include "KQAudio.generated.h"

class UAudioComponent;
class USoundWaveProcedural;

/** Bruitage programmé pour plus tard (enchaînements en combat). */
struct FKQPendingSfx
{
	KQSynth::Sfx Effect = KQSynth::Sfx::Cursor;
	float Time = 0.f;
};

UCLASS()
class KERNELQUEST_API AKQAudioManager : public AActor
{
	GENERATED_BODY()

public:
	AKQAudioManager();

	virtual void Tick(float DeltaSeconds) override;

	void PlayMusic(KQSynth::Music Track);
	KQSynth::Music GetMusic() const { return Sequencer.GetTrack(); }
	/** Joue un bruitage, éventuellement après un délai (en secondes). */
	void PlaySfx(KQSynth::Sfx Effect, float Delay = 0.f);

	/** Volumes de 0 à 1, sauvegardés dans GameUserSettings.ini. */
	float GetMusicVolume() const { return MusicVolume; }
	float GetSfxVolume() const { return SfxVolume; }
	void SetMusicVolume(float Volume);
	void SetSfxVolume(float Volume);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY()
	TObjectPtr<UAudioComponent> MusicComponent;

	UPROPERTY()
	TObjectPtr<USoundWaveProcedural> MusicWave;

	UPROPERTY()
	TArray<TObjectPtr<UAudioComponent>> SfxComponents;

	UPROPERTY()
	TArray<TObjectPtr<USoundWaveProcedural>> SfxWaves;

	TArray<float> SfxBusyUntil;
	TArray<FKQPendingSfx> PendingSfx;
	TArray<TArray<uint8>> SfxCache;
	TArray<int16> MusicBuffer;

	KQSynth::MusicPlayer Sequencer;
	float MusicVolume = 0.8f;
	float SfxVolume = 0.9f;
	float Clock = 0.f;
	bool bMusicStarted = false;

	static USoundWaveProcedural* CreateWave(UObject* Outer);
	UAudioComponent* CreateChannel(const TCHAR* Name, USoundWaveProcedural* Wave);
	void PumpMusic();
	void StartSfxNow(KQSynth::Sfx Effect);
	void LoadSettings();
	void SaveSettings() const;
};
