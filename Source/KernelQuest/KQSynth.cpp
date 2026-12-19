// Kernel Quest - synthétiseur chiptune : musiques et bruitages générés par le code.
#include "KQSynth.h"

#include <algorithm>
#include <cmath>

namespace KQSynth
{
	namespace
	{
		constexpr float SynthTwoPi = 6.2831853f;
		constexpr int StepsPerBar = 16;
		constexpr int Hold = -1;
		constexpr int Rest = -2;

		float MidiToFreq(int Note)
		{
			return 440.f * std::pow(2.f, static_cast<float>(Note - 69) / 12.f);
		}

		float Decay(float Seconds)
		{
			return std::exp(-1.f / (static_cast<float>(SampleRate) * Seconds));
		}

		/** Petit générateur pseudo-aléatoire déterministe : chaque morceau est identique à chaque partie. */
		struct SynthRandom
		{
			uint32_t State;
			explicit SynthRandom(uint32_t Seed) : State(Seed * 2654435761u + 1u) {}
			uint32_t Next()
			{
				State ^= State << 13;
				State ^= State >> 17;
				State ^= State << 5;
				return State;
			}
			int Range(int Min, int Max) { return Min + static_cast<int>(Next() % static_cast<uint32_t>(Max - Min + 1)); }
			bool Chance(int Percent) { return Range(0, 99) < Percent; }
		};

		struct ChordDef
		{
			int Root;   // note MIDI, octave 3 (48-59)
			bool bMinor;
		};

		struct TrackDef
		{
			float Bpm;
			int KeyRoot;      // classe de hauteur 0-11
			bool bMinorKey;
			std::vector<ChordDef> Chords; // une mesure par accord
			uint32_t Seed;
			int Drums;        // 0 aucun, 1 standard, 2 énergique, 3 demi-tempo
			int BassStyle;    // 0 lent, 1 standard, 2 pompe
			int ArpRate;      // 0 aucun, 1 doubles croches, 2 croches
			int Density;      // 0 calme, 1 normal, 2 dense
			int LeadCenter;   // note MIDI autour de laquelle évolue la mélodie
			float LeadDuty;
			float LeadVolume;
		};

		const int MajorScale[7] = { 0, 2, 4, 5, 7, 9, 11 };
		const int MinorScale[7] = { 0, 2, 3, 5, 7, 8, 10 };

		const char* const Rhythms[3][4] = {
			{ "x-------x-------", "x---x-------x---", "x-----x-x-------", "x-------x---x---" },
			{ "x-x-x---x-x-x---", "x---x-x-x---x---", "x-x---x-x-x-x---", "x-----x-x---x-x-" },
			{ "x-xxx-x-x-x-x-x-", "x-x-x-x-x-xxx-x-", "xx-x-xx-x-x-x-x-", "x-x-x-x-xx-xx-x-" },
		};

		bool IsChordTone(int Note, const ChordDef& Chord)
		{
			const int Interval = ((Note - Chord.Root) % 12 + 12) % 12;
			return Interval == 0 || Interval == 7 || Interval == (Chord.bMinor ? 3 : 4);
		}

		bool IsScaleTone(int Note, const TrackDef& Def)
		{
			const int* Scale = Def.bMinorKey ? MinorScale : MajorScale;
			const int Pc = ((Note - Def.KeyRoot) % 12 + 12) % 12;
			for (int i = 0; i < 7; ++i)
			{
				if (Scale[i] == Pc)
				{
					return true;
				}
			}
			return false;
		}

