// Kernel Quest - générateur de meshes "low poly"
#include "KQLowPoly.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"

namespace KQLowPoly
{
	float Hash01(int32 X, int32 Y, int32 Salt)
	{
		uint32 H = static_cast<uint32>(X) * 73856093u ^ static_cast<uint32>(Y) * 19349663u ^ static_cast<uint32>(Salt) * 83492791u;
		H ^= H >> 13;
		H *= 0x5bd1e995u;
		H ^= H >> 15;
		return static_cast<float>(H & 0xFFFFFFu) / static_cast<float>(0x1000000);
	}

	FLinearColor Shade(const FLinearColor& Color, float Factor)
	{
		return FLinearColor(Color.R * Factor, Color.G * Factor, Color.B * Factor, 1.f);
	}

	uint32 ColorKey(const FLinearColor& Color)
	{
		// Couleurs jusqu'à 2.0 (teintes "émissives" éclaircies) quantifiées sur 8 bits par canal.
		auto Q = [](float V) { return static_cast<uint32>(FMath::Clamp(FMath::RoundToInt(V * 127.5f), 0, 255)); };
		return (Q(Color.R) << 16) | (Q(Color.G) << 8) | Q(Color.B);
	}
}

namespace
{
	const float KQGolden = 1.6180339f;

	const FVector KQIcoVerts[12] = {
		FVector(-1.f, KQGolden, 0.f), FVector(1.f, KQGolden, 0.f), FVector(-1.f, -KQGolden, 0.f), FVector(1.f, -KQGolden, 0.f),
		FVector(0.f, -1.f, KQGolden), FVector(0.f, 1.f, KQGolden), FVector(0.f, -1.f, -KQGolden), FVector(0.f, 1.f, -KQGolden),
		FVector(KQGolden, 0.f, -1.f), FVector(KQGolden, 0.f, 1.f), FVector(-KQGolden, 0.f, -1.f), FVector(-KQGolden, 0.f, 1.f)
	};

	const int32 KQIcoFaces[20][3] = {
		{ 0, 11, 5 }, { 0, 5, 1 }, { 0, 1, 7 }, { 0, 7, 10 }, { 0, 10, 11 },
		{ 1, 5, 9 }, { 5, 11, 4 }, { 11, 10, 2 }, { 10, 7, 6 }, { 7, 1, 8 },
		{ 3, 9, 4 }, { 3, 4, 2 }, { 3, 2, 6 }, { 3, 6, 8 }, { 3, 8, 9 },
		{ 4, 9, 5 }, { 2, 4, 11 }, { 6, 2, 10 }, { 8, 6, 7 }, { 9, 8, 1 }
	};
}

// ---------------------------------------------------------------------------
// Primitives de base
// ---------------------------------------------------------------------------
FKQLowPolyMesh::FSection& FKQLowPolyMesh::SectionFor(const FLinearColor& Color)
{
	const uint32 Key = KQLowPoly::ColorKey(Color);
	if (const int32* Found = SectionByColor.Find(Key))
	{
		return Sections[*Found];
	}
	const int32 Index = Sections.AddDefaulted();
	Sections[Index].Color = Color;
	SectionByColor.Add(Key, Index);
	return Sections[Index];
}

void FKQLowPolyMesh::AddTriangle(const FVector& A, const FVector& B, const FVector& C, const FLinearColor& Color, const FVector& OutwardHint)
{
	const FVector WA = Transform.TransformPosition(A);
	const FVector WB = Transform.TransformPosition(B);
	const FVector WC = Transform.TransformPosition(C);
	FVector Normal = ((WB - WA) ^ (WC - WA)).GetSafeNormal();
	if (Normal.IsNearlyZero())
	{
		return; // triangle dégénéré
	}
	const FVector Hint = Transform.TransformVector(OutwardHint);
	if ((Normal | Hint) < 0.f)
	{
		Normal = -Normal;
	}

	FSection& Section = SectionFor(Color);
	const int32 First = Section.Vertices.Num();
	Section.Vertices.Add(WA);
	Section.Vertices.Add(WB);
	Section.Vertices.Add(WC);
	Section.Normals.Add(Normal);
	Section.Normals.Add(Normal);
	Section.Normals.Add(Normal);
	// Les deux enroulements : la face tournée vers la caméra est toujours dessinée, avec la bonne normale.
	Section.Triangles.Add(First);
	Section.Triangles.Add(First + 1);
	Section.Triangles.Add(First + 2);
	Section.Triangles.Add(First);
	Section.Triangles.Add(First + 2);
	Section.Triangles.Add(First + 1);
}

void FKQLowPolyMesh::AddQuad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FLinearColor& Color, const FVector& OutwardHint)
{
	AddTriangle(A, B, C, Color, OutwardHint);
	AddTriangle(A, C, D, Color, OutwardHint);
}

