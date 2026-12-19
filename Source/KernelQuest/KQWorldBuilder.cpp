// Kernel Quest - construction procédurale du monde 3D (style low poly) à partir des cartes ASCII
#include "KQWorldBuilder.h"
#include "KQUtils.h"
#include "KQDatabase.h"
#include "KQGameMode.h"
#include "KQLowPoly.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** Les polices des TextRender 3D ne couvrent que l'ASCII : on retire les accents. */
	FString StripAccents(const FString& In)
	{
		FString Out = In;
		const TCHAR* From = TEXT("àâäéèêëîïôöùûüçÀÂÄÉÈÊËÎÏÔÖÙÛÜÇ");
		const TCHAR* To = TEXT("aaaeeeeiioouuucAAAEEEEIIOOUUUC");
		for (int32 i = 0; From[i] != 0 && To[i] != 0; ++i)
		{
			Out.ReplaceCharInline(From[i], To[i]);
		}
		return Out;
	}

	/** Taille des personnages (1 = 1,3 m environ). */
	constexpr float CharacterScale = 1.15f;

	/** Nombre de cases de terrain autour de la carte (l'île flottante). */
	constexpr int32 IslandMargin = 4;

	/** Coin de case dans le monde : le coin (GX, GY) est le coin haut-gauche de la case (GX, GY). */
	FVector GridCorner(int32 GX, int32 GY, float Z)
	{
		return FVector(-(static_cast<float>(GY) - 0.5f) * KQ::TileSize, (static_cast<float>(GX) - 0.5f) * KQ::TileSize, Z);
	}

	/** Relief des dalles de sol (partagé entre cases voisines : pas de trous). */
	float FloorHeight(int32 GX, int32 GY)
	{
		return (KQLowPoly::Hash01(GX, GY, 11) - 0.5f) * 7.f;
	}

	float IslandHeight(int32 GX, int32 GY)
	{
		return -9.f + (KQLowPoly::Hash01(GX, GY, 23) - 0.5f) * 16.f;
	}

	float WaterHeight(int32 GX, int32 GY)
	{
		return -17.f + (KQLowPoly::Hash01(GX, GY, 51) - 0.5f) * 8.f;
	}

	/** Une case de terrain : deux triangles facettés dont l'un est légèrement plus clair ou plus sombre. */
	template <typename HeightFn>
	void AddGroundTile(FKQLowPolyMesh& Mesh, int32 X, int32 Y, const FLinearColor& Color, HeightFn Height)
	{
		const FVector C00 = GridCorner(X, Y, Height(X, Y));
		const FVector C10 = GridCorner(X + 1, Y, Height(X + 1, Y));
		const FVector C11 = GridCorner(X + 1, Y + 1, Height(X + 1, Y + 1));
		const FVector C01 = GridCorner(X, Y + 1, Height(X, Y + 1));
		const FLinearColor Other = KQLowPoly::Shade(Color, KQLowPoly::Hash01(X, Y, 5) < 0.5f ? 0.9f : 1.08f);
		if ((X + Y) % 2 == 0)
		{
			Mesh.AddTriangle(C00, C10, C11, Color, FVector::UpVector);
			Mesh.AddTriangle(C00, C11, C01, Other, FVector::UpVector);
		}
		else
		{
			Mesh.AddTriangle(C00, C10, C01, Color, FVector::UpVector);
			Mesh.AddTriangle(C10, C11, C01, Other, FVector::UpVector);
		}
	}

	/** Touffe d'herbe facettée (quelques pyramides fines). */
	void AddGrass(FKQLowPolyMesh& Mesh, const FVector& Center, const FLinearColor& Color, int32 Seed, int32 Blades, float Spread)
	{
		for (int32 i = 0; i < Blades; ++i)
		{
			const FVector Offset((KQLowPoly::Hash01(Seed, i, 61) - 0.5f) * Spread, (KQLowPoly::Hash01(Seed, i, 62) - 0.5f) * Spread, 0.f);
			const float H = 13.f + KQLowPoly::Hash01(Seed, i, 63) * 12.f;
			Mesh.AddPrism(Center + Offset, 4.5f, 0.f, H, 3, KQLowPoly::Shade(Color, KQLowPoly::Hash01(Seed, i, 64) < 0.5f ? 1.f : 0.82f), KQLowPoly::Hash01(Seed, i, 65) * 120.f);
		}
	}

	/** Couleurs du terrain autour de chaque zone. */
	struct FKQZoneTheme
	{
		FLinearColor Ground;
		FLinearColor Cliff;
		FLinearColor Rock;
	};

	FKQZoneTheme GetZoneTheme(int32 MapIndex)
	{
		switch (MapIndex)
		{
		case 0:  return { FLinearColor(0.3f, 0.5f, 0.28f), FLinearColor(0.36f, 0.25f, 0.18f), FLinearColor(0.5f, 0.5f, 0.52f) };
		case 1:  return { FLinearColor(0.2f, 0.42f, 0.18f), FLinearColor(0.3f, 0.2f, 0.14f), FLinearColor(0.42f, 0.42f, 0.4f) };
		case 2:  return { FLinearColor(0.2f, 0.22f, 0.28f), FLinearColor(0.12f, 0.13f, 0.17f), FLinearColor(0.32f, 0.35f, 0.42f) };
		default: return { FLinearColor(0.22f, 0.06f, 0.15f), FLinearColor(0.12f, 0.03f, 0.08f), FLinearColor(0.3f, 0.12f, 0.22f) };
		}
	}

	const FLinearColor SkinTones[] = {
		FLinearColor(0.95f, 0.8f, 0.66f), FLinearColor(0.86f, 0.66f, 0.5f),
		FLinearColor(0.62f, 0.43f, 0.3f), FLinearColor(0.4f, 0.27f, 0.18f)
	};

	const FLinearColor HairColors[] = {
		FLinearColor(0.14f, 0.09f, 0.06f), FLinearColor(0.45f, 0.27f, 0.12f), FLinearColor(0.85f, 0.68f, 0.32f),
		FLinearColor(0.6f, 0.16f, 0.1f), FLinearColor(0.1f, 0.1f, 0.13f)
	};
}