		/** Compose la mélodie d'une mesure. */
		void ComposeBar(const TrackDef& Def, const ChordDef& Chord, SynthRandom& Rng, int& Prev, bool bCadence, std::vector<int>& Out)
		{
			const char* Rhythm = Rhythms[std::clamp(Def.Density, 0, 2)][Rng.Range(0, 3)];
			if (bCadence)
			{
				Rhythm = Def.Density >= 2 ? "x-x-x-x-x-------" : "x---x---x-------";
			}
			const int Low = Def.LeadCenter - 9;
			const int High = Def.LeadCenter + 9;
			int NoteCount = 0;
			for (int S = 0; S < StepsPerBar; ++S)
			{
				const char C = Rhythm[S];
				if (C == '-')
				{
					Out.push_back(Hold);
					continue;
				}
				if (C == '.' || (C == 'x' && S > 0 && Def.Density == 0 && Rng.Chance(15)))
				{
					Out.push_back(Rest);
					continue;
				}

				// Candidats : notes de la gamme proches de la précédente, notes de l'accord sur les temps forts.
				std::vector<int> Candidates;
				std::vector<int> ChordCandidates;
				for (int N = std::max(Low, Prev - 5); N <= std::min(High, Prev + 5); ++N)
				{
					if (!IsScaleTone(N, Def) && !IsChordTone(N, Chord))
					{
						continue;
					}
					Candidates.push_back(N);
					if (IsChordTone(N, Chord))
					{
						ChordCandidates.push_back(N);
					}
				}
				const bool bStrong = (S % 4) == 0;
				const bool bLastNote = bCadence && Rhythm[S + 1 < StepsPerBar ? S + 1 : S] == '-' && S >= 8;
				int Note = Prev;
				if (bLastNote)
				{
					// Termine la boucle sur la fondamentale de l'accord.
					Note = Chord.Root;
					while (Note < Low) { Note += 12; }
					while (Note > High) { Note -= 12; }
				}
				else
				{
					const std::vector<int>& Pool = (bStrong && !ChordCandidates.empty()) ? ChordCandidates : Candidates;
					if (!Pool.empty())
					{
						Note = Pool[Rng.Range(0, static_cast<int>(Pool.size()) - 1)];
						if (Note == Prev && Pool.size() > 1 && Rng.Chance(60))
						{
							Note = Pool[Rng.Range(0, static_cast<int>(Pool.size()) - 1)];
						}
					}
				}
				Out.push_back(Note);
				Prev = Note;
				++NoteCount;
			}
			if (NoteCount == 0)
			{
				Out[0] = Prev;
			}
			// Laisse respirer la fin de mesure
			if (Def.Density < 2)
			{
				Out[Out.size() - 1] = Rest;
			}
		}

		std::vector<int> BuildDrums(int Style, int Bars)
		{
			std::vector<int> Drums;
			for (int B = 0; B < Bars; ++B)
			{
				for (int S = 0; S < StepsPerBar; ++S)
				{
					int Mask = 0;
					switch (Style)
					{
					case 1:
						if (S == 0 || S == 8 || S == 10) { Mask |= 1; }
						if (S == 4 || S == 12) { Mask |= 2; }
						if (S % 2 == 0) { Mask |= 4; }
						break;
					case 2:
						if (S == 0 || S == 6 || S == 8 || S == 11) { Mask |= 1; }
						if (S == 4 || S == 12) { Mask |= 2; }
						Mask |= 4;
						if (B % 4 == 3 && S >= 13) { Mask |= 2; } // roulement
						break;
					case 3:
						if (S == 0) { Mask |= 1; }
						if (S == 8) { Mask |= 2; }
						if (S % 4 == 2) { Mask |= 4; }
						break;
					default:
						break;
					}
					Drums.push_back(Mask);
				}
			}
			return Drums;
		}

		std::vector<int> BuildBass(const TrackDef& Def)
		{
			std::vector<int> Bass;
			for (const ChordDef& Chord : Def.Chords)
			{
				const int Root = Chord.Root - 12;
				for (int S = 0; S < StepsPerBar; ++S)
				{
					int Note = Hold;
					switch (Def.BassStyle)
					{
					case 0:
						Note = (S == 0 || S == 8) ? Root : Hold;
						break;
					case 1:
						if (S % 4 == 0) { Note = Root; }
						else if (S == 6 || S == 14) { Note = Root + 7; }
						else if (S % 2 == 1) { Note = Rest; }
						break;
					default:
						Note = (S % 2 == 0) ? ((S % 4 == 0) ? Root : Root + 12) : Rest;
						break;
					}
					Bass.push_back(Note);
				}
			}
			return Bass;
		}

