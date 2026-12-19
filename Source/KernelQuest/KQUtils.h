// Kernel Quest - utilitaires (hors réflexion Unreal)
#pragma once

#include "CoreMinimal.h"
#include "KQTypes.h"

// ---------------------------------------------------------------------------
// Utilitaires
// ---------------------------------------------------------------------------

namespace KQ
{
	/** Taille d'une case en unités Unreal. */
	constexpr float TileSize = 100.f;

	/** Case (colonne X, ligne Y) -> position monde. Ligne 0 = nord (haut de l'écran). */
	inline FVector TileToWorld(const FIntPoint& Tile, float Z = 0.f)
	{
		return FVector(-Tile.Y * TileSize, Tile.X * TileSize, Z);
	}

	inline FString ElementName(EKQElement E)
	{
		switch (E)
		{
		case EKQElement::Logiciel: return TEXT("Logiciel");
		case EKQElement::Reseau:   return TEXT("Réseau");
		case EKQElement::Materiel: return TEXT("Matériel");
		default:                   return TEXT("Aucune");
		}
	}

	inline FLinearColor ElementColor(EKQElement E)
	{
		switch (E)
		{
		case EKQElement::Logiciel: return FLinearColor(0.35f, 0.85f, 0.35f);
		case EKQElement::Reseau:   return FLinearColor(0.3f, 0.7f, 1.f);
		case EKQElement::Materiel: return FLinearColor(1.f, 0.6f, 0.2f);
		default:                   return FLinearColor(0.7f, 0.7f, 0.7f);
		}
	}

	inline FString StatusName(EKQStatus S)
	{
		switch (S)
		{
		case EKQStatus::Infecte:   return TEXT("Infecté");
		case EKQStatus::Gele:      return TEXT("Gelé");
		case EKQStatus::Bouclier:  return TEXT("Bouclier");
		case EKQStatus::Overclock: return TEXT("Overclock");
		default:                   return TEXT("");
		}
	}

	inline FLinearColor StatusColor(EKQStatus S)
	{
		switch (S)
		{
		case EKQStatus::Infecte:   return FLinearColor(0.6f, 1.f, 0.2f);
		case EKQStatus::Gele:      return FLinearColor(0.4f, 0.6f, 1.f);
		case EKQStatus::Bouclier:  return FLinearColor(1.f, 0.85f, 0.3f);
		case EKQStatus::Overclock: return FLinearColor(1.f, 0.35f, 0.3f);
		default:                   return FLinearColor::White;
		}
	}

	inline FString FormatTime(float Seconds)
	{
		const int32 Total = FMath::FloorToInt(Seconds);
		return FString::Printf(TEXT("%02d:%02d:%02d"), Total / 3600, (Total / 60) % 60, Total % 60);
	}
}