AKQWorldBuilder::AKQWorldBuilder()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	RootComponent = Root;

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	BaseMaterial = Material.Object;
}

void AKQWorldBuilder::BeginPlay()
{
	Super::BeginPlay();
	SpawnLighting();
}

void AKQWorldBuilder::SpawnLighting()
{
	// Lumière principale chaude et rasante : elle fait ressortir chaque facette.
	UDirectionalLightComponent* Sun = NewObject<UDirectionalLightComponent>(this, TEXT("Sun"));
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetupAttachment(Root);
	Sun->SetRelativeRotation(FRotator(-48.f, -40.f, 0.f));
	Sun->SetIntensity(5.5f);
	Sun->SetLightColor(FLinearColor(1.f, 0.93f, 0.82f));
	Sun->RegisterComponent();

	// Lumière d'appoint froide (sans ombres) pour les faces à l'ombre
	UDirectionalLightComponent* Fill = NewObject<UDirectionalLightComponent>(this, TEXT("Fill"));
	Fill->SetMobility(EComponentMobility::Movable);
	Fill->SetupAttachment(Root);
	Fill->SetRelativeRotation(FRotator(-30.f, 140.f, 0.f));
	Fill->SetIntensity(1.6f);
	Fill->SetLightColor(FLinearColor(0.55f, 0.68f, 1.f));
	Fill->SetCastShadows(false);
	Fill->RegisterComponent();
}

void AKQWorldBuilder::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float Time = GetWorld()->GetTimeSeconds();
	for (int32 i = 0; i < Floaters.Num() && i < FloaterBase.Num(); ++i)
	{
		if (Floaters[i])
		{
			Floaters[i]->SetRelativeLocation(FloaterBase[i] + FVector(0.f, 0.f, FMath::Sin(Time * 2.2f + i * 1.3f) * 6.f));
			if (FloaterSpin.IsValidIndex(i) && FloaterSpin[i] != 0.f)
			{
				Floaters[i]->SetRelativeRotation(FRotator(0.f, FMath::Fmod(Time * FloaterSpin[i], 360.f), 0.f));
			}
		}
	}
}

void AKQWorldBuilder::Clear()
{
	for (UActorComponent* Component : Spawned)
	{
		if (IsValid(Component))
		{
			Component->DestroyComponent();
		}
	}
	Spawned.Reset();
	Floaters.Reset();
	FloaterBase.Reset();
	FloaterSpin.Reset();
}

UMaterialInterface* AKQWorldBuilder::GetMaterial(const FLinearColor& Color)
{
	const uint32 Key = KQLowPoly::ColorKey(Color);
	if (const int32* Found = MaterialIndexByColor.Find(Key))
	{
		if (MaterialCache.IsValidIndex(*Found) && MaterialCache[*Found])
		{
			return MaterialCache[*Found];
		}
	}
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMaterial, this);
	if (!MID)
	{
		return BaseMaterial;
	}
	MID->SetVectorParameterValue(TEXT("Color"), Color);
	MaterialIndexByColor.Add(Key, MaterialCache.Add(MID));
	return MID;
}