		std::vector<int> BuildArp(const TrackDef& Def)
		{
			std::vector<int> Arp;
			for (const ChordDef& Chord : Def.Chords)
			{
				const int Tones[4] = { Chord.Root + 12, Chord.Root + 12 + (Chord.bMinor ? 3 : 4), Chord.Root + 19, Chord.Root + 24 };
				const int Order[8] = { 0, 1, 2, 3, 2, 1, 0, 2 };
				for (int S = 0; S < StepsPerBar; ++S)
				{
					if (Def.ArpRate == 0 || (Def.ArpRate == 2 && S % 2 == 1))
					{
						Arp.push_back(Rest);
					}
					else
					{
						const int Index = Def.ArpRate == 2 ? S / 2 : S;
						Arp.push_back(Tones[Order[Index % 8]]);
					}
				}
			}
			return Arp;
		}

		std::vector<int> BuildLead(const TrackDef& Def)
		{
			SynthRandom Rng(Def.Seed);
			const int Bars = static_cast<int>(Def.Chords.size());
			std::vector<std::vector<int>> BarMelodies(Bars);
			int Prev = Def.LeadCenter;
			for (int B = 0; B < Bars; ++B)
			{
				const bool bSecondHalf = Bars >= 8 && B >= Bars / 2;
				const int Source = B - Bars / 2;
				const bool bLastBar = B == Bars - 1;
				if (bSecondHalf && !bLastBar && Def.Chords[B].Root == Def.Chords[Source].Root)
				{
					// Reprise du motif de la première moitié : donne une vraie identité au morceau.
					BarMelodies[B] = BarMelodies[Source];
					continue;
				}
				ComposeBar(Def, Def.Chords[B], Rng, Prev, bLastBar, BarMelodies[B]);
			}
			std::vector<int> Lead;
			for (const std::vector<int>& Bar : BarMelodies)
			{
				Lead.insert(Lead.end(), Bar.begin(), Bar.end());
			}
			return Lead;
		}

		// Raccourcis de notation pour les accords (fondamentale en octave 3)
		constexpr int C3 = 48, D3 = 50, Eb3 = 51, E3 = 52, F3 = 53, G3 = 55, Ab3 = 56, A3 = 57, Bb3 = 58, B3 = 59;
		constexpr ChordDef Maj(int Root) { return { Root, false }; }
		constexpr ChordDef Min(int Root) { return { Root, true }; }

		std::vector<TrackDef> MakeTrackDefs()
		{
			std::vector<TrackDef> Defs(static_cast<size_t>(Music::Count));
			//                 Bpm   Key Min  Accords                                                                  Seed Drm Bas Arp Den Ctr  Duty   Vol
			Defs[static_cast<size_t>(Music::Title)] = { 96.f, 9, true,
				{ Min(A3), Maj(F3), Maj(C3), Maj(G3), Min(A3), Maj(F3), Maj(G3), Maj(E3) }, 11, 3, 0, 2, 0, 76, 0.25f, 0.9f };
			Defs[static_cast<size_t>(Music::Hub)] = { 112.f, 0, false,
				{ Maj(C3), Maj(G3), Min(A3), Maj(F3), Maj(C3), Maj(G3), Maj(F3), Maj(G3) }, 23, 1, 1, 2, 1, 74, 0.5f, 0.85f };
			Defs[static_cast<size_t>(Music::Lan)] = { 124.f, 4, true,
				{ Min(E3), Maj(C3), Maj(G3), Maj(D3), Min(E3), Maj(C3), Maj(D3), Maj(B3) }, 37, 1, 1, 1, 1, 76, 0.25f, 0.85f };
			Defs[static_cast<size_t>(Music::Datacenter)] = { 130.f, 2, true,
				{ Min(D3), Maj(Bb3), Maj(C3), Min(A3), Min(D3), Maj(Bb3), Min(G3), Maj(A3) }, 41, 2, 2, 1, 1, 74, 0.5f, 0.8f };
			Defs[static_cast<size_t>(Music::Kernel)] = { 136.f, 0, true,
				{ Min(C3), Maj(Ab3), Maj(Eb3), Maj(Bb3), Min(C3), Maj(Ab3), Min(F3), Maj(G3) }, 53, 2, 2, 1, 1, 72, 0.125f, 0.85f };
			Defs[static_cast<size_t>(Music::Battle)] = { 156.f, 9, true,
				{ Min(A3), Maj(F3), Maj(G3), Maj(E3), Min(A3), Maj(F3), Min(D3), Maj(E3) }, 67, 2, 2, 1, 2, 76, 0.5f, 0.85f };
			Defs[static_cast<size_t>(Music::Boss)] = { 168.f, 4, true,
				{ Min(E3), Maj(C3), Maj(D3), Maj(B3), Min(E3), Maj(C3), Min(A3), Maj(B3) }, 79, 2, 2, 1, 2, 79, 0.25f, 0.9f };
			Defs[static_cast<size_t>(Music::GameOver)] = { 66.f, 9, true,
				{ Min(A3), Min(D3), Maj(E3), Min(A3) }, 83, 0, 0, 2, 0, 72, 0.5f, 0.8f };
			Defs[static_cast<size_t>(Music::Ending)] = { 92.f, 0, false,
				{ Maj(F3), Maj(G3), Min(E3), Min(A3), Maj(F3), Maj(G3), Maj(C3), Maj(C3) }, 97, 3, 0, 2, 0, 76, 0.5f, 0.9f };
			return Defs;
		}