void FKQLowPolyMesh::AddBox(const FVector& Center, const FVector& HalfSize, const FLinearColor& Color)
{
	const FVector H = HalfSize;
	auto P = [&](float SX, float SY, float SZ) { return Center + FVector(H.X * SX, H.Y * SY, H.Z * SZ); };
	AddQuad(P(-1, -1, 1), P(1, -1, 1), P(1, 1, 1), P(-1, 1, 1), Color, FVector::UpVector);
	AddQuad(P(-1, -1, -1), P(-1, 1, -1), P(1, 1, -1), P(1, -1, -1), Color, -FVector::UpVector);
	AddQuad(P(1, -1, -1), P(1, 1, -1), P(1, 1, 1), P(1, -1, 1), Color, FVector::ForwardVector);
	AddQuad(P(-1, -1, -1), P(-1, -1, 1), P(-1, 1, 1), P(-1, 1, -1), Color, -FVector::ForwardVector);
	AddQuad(P(-1, 1, -1), P(-1, 1, 1), P(1, 1, 1), P(1, 1, -1), Color, FVector::RightVector);
	AddQuad(P(-1, -1, -1), P(1, -1, -1), P(1, -1, 1), P(-1, -1, 1), Color, -FVector::RightVector);
}

void FKQLowPolyMesh::AddPrism(const FVector& Base, float BottomRadius, float TopRadius, float Height, int32 Sides, const FLinearColor& Color, float AngleOffsetDeg, bool bCapBottom)
{
	Sides = FMath::Max(3, Sides);
	const FVector Top = Base + FVector(0.f, 0.f, Height);
	auto Ring = [&](const FVector& Center, float Radius, int32 I)
	{
		const float Angle = FMath::DegreesToRadians(AngleOffsetDeg + 360.f * static_cast<float>(I) / static_cast<float>(Sides));
		return Center + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.f);
	};
	const bool bPointed = TopRadius <= KINDA_SMALL_NUMBER;
	for (int32 I = 0; I < Sides; ++I)
	{
		const FVector B0 = Ring(Base, BottomRadius, I);
		const FVector B1 = Ring(Base, BottomRadius, I + 1);
		const float MidAngle = FMath::DegreesToRadians(AngleOffsetDeg + 360.f * (static_cast<float>(I) + 0.5f) / static_cast<float>(Sides));
		const FVector Out(FMath::Cos(MidAngle), FMath::Sin(MidAngle), 0.f);
		if (bPointed)
		{
			AddTriangle(B0, B1, Top, Color, Out);
		}
		else
		{
			const FVector T0 = Ring(Top, TopRadius, I);
			const FVector T1 = Ring(Top, TopRadius, I + 1);
			AddQuad(B0, B1, T1, T0, Color, Out);
			AddTriangle(Top, T0, T1, Color, FVector::UpVector);
		}
		if (bCapBottom)
		{
			AddTriangle(Base, B1, B0, Color, -FVector::UpVector);
		}
	}
}

void FKQLowPolyMesh::AddGem(const FVector& Center, const FVector& Radius, const FLinearColor& Color, float Jitter, int32 Seed)
{
	FVector Points[12];
	for (int32 I = 0; I < 12; ++I)
	{
		const float Noise = Jitter > 0.f ? 1.f + Jitter * (KQLowPoly::Hash01(I, Seed, 7) * 2.f - 1.f) : 1.f;
		Points[I] = Center + KQIcoVerts[I].GetSafeNormal() * Radius * Noise;
	}
	for (int32 F = 0; F < 20; ++F)
	{
		const FVector& A = Points[KQIcoFaces[F][0]];
		const FVector& B = Points[KQIcoFaces[F][1]];
		const FVector& C = Points[KQIcoFaces[F][2]];
		AddTriangle(A, B, C, Color, (A + B + C) / 3.f - Center);
	}
}

void FKQLowPolyMesh::PushTransform(const FTransform& Local, FTransform& OutSaved)
{
	OutSaved = Transform;
	Transform = Local * Transform;
}