UProceduralMeshComponent* AKQWorldBuilder::SpawnMesh(const FKQLowPolyMesh& Mesh, const FVector& Location, bool bFloat, float Spin)
{
	if (Mesh.IsEmpty())
	{
		return nullptr;
	}
	UProceduralMeshComponent* Component = NewObject<UProceduralMeshComponent>(this);
	Component->SetMobility(EComponentMobility::Movable);
	Component->SetupAttachment(Root);
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->SetRelativeLocation(Location);
	Component->RegisterComponent();
	Mesh.Commit(Component, [this](const FLinearColor& Color) { return GetMaterial(Color); });
	Spawned.Add(Component);
	if (bFloat)
	{
		Floaters.Add(Component);
		FloaterBase.Add(Location);
		FloaterSpin.Add(Spin);
	}
	return Component;
}

void AKQWorldBuilder::MakeLabel(const FString& Text, const FVector& Location, const FColor& Color, float Size)
{
	UTextRenderComponent* Label = NewObject<UTextRenderComponent>(this);
	Label->SetMobility(EComponentMobility::Movable);
	Label->SetupAttachment(Root);
	Label->SetText(FText::FromString(StripAccents(Text)));
	Label->SetTextRenderColor(Color);
	Label->SetWorldSize(Size);
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextCenter);
	Label->SetRelativeLocation(Location);
	// La caméra regarde vers +X : on tourne le texte vers elle et on l'incline.
	Label->SetRelativeRotation(FRotator(35.f, 180.f, 0.f));
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Label->RegisterComponent();
	Spawned.Add(Label);
}

// ===========================================================================
// Éléments du décor
// ===========================================================================
void AKQWorldBuilder::AddRock(FKQLowPolyMesh& Mesh, const FVector& P, const FLinearColor& Color, int32 Seed, float Size)
{
	Mesh.AddGem(P + FVector(0.f, 0.f, Size * 0.35f), FVector(Size, Size * 0.85f, Size * 0.6f), KQLowPoly::Shade(Color, KQLowPoly::Hash01(Seed, 1, 71) < 0.5f ? 1.f : 0.85f), 0.28f, Seed);
}