		// ------------------------------------------------------------------ Bruitages
		enum class Wave { Square50, Square25, Triangle, Saw, Sine };

		float Oscillator(Wave W, float Phase)
		{
			switch (W)
			{
			case Wave::Square50: return Phase < 0.5f ? 1.f : -1.f;
			case Wave::Square25: return Phase < 0.25f ? 1.f : -1.f;
			case Wave::Triangle: return 4.f * std::fabs(Phase - 0.5f) - 1.f;
			case Wave::Saw:      return 2.f * Phase - 1.f;
			default:             return std::sin(SynthTwoPi * Phase);
			}
		}

		struct SfxBuilder
		{
			std::vector<float> Buffer;
			uint32_t NoiseState = 0x5A17u;

			void Ensure(float EndSeconds)
			{
				const size_t Needed = static_cast<size_t>(EndSeconds * SampleRate) + 1;
				if (Buffer.size() < Needed)
				{
					Buffer.resize(Needed, 0.f);
				}
			}

			/** Note avec glissando exponentiel de F0 à F1. */
			void Tone(float Start, float Duration, float F0, float F1, Wave W, float Volume, float DecaySeconds = 10.f)
			{
				Ensure(Start + Duration);
				const int First = static_cast<int>(Start * SampleRate);
				const int Count = static_cast<int>(Duration * SampleRate);
				float Phase = 0.f;
				for (int i = 0; i < Count; ++i)
				{
					const float T = static_cast<float>(i) / SampleRate;
					const float Frac = static_cast<float>(i) / static_cast<float>(std::max(1, Count));
					const float Freq = F0 * std::pow(F1 / F0, Frac);
					Phase += Freq / SampleRate;
					Phase -= std::floor(Phase);
					const float Attack = std::min(1.f, T / 0.003f);
					const float Release = std::min(1.f, (Duration - T) / 0.008f);
					const float Env = Attack * Release * std::exp(-T / DecaySeconds);
					Buffer[static_cast<size_t>(First + i)] += Volume * Env * Oscillator(W, Phase);
				}
			}

			void NoiseBurst(float Start, float Duration, float Volume, float DecaySeconds)
			{
				Ensure(Start + Duration);
				const int First = static_cast<int>(Start * SampleRate);
				const int Count = static_cast<int>(Duration * SampleRate);
				for (int i = 0; i < Count; ++i)
				{
					const float T = static_cast<float>(i) / SampleRate;
					const uint32_t Bit = (NoiseState ^ (NoiseState >> 1)) & 1u;
					NoiseState = (NoiseState >> 1) | (Bit << 14);
					const float Sample = (NoiseState & 1u) ? 1.f : -1.f;
					const float Release = std::min(1.f, (Duration - T) / 0.008f);
					Buffer[static_cast<size_t>(First + i)] += Volume * Release * std::exp(-T / DecaySeconds) * Sample;
				}
			}

			void Notes(float Start, float NoteLength, const std::vector<float>& Freqs, Wave W, float Volume, float LastLength = 0.f)
			{
				for (size_t i = 0; i < Freqs.size(); ++i)
				{
					const bool bLast = i + 1 == Freqs.size();
					const float Length = bLast && LastLength > 0.f ? LastLength : NoteLength;
					Tone(Start + NoteLength * static_cast<float>(i), Length, Freqs[i], Freqs[i], W, Volume, bLast ? Length * 0.6f : 10.f);
				}
			}

