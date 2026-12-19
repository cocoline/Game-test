// Kernel Quest - générateur de meshes "low poly" (facettes à plat, couleurs unies)
#pragma once

#include "CoreMinimal.h"
#include "Templates/Function.h"

class UProceduralMeshComponent;
class UMaterialInterface;

/** Couvre-chef ou accessoire de tête d'un personnage. */
enum class EKQHeadgear : uint8
{
	Hair,     // cheveux simples
	Cap,      // casquette (donneurs de quête)
	Wizard,   // chapeau pointu (sages, archives)
	Antenna,  // antenne (programmes, daemons)
	Bald      // rien
};

/** Apparence d'un personnage low poly. */
struct FKQCharacterStyle
{
	FLinearColor Body = FLinearColor(0.2f, 0.5f, 1.f);
	FLinearColor Skin = FLinearColor(0.93f, 0.76f, 0.6f);
	FLinearColor Legs = FLinearColor(0.12f, 0.13f, 0.2f);
	FLinearColor Hair = FLinearColor(0.22f, 0.13f, 0.08f);
	FLinearColor Accent = FLinearColor(0.1f, 1.f, 0.9f);
	EKQHeadgear Headgear = EKQHeadgear::Hair;
	bool bVisor = false;    // visière lumineuse à la place des yeux
	bool bBackpack = false; // sac à dos / ordinateur dans le dos
	bool bCross = false;    // croix sur la poitrine (soigneurs)
	bool bCrate = false;    // caisse de marchandises dans le dos
};

namespace KQLowPoly
{
	/** Nombre pseudo-aléatoire déterministe dans [0, 1[. */
	float Hash01(int32 X, int32 Y, int32 Salt);
	/** Éclaircit (>1) ou assombrit (<1) une couleur. */
	FLinearColor Shade(const FLinearColor& Color, float Factor);
	/** Clé de regroupement des couleurs. */
	uint32 ColorKey(const FLinearColor& Color);
}

/**
 * Accumulateur de triangles à facettes plates, regroupés par couleur.
 * Chaque couleur devient une section de UProceduralMeshComponent avec son propre matériau.
 * Les triangles sont émis dans les deux sens d'enroulement avec la normale orientée vers
 * l'extérieur : le rendu est correct quelle que soit la convention de face avant.
 */
class FKQLowPolyMesh
{
public:
	/** Transformation appliquée à toutes les primitives ajoutées. */
	FTransform Transform = FTransform::Identity;

	void AddTriangle(const FVector& A, const FVector& B, const FVector& C, const FLinearColor& Color, const FVector& OutwardHint);
	void AddQuad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FLinearColor& Color, const FVector& OutwardHint);

	/** Pavé centré sur Center. */
	void AddBox(const FVector& Center, const FVector& HalfSize, const FLinearColor& Color);
	/** Prisme / tronc de pyramide vertical (TopRadius = 0 : pyramide ou cône facetté). */
	void AddPrism(const FVector& Base, float BottomRadius, float TopRadius, float Height, int32 Sides, const FLinearColor& Color, float AngleOffsetDeg = 0.f, bool bCapBottom = false);
	/** Icosaèdre (20 faces), éventuellement déformé pour un aspect "rocher". */
	void AddGem(const FVector& Center, const FVector& Radius, const FLinearColor& Color, float Jitter = 0.f, int32 Seed = 0);
	/** Personnage complet, pieds en Feet, regardant vers +X tourné de Yaw degrés. */
	void AddCharacter(const FVector& Feet, float Yaw, const FKQCharacterStyle& Style, float Scale = 1.f);

	bool IsEmpty() const { return Sections.Num() == 0; }
	int32 NumTriangles() const;
	void Reset();

	/** Crée les sections du composant. MakeMaterial fournit le matériau de chaque couleur. */
	void Commit(UProceduralMeshComponent* Component, TFunctionRef<UMaterialInterface*(const FLinearColor&)> MakeMaterial) const;

private:
	struct FSection
	{
		FLinearColor Color;
		TArray<FVector> Vertices;
		TArray<FVector> Normals;
		TArray<int32> Triangles;
	};

	TArray<FSection> Sections;
	TMap<uint32, int32> SectionByColor;

	FSection& SectionFor(const FLinearColor& Color);
	/** Ajoute une primitive dans un repère local (composé avec Transform). */
	void PushTransform(const FTransform& Local, FTransform& OutSaved);
};