void AKQWorldBuilder::AddZoneProp(FKQLowPolyMesh& Mesh, const FVector& P, int32 MapIndex, const FKQMapDef& Map, int32 Seed, float Scale)
{
	const FTransform Saved = Mesh.Transform;
	// Dans la carte (échelle 1) les objets font face à la caméra ; autour, orientation aléatoire
	// (par quarts de tour pour les baies de serveurs, qui doivent rester alignées).
	float Yaw = 0.f;
	if (Scale < 0.999f || Scale > 1.001f)
	{
		Yaw = MapIndex == 2 ? 90.f * FMath::FloorToInt(KQLowPoly::Hash01(Seed, 2, 72) * 4.f) : KQLowPoly::Hash01(Seed, 2, 72) * 360.f;
	}
	Mesh.Transform = FTransform(FRotator(0.f, Yaw, 0.f), P, FVector(Scale)) * Saved;
	const FLinearColor Obstacle = Map.ObstacleColor;

	switch (MapIndex)
	{
	case 0: // Bureau : plante en pot
	{
		Mesh.AddPrism(FVector::ZeroVector, 15.f, 19.f, 24.f, 6, FLinearColor(0.62f, 0.3f, 0.16f), 0.f, true);
		Mesh.AddPrism(FVector(0.f, 0.f, 22.f), 17.f, 17.f, 2.f, 6, FLinearColor(0.2f, 0.12f, 0.07f));
		Mesh.AddGem(FVector(0.f, 0.f, 48.f), FVector(22.f, 22.f, 20.f), Obstacle, 0.15f, Seed);
		Mesh.AddGem(FVector(6.f, 6.f, 67.f), FVector(14.f), KQLowPoly::Shade(Obstacle, 1.2f), 0.15f, Seed + 1);
		Mesh.AddGem(FVector(-7.f, -5.f, 62.f), FVector(13.f), KQLowPoly::Shade(Obstacle, 0.85f), 0.15f, Seed + 2);
		break;
	}
	case 1: // Réseau local : arbre d'automne
	{
		Mesh.AddPrism(FVector::ZeroVector, 8.f, 5.f, 46.f, 5, FLinearColor(0.35f, 0.2f, 0.1f));
		Mesh.AddGem(FVector(0.f, 0.f, 72.f), FVector(36.f, 36.f, 32.f), Obstacle, 0.18f, Seed);
		Mesh.AddGem(FVector(10.f, -8.f, 98.f), FVector(22.f), KQLowPoly::Shade(Obstacle, 1.15f), 0.18f, Seed + 1);
		Mesh.AddGem(FVector(-12.f, 12.f, 88.f), FVector(18.f), KQLowPoly::Shade(Obstacle, 0.8f), 0.18f, Seed + 2);
		break;
	}
	case 2: // Datacenter : baie de serveurs, façade vers la caméra
	{
		Mesh.AddBox(FVector(0.f, 0.f, 82.f), FVector(28.f, 38.f, 82.f), FLinearColor(0.07f, 0.08f, 0.1f));
		Mesh.AddBox(FVector(0.f, 0.f, 166.f), FVector(30.f, 40.f, 2.f), FLinearColor(0.16f, 0.17f, 0.21f));
		for (int32 Row = 0; Row < 7; ++Row)
		{
			const float Z = 24.f + Row * 20.f;
			Mesh.AddBox(FVector(-28.6f, 8.f, Z), FVector(0.8f, 18.f, 1.5f), FLinearColor(0.2f, 0.22f, 0.28f));
			const bool bGreen = KQLowPoly::Hash01(Seed, Row, 73) < 0.4f;
			Mesh.AddBox(FVector(-29.f, -24.f, Z), FVector(1.f, 2.5f, 2.5f), bGreen ? FLinearColor(0.2f, 1.f, 0.3f) : Obstacle);
			Mesh.AddBox(FVector(-29.f, -16.f, Z), FVector(1.f, 2.5f, 2.5f), KQLowPoly::Hash01(Seed, Row, 74) < 0.5f ? Obstacle : FLinearColor(1.f, 0.6f, 0.1f));
		}
		break;
	}
	default: // Noyau : grappe de cristaux
	{
		Mesh.AddGem(FVector(0.f, 0.f, 6.f), FVector(26.f, 24.f, 12.f), FLinearColor(0.12f, 0.04f, 0.08f), 0.2f, Seed);
		for (int32 i = 0; i < 4; ++i)
		{
			const FTransform Inner = Mesh.Transform;
			const FRotator Tilt(-25.f + KQLowPoly::Hash01(Seed, i, 75) * 50.f, KQLowPoly::Hash01(Seed, i, 76) * 360.f, 0.f);
			const FVector Offset((KQLowPoly::Hash01(Seed, i, 77) - 0.5f) * 30.f, (KQLowPoly::Hash01(Seed, i, 78) - 0.5f) * 30.f, 4.f);
			Mesh.Transform = FTransform(Tilt, Offset) * Inner;
			const float Radius = 9.f + KQLowPoly::Hash01(Seed, i, 79) * 6.f;
			const float Height = 34.f + KQLowPoly::Hash01(Seed, i, 80) * 36.f;
			const FLinearColor Color = KQLowPoly::Shade(Obstacle, i == 0 ? 1.3f : (i % 2 ? 0.75f : 1.f));
			Mesh.AddPrism(FVector::ZeroVector, Radius, Radius * 0.9f, Height, 5, Color);
			Mesh.AddPrism(FVector(0.f, 0.f, Height), Radius * 0.9f, 0.f, Radius * 1.6f, 5, KQLowPoly::Shade(Color, 1.2f));
			Mesh.Transform = Inner;
		}
		break;
	}
	}
	Mesh.Transform = Saved;
}