			std::vector<int16_t> Finish()
			{
				std::vector<int16_t> Out(Buffer.size());
				for (size_t i = 0; i < Buffer.size(); ++i)
				{
					const float V = std::clamp(Buffer[i], -1.f, 1.f);
					Out[i] = static_cast<int16_t>(V * 30000.f);
				}
				return Out;
			}
		};
	}

	std::vector<int16_t> RenderSfx(Sfx Effect)
	{
		SfxBuilder B;
		switch (Effect)
		{
		case Sfx::Cursor:
			B.Tone(0.f, 0.035f, 1046.f, 1046.f, Wave::Square25, 0.22f);
			break;
		case Sfx::Talk:
			B.Tone(0.f, 0.03f, 1318.f, 1318.f, Wave::Square50, 0.13f);
			break;
		case Sfx::Confirm:
			B.Tone(0.f, 0.05f, 784.f, 784.f, Wave::Square50, 0.22f);
			B.Tone(0.05f, 0.08f, 1175.f, 1175.f, Wave::Square50, 0.22f, 0.05f);
			break;
		case Sfx::Cancel:
			B.Tone(0.f, 0.05f, 587.f, 587.f, Wave::Square50, 0.2f);
			B.Tone(0.05f, 0.08f, 392.f, 392.f, Wave::Square50, 0.2f, 0.05f);
			break;
		case Sfx::Error:
			B.Tone(0.f, 0.09f, 110.f, 110.f, Wave::Square50, 0.28f);
			B.Tone(0.11f, 0.13f, 104.f, 104.f, Wave::Square50, 0.28f);
			break;
		case Sfx::Hit:
			B.NoiseBurst(0.f, 0.12f, 0.45f, 0.035f);
			B.Tone(0.f, 0.1f, 420.f, 90.f, Wave::Square50, 0.28f);
			break;
		case Sfx::Crit:
			B.NoiseBurst(0.f, 0.2f, 0.42f, 0.06f);
			B.Tone(0.f, 0.15f, 800.f, 110.f, Wave::Square50, 0.3f);
			B.Tone(0.f, 0.06f, 1600.f, 1600.f, Wave::Square25, 0.18f);
			B.Tone(0.07f, 0.06f, 2093.f, 2093.f, Wave::Square25, 0.15f);
			break;
		case Sfx::Hurt:
			B.NoiseBurst(0.f, 0.22f, 0.4f, 0.08f);
			B.Tone(0.f, 0.24f, 260.f, 55.f, Wave::Saw, 0.3f);
			break;
		case Sfx::Miss:
			B.Tone(0.f, 0.13f, 1400.f, 480.f, Wave::Triangle, 0.25f);
			break;
		case Sfx::EnemyDie:
			B.Tone(0.f, 0.38f, 700.f, 55.f, Wave::Square50, 0.26f);
			B.NoiseBurst(0.05f, 0.35f, 0.28f, 0.15f);
			B.Notes(0.36f, 0.04f, { 1568.f, 1175.f, 784.f }, Wave::Square25, 0.12f);
			break;
		case Sfx::Heal:
			B.Notes(0.f, 0.07f, { 523.f, 659.f, 784.f, 1046.f }, Wave::Triangle, 0.32f, 0.25f);
			B.Notes(0.f, 0.07f, { 1046.f, 1318.f, 1568.f, 2093.f }, Wave::Square25, 0.07f, 0.25f);
			break;
		case Sfx::Buff:
			B.Tone(0.f, 0.26f, 300.f, 1200.f, Wave::Square25, 0.2f);
			B.Tone(0.08f, 0.22f, 450.f, 1800.f, Wave::Square25, 0.12f);
			break;
		case Sfx::Debuff:
			B.Tone(0.f, 0.32f, 500.f, 170.f, Wave::Square50, 0.18f);
			B.Tone(0.f, 0.32f, 515.f, 176.f, Wave::Square50, 0.14f);
			break;
		case Sfx::Item:
			B.Tone(0.f, 0.05f, 880.f, 880.f, Wave::Square50, 0.2f);
			B.Tone(0.06f, 0.07f, 1320.f, 1320.f, Wave::Square50, 0.2f, 0.05f);
			break;
		case Sfx::Coin:
			B.Tone(0.f, 0.06f, 988.f, 988.f, Wave::Square50, 0.2f);
			B.Tone(0.06f, 0.22f, 1318.f, 1318.f, Wave::Square50, 0.2f, 0.08f);
			break;
		case Sfx::Chest:
			B.Notes(0.f, 0.06f, { 784.f, 1046.f, 1318.f, 1568.f }, Wave::Square50, 0.18f, 0.3f);
			break;
		case Sfx::Save:
			B.Tone(0.f, 0.6f, 523.f, 523.f, Wave::Triangle, 0.22f, 0.3f);
			B.Tone(0.05f, 0.55f, 659.f, 659.f, Wave::Triangle, 0.2f, 0.3f);
			B.Tone(0.1f, 0.5f, 784.f, 784.f, Wave::Triangle, 0.2f, 0.3f);
			B.Notes(0.2f, 0.05f, { 2093.f, 2637.f, 3136.f }, Wave::Square25, 0.05f);
			break;
		case Sfx::Warp:
			B.Tone(0.f, 0.45f, 200.f, 1600.f, Wave::Square25, 0.18f);
			B.Tone(0.f, 0.45f, 205.f, 1650.f, Wave::Triangle, 0.15f);
			break;
		case Sfx::Encounter:
			for (int K = 0; K < 10; ++K)
			{
				const float F = (K % 2 == 0 ? 600.f : 1200.f) * (1.f + 0.08f * static_cast<float>(K));
				B.Tone(0.04f * static_cast<float>(K), 0.04f, F, F, Wave::Square50, 0.18f);
			}
			B.Tone(0.4f, 0.3f, 220.f, 880.f, Wave::Square50, 0.22f);
			B.NoiseBurst(0.4f, 0.25f, 0.2f, 0.08f);
			break;
		case Sfx::LevelUp:
			B.Notes(0.f, 0.08f, { 523.f, 659.f, 784.f, 1046.f, 784.f, 1046.f }, Wave::Square50, 0.18f);
			B.Tone(0.48f, 0.45f, 1046.f, 1046.f, Wave::Square25, 0.14f, 0.3f);
			B.Tone(0.48f, 0.45f, 1318.f, 1318.f, Wave::Square25, 0.12f, 0.3f);
			B.Tone(0.48f, 0.45f, 1568.f, 1568.f, Wave::Triangle, 0.2f, 0.3f);
			break;
		case Sfx::QuestDone:
			B.Notes(0.f, 0.09f, { 784.f, 988.f, 1175.f }, Wave::Square50, 0.18f);
			B.Tone(0.27f, 0.4f, 1568.f, 1568.f, Wave::Square50, 0.16f, 0.25f);
			B.Tone(0.27f, 0.4f, 784.f, 784.f, Wave::Triangle, 0.22f, 0.25f);
			break;
		default:
			B.Tone(0.f, 0.03f, 880.f, 880.f, Wave::Square50, 0.1f);
			break;
		}
		return B.Finish();
	}

