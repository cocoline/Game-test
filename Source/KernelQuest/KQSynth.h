// Kernel Quest - synthétiseur chiptune : musiques et bruitages générés par le code.
// C++ standard uniquement (aucune dépendance au moteur) : testable hors d'Unreal.
#pragma once

#include <cstdint>
#include <vector>

namespace KQSynth
{
	constexpr int SampleRate = 22050;

	enum class Music : uint8_t
	{
		None,
		Title,
		Hub,
		Lan,
		Datacenter,
		Kernel,
		Battle,
		Boss,
		Victory,
		GameOver,
		Ending,
		Count
	};

	enum class Sfx : uint8_t
	{
		Cursor,
		Confirm,
		Cancel,
		Talk,
		Error,
		Hit,
		Crit,
		Hurt,
		Miss,
		EnemyDie,
		Heal,
		Buff,
		Debuff,
		Item,
		Coin,
		Chest,
		Save,
		Warp,
		Encounter,
		LevelUp,
		QuestDone,
		Count
	};

	/** Rend un bruitage complet (mono, 16 bits, SampleRate Hz). */
	std::vector<int16_t> RenderSfx(Sfx Effect);

	/** Séquenceur + synthé de musique, rendu en flux continu. */
	class MusicPlayer
	{
	public:
		MusicPlayer();

		/** Change de morceau (fondu de sortie puis d'entrée, sans clic). */
		void SetTrack(Music Track);
		Music GetTrack() const { return Pending; }

		/** Remplit Out avec Count échantillons mono 16 bits. */
		void Render(int16_t* Out, int Count);

	private:
		struct Song
		{
			float Bpm = 120.f;
			bool bLoop = true;
			std::vector<int> Lead;  // note MIDI, -1 = tenue, -2 = silence
			std::vector<int> Arp;   // note MIDI, -2 = rien
			std::vector<int> Bass;  // note MIDI, -1 = tenue, -2 = silence
			std::vector<int> Drums; // 1 = grosse caisse, 2 = caisse claire, 4 = charleston
			float LeadDuty = 0.5f;
			float LeadVolume = 1.f;
		};

		struct Voice
		{
			float Phase = 0.f;
			float Freq = 0.f;
			float Env = 0.f;
			float Time = 0.f;
			bool bOn = false;
		};

		std::vector<Song> Songs;
		Music Current = Music::None;
		Music Pending = Music::None;
		float TrackGain = 0.f;
		int Step = 0;
		int SampleInStep = 0;
		bool bFinished = true;

		Voice Lead;
		Voice ArpVoice;
		Voice BassVoice;
		float KickTime = 10.f;
		float SnareTime = 10.f;
		float HatTime = 10.f;
		float KickPhase = 0.f;
		float SnarePhase = 0.f;
		float LeadFiltered = 0.f;
		uint32_t Noise = 0x4A3Fu;

		void Restart();
		void TriggerStep();
		float NextNoise();
	};
}