// ---------------------------------------------------------------------------
// Personnage
// ---------------------------------------------------------------------------
void FKQLowPolyMesh::AddCharacter(const FVector& Feet, float Yaw, const FKQCharacterStyle& S, float Scale)
{
	FTransform Saved;
	PushTransform(FTransform(FRotator(0.f, Yaw, 0.f), Feet, FVector(Scale)), Saved);

	using KQLowPoly::Shade;
	const FLinearColor Dark(0.03f, 0.03f, 0.05f);

	// Jambes et chaussures
	for (const float Side : { -1.f, 1.f })
	{
		AddBox(FVector(0.f, 9.f * Side, 22.f), FVector(7.f, 7.f, 15.f), S.Legs);
		AddBox(FVector(3.f, 9.f * Side, 4.f), FVector(10.f, 7.5f, 4.f), Shade(S.Legs, 0.55f));
	}

	// Torse hexagonal (une face plate vers l'avant) et ceinture
	AddPrism(FVector(0.f, 0.f, 36.f), 21.f, 17.f, 36.f, 6, S.Body, 30.f, true);
	AddPrism(FVector(0.f, 0.f, 35.f), 21.8f, 21.2f, 6.f, 6, Shade(S.Body, 0.5f), 30.f);
	// Col
	AddPrism(FVector(0.f, 0.f, 72.f), 12.f, 9.f, 4.f, 6, Shade(S.Body, 0.75f), 30.f);

	// Bras et mains
	for (const float Side : { -1.f, 1.f })
	{
		AddBox(FVector(0.f, 24.f * Side, 57.f), FVector(6.5f, 6.f, 15.f), Shade(S.Body, 0.85f));
		AddGem(FVector(1.f, 24.5f * Side, 39.f), FVector(6.5f), S.Skin);
	}

	// Tête
	const FVector HeadCenter(0.f, 0.f, 93.f);
	AddGem(HeadCenter, FVector(19.f, 19.f, 20.f), S.Skin);
	if (S.bVisor)
	{
		AddBox(FVector(15.5f, 0.f, 95.f), FVector(4.f, 15.f, 4.5f), S.Accent);
	}
	else
	{
		for (const float Side : { -1.f, 1.f })
		{
			AddBox(FVector(15.5f, 7.f * Side, 95.f), FVector(2.5f, 2.5f, 3.5f), Dark);
		}
	}

	// Coiffure / chapeau
	switch (S.Headgear)
	{
	case EKQHeadgear::Hair:
		AddGem(FVector(-4.f, 0.f, 103.f), FVector(18.f, 20.5f, 14.f), S.Hair);
		break;
	case EKQHeadgear::Cap:
		AddGem(FVector(-5.f, 0.f, 99.f), FVector(16.f, 20.f, 14.f), S.Hair);
		AddPrism(FVector(0.f, 0.f, 104.f), 19.5f, 15.f, 11.f, 8, S.Accent, 22.5f, true);
		AddBox(FVector(17.f, 0.f, 105.f), FVector(10.f, 14.f, 1.5f), Shade(S.Accent, 0.75f));
		break;
	case EKQHeadgear::Wizard:
		AddPrism(FVector(0.f, 0.f, 104.f), 27.f, 25.f, 4.f, 8, Shade(S.Accent, 0.7f), 22.5f, true);
		AddPrism(FVector(0.f, 0.f, 108.f), 17.f, 0.f, 42.f, 6, S.Accent, 30.f);
		AddGem(FVector(-3.f, 0.f, 82.f), FVector(10.f, 14.f, 16.f), S.Hair); // barbe
		break;
	case EKQHeadgear::Antenna:
		AddPrism(FVector(0.f, 0.f, 110.f), 2.f, 2.f, 22.f, 4, Shade(S.Body, 0.6f));
		AddGem(FVector(0.f, 0.f, 135.f), FVector(5.f), S.Accent);
		break;
	default:
		break;
	}

	// Accessoires
	if (S.bBackpack)
	{
		AddBox(FVector(-22.f, 0.f, 57.f), FVector(6.f, 15.f, 15.f), Shade(S.Body, 0.45f));
		AddBox(FVector(-28.5f, 0.f, 60.f), FVector(0.8f, 10.f, 7.f), S.Accent);
	}
	if (S.bCrate)
	{
		AddBox(FVector(-26.f, 0.f, 62.f), FVector(10.f, 17.f, 19.f), FLinearColor(0.5f, 0.3f, 0.13f));
		AddBox(FVector(-26.f, 0.f, 62.f), FVector(10.6f, 17.6f, 3.f), FLinearColor(0.3f, 0.17f, 0.07f));
	}
	if (S.bCross)
	{
		AddBox(FVector(17.f, 0.f, 56.f), FVector(1.2f, 3.f, 9.f), S.Accent);
		AddBox(FVector(17.f, 0.f, 56.f), FVector(1.2f, 9.f, 3.f), S.Accent);
	}

	Transform = Saved;
}

// ---------------------------------------------------------------------------
// Sortie
// ---------------------------------------------------------------------------
int32 FKQLowPolyMesh::NumTriangles() const
{
	int32 Count = 0;
	for (const FSection& Section : Sections)
	{
		Count += Section.Triangles.Num() / 6;
	}
	return Count;
}

void FKQLowPolyMesh::Reset()
{
	Sections.Reset();
	SectionByColor.Reset();
	Transform = FTransform::Identity;
}

void FKQLowPolyMesh::Commit(UProceduralMeshComponent* Component, TFunctionRef<UMaterialInterface*(const FLinearColor&)> MakeMaterial) const
{
	if (!Component)
	{
		return;
	}
	Component->ClearAllMeshSections();
	const TArray<FVector2D> NoUV;
	const TArray<FLinearColor> NoColors;
	const TArray<FProcMeshTangent> NoTangents;
	for (int32 I = 0; I < Sections.Num(); ++I)
	{
		const FSection& Section = Sections[I];
		Component->CreateMeshSection_LinearColor(I, Section.Vertices, Section.Triangles, Section.Normals, NoUV, NoColors, NoTangents, false);
		Component->SetMaterial(I, MakeMaterial(Section.Color));
	}
}