	// ======================================================================
	// MusicPlayer
	// ======================================================================
	MusicPlayer::MusicPlayer()
	{
		const std::vector<TrackDef> Defs = MakeTrackDefs();
		Songs.resize(static_cast<size_t>(Music::Count));
		for (size_t i = 0; i < Defs.size(); ++i)
		{
			const TrackDef& Def = Defs[i];
			if (Def.Chords.empty())
			{
				continue;
			}
			Song& S = Songs[i];
			S.Bpm = Def.Bpm;
			S.Lead = BuildLead(Def);
			S.Arp = BuildArp(Def);
			S.Bass = BuildBass(Def);
			S.Drums = BuildDrums(Def.Drums, static_cast<int>(Def.Chords.size()));
			S.LeadDuty = Def.LeadDuty;
			S.LeadVolume = Def.LeadVolume;
		}

		// Jingle de victoire (écrit à la main, ne boucle pas)
		Song& V = Songs[static_cast<size_t>(Music::Victory)];
		V.Bpm = 150.f;
		V.bLoop = false;
		V.Lead = { 72, Hold, 76, Hold, 79, Hold, 84, Hold, 79, Rest, 84, Hold, Hold, Hold, Hold, Hold,
		           Hold, Hold, Hold, Hold, Hold, Hold, Hold, Hold, Rest, Rest, Rest, Rest, Rest, Rest, Rest, Rest };
		V.Bass = { 36, Hold, Hold, Hold, 43, Hold, Hold, Hold, 48, Hold, Hold, Hold, Hold, Hold, Hold, Hold,
		           Hold, Hold, Hold, Hold, Hold, Hold, Hold, Hold, Rest, Rest, Rest, Rest, Rest, Rest, Rest, Rest };
		V.Arp.assign(32, Rest);
		V.Drums.assign(32, 0);
		V.Drums[0] = 1;
		V.Drums[4] = 4;
		V.Drums[6] = 2;
		V.Drums[7] = 2;
		V.Drums[8] = 1 | 2;
		V.LeadDuty = 0.5f;
		V.LeadVolume = 1.f;
	}