void AKQWorldBuilder::AddNpc(FKQLowPolyMesh& Mesh, const FVector& P, const FKQNpcDef& Npc)
{
	const uint32 NameHash = GetTypeHash(Npc.Name);
	FKQCharacterStyle Style;
	Style.Body = Npc.Color;
	Style.Legs = FMath::Lerp(KQLowPoly::Shade(Npc.Color, 0.35f), FLinearColor(0.08f, 0.09f, 0.15f), 0.5f);
	Style.Skin = SkinTones[NameHash % UE_ARRAY_COUNT(SkinTones)];
	Style.Hair = HairColors[(NameHash / 7) % UE_ARRAY_COUNT(HairColors)];

	switch (Npc.Role)
	{
	case EKQNpcRole::QuestGiver:
		Style.Headgear = EKQHeadgear::Cap;
		Style.Accent = FLinearColor(1.f, 0.78f, 0.15f);
		break;
	case EKQNpcRole::Shop:
		Style.Headgear = EKQHeadgear::Hair;
		Style.Accent = FLinearColor(1.f, 0.55f, 0.15f);
		Style.bCrate = true;
		break;
	case EKQNpcRole::Healer:
		// Les soigneurs sont des programmes : peau métallique, visière et antenne.
		Style.Headgear = EKQHeadgear::Antenna;
		Style.Skin = FLinearColor(0.72f, 0.76f, 0.82f);
		Style.Accent = FLinearColor(0.2f, 1.f, 0.4f);
		Style.bVisor = true;
		Style.bCross = true;
		break;
	default:
		Style.Headgear = EKQHeadgear::Wizard;
		Style.Accent = FLinearColor(0.45f, 0.25f, 0.85f);
		Style.Hair = FLinearColor(0.86f, 0.86f, 0.9f);
		break;
	}

	// Ombre au sol puis personnage tourné vers la caméra (-X).
	Mesh.AddPrism(P + FVector(0.f, 0.f, 2.f), 30.f, 30.f, 2.f, 8, FLinearColor(0.03f, 0.03f, 0.05f), 22.5f);
	Mesh.AddCharacter(P, 180.f, Style, CharacterScale);
}

void AKQWorldBuilder::BuildIsland(FKQLowPolyMesh& Mesh, const FKQMapDef& Map, int32 MapIndex)
{
	const int32 Width = Map.Width();
	const int32 Height = Map.Height();
	const FKQZoneTheme Theme = GetZoneTheme(MapIndex);
	const int32 MinX = -IslandMargin;
	const int32 MinY = -IslandMargin;
	const int32 MaxX = Width + IslandMargin;
	const int32 MaxY = Height + IslandMargin;

	// Dessus de l'île et décor autour de la carte
	for (int32 Y = MinY; Y < MaxY; ++Y)
	{
		for (int32 X = MinX; X < MaxX; ++X)
		{
			if (X >= 0 && X < Width && Y >= 0 && Y < Height)
			{
				continue;
			}
			AddGroundTile(Mesh, X, Y, Theme.Ground, IslandHeight);

			const FVector P = KQ::TileToWorld(FIntPoint(X, Y), -8.f);
			const FVector Jitter((KQLowPoly::Hash01(X, Y, 32) - 0.5f) * 40.f, (KQLowPoly::Hash01(X, Y, 33) - 0.5f) * 40.f, 0.f);
			const float Roll = KQLowPoly::Hash01(X, Y, 31);
			const bool bNearCamera = Y >= Height; // devant la carte : rien de haut qui cacherait le héros
			const int32 Seed = X * 131 + Y * 977;
			if (!bNearCamera && Roll < 0.16f)
			{
				AddZoneProp(Mesh, P + Jitter, MapIndex, Map, Seed, 0.8f + KQLowPoly::Hash01(X, Y, 34) * 0.45f);
			}
			else if (Roll < 0.3f)
			{
				AddRock(Mesh, P + Jitter, Theme.Rock, Seed, 10.f + KQLowPoly::Hash01(X, Y, 35) * (bNearCamera ? 8.f : 18.f));
			}
			else if (Roll < 0.45f)
			{
				AddGrass(Mesh, P + Jitter, KQLowPoly::Shade(Theme.Ground, 1.35f), Seed, 4, 40.f);
			}
		}
	}

	// Falaises : contour de l'île, puis dessous en pointe (île flottante)
	TArray<FIntPoint> Ring;
	for (int32 GX = MinX; GX <= MaxX; ++GX) { Ring.Add(FIntPoint(GX, MinY)); }
	for (int32 GY = MinY + 1; GY <= MaxY; ++GY) { Ring.Add(FIntPoint(MaxX, GY)); }
	for (int32 GX = MaxX - 1; GX >= MinX; --GX) { Ring.Add(FIntPoint(GX, MaxY)); }
	for (int32 GY = MaxY - 1; GY > MinY; --GY) { Ring.Add(FIntPoint(MinX, GY)); }

	const FVector IslandCenter = GridCorner((MinX + MaxX) / 2, (MinY + MaxY) / 2, 0.f);
	const FVector Bottom(IslandCenter.X, IslandCenter.Y, -480.f);
	TArray<FVector> Tops;
	TArray<FVector> Lows;
	for (const FIntPoint& C : Ring)
	{
		const FVector Top = GridCorner(C.X, C.Y, IslandHeight(C.X, C.Y));
		FVector Inward = IslandCenter - Top;
		Inward.Z = 0.f;
		Inward = Inward.GetSafeNormal();
		Tops.Add(Top);
		Lows.Add(FVector(Top.X, Top.Y, 0.f) + Inward * (45.f + KQLowPoly::Hash01(C.X, C.Y, 41) * 40.f) + FVector(0.f, 0.f, -120.f - KQLowPoly::Hash01(C.X, C.Y, 42) * 90.f));
	}
	for (int32 i = 0; i < Ring.Num(); ++i)
	{
		const int32 Next = (i + 1) % Ring.Num();
		FVector Out = (Tops[i] + Tops[Next]) * 0.5f - IslandCenter;
		Out.Z = 0.f;
		const FLinearColor CliffColor = KQLowPoly::Shade(Theme.Cliff, KQLowPoly::Hash01(Ring[i].X, Ring[i].Y, 43) < 0.5f ? 1.f : 0.82f);
		Mesh.AddQuad(Tops[i], Tops[Next], Lows[Next], Lows[i], CliffColor, Out);
		Mesh.AddTriangle(Lows[i], Lows[Next], Bottom, KQLowPoly::Shade(Theme.Cliff, 0.6f), Out - FVector(0.f, 0.f, Out.Size()));
	}
}