	void MusicPlayer::SetTrack(Music Track)
	{
		Pending = Track;
	}

	void MusicPlayer::Restart()
	{
		Step = 0;
		SampleInStep = 0;
		Lead = Voice();
		ArpVoice = Voice();
		BassVoice = Voice();
		KickTime = SnareTime = HatTime = 10.f;
		LeadFiltered = 0.f;
		bFinished = false;
		TriggerStep();
	}

	float MusicPlayer::NextNoise()
	{
		const uint32_t Bit = (Noise ^ (Noise >> 1)) & 1u;
		Noise = (Noise >> 1) | (Bit << 14);
		return (Noise & 1u) ? 1.f : -1.f;
	}

	void MusicPlayer::TriggerStep()
	{
		const Song& S = Songs[static_cast<size_t>(Current)];
		const int Num = static_cast<int>(S.Lead.size());
		if (Num == 0)
		{
			bFinished = true;
			return;
		}
		if (Step >= Num)
		{
			if (!S.bLoop)
			{
				bFinished = true;
				Lead.bOn = false;
				BassVoice.bOn = false;
				return;
			}
			Step = 0;
		}

		const int LeadNote = S.Lead[static_cast<size_t>(Step)];
		if (LeadNote >= 0)
		{
			Lead.bOn = true;
			Lead.Freq = MidiToFreq(LeadNote);
			Lead.Time = 0.f;
		}
		else if (LeadNote == Rest)
		{
			Lead.bOn = false;
		}

		if (static_cast<size_t>(Step) < S.Arp.size() && S.Arp[static_cast<size_t>(Step)] >= 0)
		{
			ArpVoice.bOn = true;
			ArpVoice.Freq = MidiToFreq(S.Arp[static_cast<size_t>(Step)]);
			ArpVoice.Env = 1.f;
		}

		if (static_cast<size_t>(Step) < S.Bass.size())
		{
			const int BassNote = S.Bass[static_cast<size_t>(Step)];
			if (BassNote >= 0)
			{
				BassVoice.bOn = true;
				BassVoice.Freq = MidiToFreq(BassNote);
				BassVoice.Env = 1.f;
			}
			else if (BassNote == Rest)
			{
				BassVoice.bOn = false;
			}
		}

		if (static_cast<size_t>(Step) < S.Drums.size())
		{
			const int Mask = S.Drums[static_cast<size_t>(Step)];
			if (Mask & 1) { KickTime = 0.f; KickPhase = 0.f; }
			if (Mask & 2) { SnareTime = 0.f; }
			if (Mask & 4) { HatTime = 0.f; }
		}
	}

	void MusicPlayer::Render(int16_t* Out, int Count)
	{
		const float Dt = 1.f / static_cast<float>(SampleRate);
		const float LeadRelease = Decay(0.04f);
		const float ArpDecay = Decay(0.05f);
		const float BassDecay = Decay(0.6f);
		const float BassRelease = Decay(0.02f);
		const float FadeSpeed = Dt / 0.08f; // 80 ms de fondu

		for (int i = 0; i < Count; ++i)
		{
			// Changement de morceau : fondu de sortie, puis redémarrage.
			if (Pending != Current)
			{
				TrackGain -= FadeSpeed;
				if (TrackGain <= 0.f)
				{
					TrackGain = 0.f;
					Current = Pending;
					if (Current != Music::None)
					{
						Restart();
					}
					else
					{
						bFinished = true;
					}
				}
			}
			else if (TrackGain < 1.f)
			{
				TrackGain = std::min(1.f, TrackGain + FadeSpeed);
			}

			if (Current == Music::None || bFinished)
			{
				Out[i] = 0;
				continue;
			}

			const Song& S = Songs[static_cast<size_t>(Current)];
			const int SamplesPerStep = static_cast<int>(static_cast<float>(SampleRate) * 60.f / S.Bpm / 4.f);
			if (++SampleInStep >= SamplesPerStep)
			{
				SampleInStep = 0;
				++Step;
				TriggerStep();
				if (bFinished)
				{
					Out[i] = 0;
					continue;
				}
			}

			// --- Mélodie : carré à rapport cyclique variable, vibrato, enveloppe ADSR simple
			float LeadOut = 0.f;
			{
				Lead.Time += Dt;
				if (Lead.bOn)
				{
					const float Attack = std::min(1.f, Lead.Time / 0.006f);
					const float Sustain = 0.6f + 0.4f * std::exp(-Lead.Time / 0.12f);
					Lead.Env = Attack * Sustain;
				}
				else
				{
					Lead.Env *= LeadRelease;
				}
				const float Vibrato = Lead.Time > 0.15f ? 1.f + 0.006f * std::sin(SynthTwoPi * 5.5f * Lead.Time) : 1.f;
				Lead.Phase += Lead.Freq * Vibrato * Dt;
				Lead.Phase -= std::floor(Lead.Phase);
				const float Raw = Lead.Phase < S.LeadDuty ? 1.f : -1.f;
				LeadFiltered += 0.45f * (Raw - LeadFiltered);
				LeadOut = LeadFiltered * Lead.Env * S.LeadVolume;
			}

			// --- Arpège : carré 25 %, notes très courtes
			float ArpOut = 0.f;
			if (ArpVoice.bOn)
			{
				ArpVoice.Env *= ArpDecay;
				ArpVoice.Phase += ArpVoice.Freq * Dt;
				ArpVoice.Phase -= std::floor(ArpVoice.Phase);
				ArpOut = (ArpVoice.Phase < 0.25f ? 1.f : -1.f) * ArpVoice.Env;
			}

			// --- Basse : triangle
			float BassOut = 0.f;
			{
				BassVoice.Env *= BassVoice.bOn ? BassDecay : BassRelease;
				BassVoice.Phase += BassVoice.Freq * Dt;
				BassVoice.Phase -= std::floor(BassVoice.Phase);
				BassOut = (4.f * std::fabs(BassVoice.Phase - 0.5f) - 1.f) * BassVoice.Env;
			}

			// --- Batterie
			float DrumOut = 0.f;
			if (KickTime < 0.3f)
			{
				const float Freq = 45.f + 110.f * std::exp(-KickTime / 0.03f);
				KickPhase += Freq * Dt;
				DrumOut += std::sin(SynthTwoPi * KickPhase) * std::exp(-KickTime / 0.12f) * 0.32f;
				KickTime += Dt;
			}
			const float NoiseSample = NextNoise();
			if (SnareTime < 0.3f)
			{
				SnarePhase += 190.f * Dt;
				DrumOut += NoiseSample * std::exp(-SnareTime / 0.07f) * 0.14f;
				DrumOut += std::sin(SynthTwoPi * SnarePhase) * std::exp(-SnareTime / 0.035f) * 0.1f;
				SnareTime += Dt;
			}
			if (HatTime < 0.1f)
			{
				DrumOut += NoiseSample * std::exp(-HatTime / 0.016f) * 0.05f;
				HatTime += Dt;
			}

			float Mix = LeadOut * 0.15f + ArpOut * 0.06f + BassOut * 0.24f + DrumOut;
			Mix *= TrackGain;
			Mix = std::clamp(Mix, -1.f, 1.f);
			Out[i] = static_cast<int16_t>(Mix * 30000.f);
		}
	}
}