// ===========================================================================
// Construction de la carte
// ===========================================================================
void AKQWorldBuilder::Build(const AKQGameMode* GameMode)
{
	Clear();
	if (!GameMode || !BaseMaterial)
	{
		return;
	}

	const FKQDatabase& DB = FKQDatabase::Get();
	const FKQMapDef& Map = GameMode->GetCurrentMap();
	const int32 MapIndex = GameMode->Data.MapIndex;
	const int32 Width = Map.Width();
	const int32 Height = Map.Height();

	FKQLowPolyMesh Static;
	BuildIsland(Static, Map, MapIndex);

	const float WallTop = Map.WallHeight * 100.f;
	const FLinearColor CapColor = FMath::Lerp(Map.WallColor, Map.ObstacleColor, 0.35f);
	const FLinearColor WaterColor(0.05f, 0.5f, 0.92f);
	TSet<TCHAR> LabelledWarps;

	for (int32 Y = 0; Y < Height; ++Y)
	{
		for (int32 X = 0; X < Width; ++X)
		{
			const TCHAR C = GameMode->GetTile(X, Y);
			const FVector P = KQ::TileToWorld(FIntPoint(X, Y));
			const int32 Seed = X * 389 + Y * 1543;

			// --- Murs : blocs de hauteur variable coiffés d'un chanfrein
			if (C == '#')
			{
				const float Top = WallTop + (KQLowPoly::Hash01(X, Y, 44) - 0.5f) * 30.f;
				const float Bottom = -20.f;
				const FLinearColor Color = KQLowPoly::Hash01(X, Y, 45) < 0.5f ? Map.WallColor : KQLowPoly::Shade(Map.WallColor, 1.2f);
				Static.AddBox(FVector(P.X, P.Y, (Top + Bottom) * 0.5f), FVector(50.f, 50.f, (Top - Bottom) * 0.5f), Color);
				Static.AddPrism(FVector(P.X, P.Y, Top), 70.71f, 52.f, 9.f, 4, CapColor, 45.f);
				continue;
			}

			// --- Flux de données : surface d'eau facettée
			if (C == '~')
			{
				AddGroundTile(Static, X, Y, KQLowPoly::Shade(WaterColor, KQLowPoly::Hash01(X, Y, 52) < 0.5f ? 1.f : 1.15f), WaterHeight);
				continue;
			}

			// --- Sol (damier discret + facettes)
			FLinearColor Floor = (X + Y) % 2 == 0 ? Map.FloorColor : Map.AltFloorColor;
			if (C == ',')
			{
				Floor = Map.EncounterColor;
			}
			AddGroundTile(Static, X, Y, Floor, FloorHeight);

			// Berges le long du flux de données
			const FIntPoint Dirs[4] = { FIntPoint(0, -1), FIntPoint(0, 1), FIntPoint(-1, 0), FIntPoint(1, 0) };
			for (const FIntPoint& D : Dirs)
			{
				if (GameMode->GetTile(X + D.X, Y + D.Y) != '~')
				{
					continue;
				}
				FIntPoint A;
				FIntPoint B;
				if (D.Y < 0) { A = FIntPoint(X, Y); B = FIntPoint(X + 1, Y); }
				else if (D.Y > 0) { A = FIntPoint(X, Y + 1); B = FIntPoint(X + 1, Y + 1); }
				else if (D.X < 0) { A = FIntPoint(X, Y); B = FIntPoint(X, Y + 1); }
				else { A = FIntPoint(X + 1, Y); B = FIntPoint(X + 1, Y + 1); }
				const FVector TA = GridCorner(A.X, A.Y, FloorHeight(A.X, A.Y));
				const FVector TB = GridCorner(B.X, B.Y, FloorHeight(B.X, B.Y));
				Static.AddQuad(TA, TB, FVector(TB.X, TB.Y, -32.f), FVector(TA.X, TA.Y, -32.f), KQLowPoly::Shade(Floor, 0.55f),
					FVector(-D.Y * 100.f, D.X * 100.f, 0.f));
			}

			if (C == ',')
			{
				AddGrass(Static, P, KQLowPoly::Shade(Map.EncounterColor, 1.7f), Seed, 5, 70.f);
			}
			else if (C == 'T')
			{
				AddZoneProp(Static, P, MapIndex, Map, Seed, 1.f);
			}
			else if (C == 'C')
			{
				// Coffre (archive compressée), façade vers la caméra
				FKQLowPolyMesh Chest;
				const FLinearColor Gold(1.f, 0.75f, 0.15f);
				Chest.AddBox(FVector(0.f, 0.f, 14.f), FVector(16.f, 22.f, 14.f), FLinearColor(0.5f, 0.28f, 0.1f));
				Chest.AddBox(FVector(0.f, 0.f, 32.f), FVector(17.f, 23.f, 5.f), FLinearColor(0.38f, 0.2f, 0.07f));
				Chest.AddPrism(FVector(0.f, 0.f, 37.f), 20.f, 12.f, 5.f, 4, FLinearColor(0.38f, 0.2f, 0.07f), 45.f);
				Chest.AddBox(FVector(0.f, -13.f, 22.f), FVector(17.2f, 2.5f, 15.6f), Gold);
				Chest.AddBox(FVector(0.f, 13.f, 22.f), FVector(17.2f, 2.5f, 15.6f), Gold);
				Chest.AddBox(FVector(-17.5f, 0.f, 24.f), FVector(1.5f, 4.5f, 5.5f), Gold);
				Static.AddPrism(P + FVector(0.f, 0.f, 2.f), 28.f, 28.f, 2.f, 8, FLinearColor(0.03f, 0.03f, 0.05f), 22.5f);
				SpawnMesh(Chest, P + FVector(0.f, 0.f, 6.f), true);
			}
			else if (C == 'S')
			{
				// Terminal de sauvegarde : borne avec écran vert tourné vers la caméra
				Static.AddPrism(P, 30.f, 26.f, 8.f, 6, FLinearColor(0.08f, 0.1f, 0.12f));
				Static.AddBox(P + FVector(0.f, 0.f, 40.f), FVector(9.f, 9.f, 32.f), FLinearColor(0.16f, 0.18f, 0.22f));
				Static.AddBox(P + FVector(0.f, 0.f, 90.f), FVector(10.f, 30.f, 22.f), FLinearColor(0.05f, 0.2f, 0.08f));
				Static.AddBox(P + FVector(-10.5f, 0.f, 90.f), FVector(1.f, 25.f, 17.f), FLinearColor(0.25f, 1.f, 0.35f));
				Static.AddBox(P + FVector(-16.f, 0.f, 62.f), FVector(8.f, 20.f, 2.f), FLinearColor(0.3f, 0.32f, 0.36f));
				MakeLabel(TEXT("SAVE"), P + FVector(0.f, 0.f, 160.f), FColor(80, 255, 120), 30.f);
			}
			else if (C == 'B')
			{
				const FKQEnemyDef* Boss = DB.FindEnemy(Map.BossId);
				const FLinearColor BossColor = Boss ? Boss->Color : FLinearColor::Red;

				// Cercle d'invocation au sol
				Static.AddPrism(P + FVector(0.f, 0.f, 2.f), 72.f, 70.f, 3.f, 8, KQLowPoly::Shade(BossColor, 0.3f), 22.5f);
				Static.AddPrism(P + FVector(0.f, 0.f, 5.f), 52.f, 50.f, 1.f, 8, KQLowPoly::Shade(BossColor, 0.6f), 0.f);

				// Le boss : noyau facetté hérissé de pointes, un œil tourné vers la caméra
				FKQLowPolyMesh Monster;
				Monster.AddGem(FVector::ZeroVector, FVector(58.f, 58.f, 54.f), BossColor, 0.12f, Seed);
				for (int32 i = 0; i < 14; ++i)
				{
					const FVector Dir = FVector(KQLowPoly::Hash01(Seed, i, 81) - 0.5f, KQLowPoly::Hash01(Seed, i, 82) - 0.5f, KQLowPoly::Hash01(Seed, i, 83) * 0.9f - 0.2f).GetSafeNormal();
					if (Dir.IsNearlyZero() || Dir.X < -0.55f)
					{
						continue; // pas de pointe devant l'œil
					}
					const FTransform Saved = Monster.Transform;
					Monster.Transform = FTransform(FQuat::FindBetweenNormals(FVector::UpVector, Dir), Dir * 46.f) * Saved;
					Monster.AddPrism(FVector::ZeroVector, 12.f, 0.f, 34.f + KQLowPoly::Hash01(Seed, i, 84) * 20.f, 4, KQLowPoly::Shade(BossColor, 0.6f));
					Monster.Transform = Saved;
				}
				Monster.AddGem(FVector(-46.f, 0.f, 10.f), FVector(10.f, 20.f, 18.f), FLinearColor(1.f, 1.f, 0.95f));
				Monster.AddGem(FVector(-55.f, 0.f, 10.f), FVector(5.f, 8.f, 8.f), FLinearColor(0.6f, 0.f, 0.02f));
				Monster.AddBox(FVector(-50.f, 0.f, -22.f), FVector(4.f, 22.f, 3.5f), FLinearColor(0.05f, 0.01f, 0.02f));
				SpawnMesh(Monster, P + FVector(0.f, 0.f, 110.f), true);
				MakeLabel(Boss ? Boss->Name : TEXT("???"), P + FVector(0.f, 0.f, 235.f), FColor(255, 70, 70), 34.f);
			}
			else if (C >= '1' && C <= '9')
			{
				const int32 Index = C - '1';
				if (Map.Npcs.IsValidIndex(Index))
				{
					const FKQNpcDef& Npc = Map.Npcs[Index];
					AddNpc(Static, P, Npc);

					// Marqueur au-dessus des PNJ importants
					// "!" quête disponible, "?" quête à rendre, rien une fois les quêtes du PNJ terminées.
					FString Marker;
					FColor MarkerColor(255, 220, 60);
					if (Npc.Role == EKQNpcRole::Shop) { Marker = TEXT("$"); }
					else if (Npc.Role == EKQNpcRole::Healer) { Marker = TEXT("+"); }
					else if (Npc.Role == EKQNpcRole::QuestGiver)
					{
						Marker = GameMode->GetNpcQuestMarker(Npc);
						if (Marker == TEXT("?"))
						{
							MarkerColor = FColor(80, 255, 120);
						}
					}
					const float TopZ = Npc.Role == EKQNpcRole::Lore ? 225.f : 185.f;
					if (!Marker.IsEmpty())
					{
						MakeLabel(Marker, P + FVector(0.f, 0.f, TopZ + 48.f), MarkerColor, 48.f);
					}
					MakeLabel(Npc.Name, P + FVector(0.f, 0.f, TopZ), FColor::White, 24.f);
				}
			}
			else if (AKQGameMode::IsWarpTile(C))
			{
				// Téléporteur : socle hexagonal lumineux
				Static.AddPrism(P, 46.f, 42.f, 5.f, 6, FLinearColor(0.04f, 0.4f, 0.42f));
				Static.AddPrism(P + FVector(0.f, 0.f, 5.f), 30.f, 28.f, 2.f, 6, FLinearColor(0.15f, 1.f, 0.9f));
				if (!LabelledWarps.Contains(C))
				{
					LabelledWarps.Add(C);
					FKQLowPolyMesh Crystal;
					// Cristal en double pyramide
					Crystal.AddPrism(FVector(0.f, 0.f, 0.f), 11.f, 0.f, 20.f, 4, FLinearColor(0.3f, 1.f, 0.95f));
					Crystal.Transform = FTransform(FRotator(180.f, 0.f, 0.f), FVector::ZeroVector);
					Crystal.AddPrism(FVector(0.f, 0.f, 0.f), 11.f, 0.f, 16.f, 4, FLinearColor(0.1f, 0.75f, 0.8f));
					SpawnMesh(Crystal, P + FVector(0.f, 0.f, 62.f), true, 90.f);
					if (const FKQWarpDef* Warp = Map.FindWarp(C))
					{
						if (DB.Maps.IsValidIndex(Warp->TargetMap))
						{
							MakeLabel(FString::Printf(TEXT("> %s"), *DB.Maps[Warp->TargetMap].Name), P + FVector(0.f, 0.f, 110.f), FColor(60, 255, 230), 22.f);
						}
					}
				}
			}
		}
	}

	SpawnMesh(Static, FVector::ZeroVector);
}
