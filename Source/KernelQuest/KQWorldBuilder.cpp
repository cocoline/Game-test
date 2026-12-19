// Kernel Quest - construction procédurale du monde 3D à partir des cartes ASCII
#include "KQWorldBuilder.h"
#include "KQUtils.h"
#include "KQDatabase.h"
#include "KQGameMode.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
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
}

AKQWorldBuilder::AKQWorldBuilder()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	RootComponent = Root;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	CubeMesh = Cube.Object;
	CylinderMesh = Cylinder.Object;
	SphereMesh = Sphere.Object;
	ConeMesh = Cone.Object;
	BaseMaterial = Material.Object;
}

void AKQWorldBuilder::BeginPlay()
{
	Super::BeginPlay();
	SpawnLighting();
}

void AKQWorldBuilder::SpawnLighting()
{
	// Lumière principale (avec ombres)
	UDirectionalLightComponent* Sun = NewObject<UDirectionalLightComponent>(this, TEXT("Sun"));
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetupAttachment(Root);
	Sun->SetRelativeRotation(FRotator(-52.f, -35.f, 0.f));
	Sun->SetIntensity(5.f);
	Sun->SetLightColor(FLinearColor(0.85f, 0.92f, 1.f));
	Sun->RegisterComponent();

	// Lumière d'appoint (sans ombres) pour déboucher les zones sombres
	UDirectionalLightComponent* Fill = NewObject<UDirectionalLightComponent>(this, TEXT("Fill"));
	Fill->SetMobility(EComponentMobility::Movable);
	Fill->SetupAttachment(Root);
	Fill->SetRelativeRotation(FRotator(-35.f, 145.f, 0.f));
	Fill->SetIntensity(1.8f);
	Fill->SetLightColor(FLinearColor(0.6f, 0.7f, 1.f));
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
}

UMaterialInterface* AKQWorldBuilder::MakeMaterial(const FLinearColor& Color)
{
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMaterial, this);
	if (MID)
	{
		MID->SetVectorParameterValue(TEXT("Color"), Color);
	}
	return MID;
}

UInstancedStaticMeshComponent* AKQWorldBuilder::MakeInstanced(UStaticMesh* Mesh, const FLinearColor& Color)
{
	UInstancedStaticMeshComponent* ISM = NewObject<UInstancedStaticMeshComponent>(this);
	ISM->SetMobility(EComponentMobility::Movable);
	ISM->SetupAttachment(Root);
	ISM->SetStaticMesh(Mesh);
	ISM->SetMaterial(0, MakeMaterial(Color));
	ISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ISM->RegisterComponent();
	Spawned.Add(ISM);
	return ISM;
}

UStaticMeshComponent* AKQWorldBuilder::MakeMesh(UStaticMesh* Mesh, const FLinearColor& Color, const FVector& Location, const FVector& Scale, bool bFloat)
{
	UStaticMeshComponent* SMC = NewObject<UStaticMeshComponent>(this);
	SMC->SetMobility(EComponentMobility::Movable);
	SMC->SetupAttachment(Root);
	SMC->SetStaticMesh(Mesh);
	SMC->SetMaterial(0, MakeMaterial(Color));
	SMC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SMC->SetRelativeLocation(Location);
	SMC->SetRelativeScale3D(Scale);
	SMC->RegisterComponent();
	Spawned.Add(SMC);
	if (bFloat)
	{
		Floaters.Add(SMC);
		FloaterBase.Add(Location);
	}
	return SMC;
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

void AKQWorldBuilder::Build(const AKQGameMode* GameMode)
{
	Clear();
	if (!GameMode || !CubeMesh || !BaseMaterial)
	{
		return;
	}

	const FKQDatabase& DB = FKQDatabase::Get();
	const FKQMapDef& Map = GameMode->GetCurrentMap();
	const int32 Width = Map.Width();
	const int32 Height = Map.Height();

	// Socle sombre sous toute la carte
	const FVector Center = KQ::TileToWorld(FIntPoint(Width / 2, Height / 2));
	MakeMesh(CubeMesh, FLinearColor(0.01f, 0.012f, 0.02f), Center + FVector(0.f, 0.f, -60.f), FVector(Height + 30.f, Width + 30.f, 0.5f));

	UInstancedStaticMeshComponent* FloorA = MakeInstanced(CubeMesh, Map.FloorColor);
	UInstancedStaticMeshComponent* FloorB = MakeInstanced(CubeMesh, Map.AltFloorColor);
	UInstancedStaticMeshComponent* Encounter = MakeInstanced(CubeMesh, Map.EncounterColor);
	UInstancedStaticMeshComponent* Walls = MakeInstanced(CubeMesh, Map.WallColor);
	UInstancedStaticMeshComponent* WallCaps = MakeInstanced(CubeMesh, Map.ObstacleColor * 0.55f);
	UInstancedStaticMeshComponent* Water = MakeInstanced(CubeMesh, FLinearColor(0.f, 0.55f, 0.95f));
	UInstancedStaticMeshComponent* Obstacles = MakeInstanced(CylinderMesh, Map.ObstacleColor);
	UInstancedStaticMeshComponent* Warps = MakeInstanced(CubeMesh, FLinearColor(0.1f, 1.f, 0.9f));

	const float WallHeight = Map.WallHeight;
	TSet<TCHAR> LabelledWarps;

	for (int32 Y = 0; Y < Height; ++Y)
	{
		for (int32 X = 0; X < Width; ++X)
		{
			const TCHAR C = GameMode->GetTile(X, Y);
			const FVector P = KQ::TileToWorld(FIntPoint(X, Y));

			if (C == '#')
			{
				Walls->AddInstance(FTransform(FRotator::ZeroRotator, P + FVector(0.f, 0.f, WallHeight * 50.f), FVector(1.f, 1.f, WallHeight)));
				WallCaps->AddInstance(FTransform(FRotator::ZeroRotator, P + FVector(0.f, 0.f, WallHeight * 100.f + 2.f), FVector(1.02f, 1.02f, 0.04f)));
				continue;
			}
			if (C == '~')
			{
				Water->AddInstance(FTransform(FRotator::ZeroRotator, P + FVector(0.f, 0.f, -18.f), FVector(1.f, 1.f, 0.1f)));
				continue;
			}

			// Sol
			const FTransform FloorTransform(FRotator::ZeroRotator, P + FVector(0.f, 0.f, -5.f), FVector(0.98f, 0.98f, 0.1f));
			if (C == ',')
			{
				Encounter->AddInstance(FloorTransform);
			}
			else if ((X + Y) % 2 == 0)
			{
				FloorA->AddInstance(FloorTransform);
			}
			else
			{
				FloorB->AddInstance(FloorTransform);
			}

			if (C == 'T')
			{
				Obstacles->AddInstance(FTransform(FRotator::ZeroRotator, P + FVector(0.f, 0.f, 70.f), FVector(0.55f, 0.55f, 1.4f)));
			}
			else if (C == 'C')
			{
				MakeMesh(CubeMesh, FLinearColor(1.f, 0.75f, 0.1f), P + FVector(0.f, 0.f, 25.f), FVector(0.55f, 0.4f, 0.4f), true);
			}
			else if (C == 'S')
			{
				MakeMesh(CubeMesh, FLinearColor(0.05f, 0.25f, 0.08f), P + FVector(0.f, 0.f, 60.f), FVector(0.5f, 0.5f, 1.2f));
				MakeMesh(CubeMesh, FLinearColor(0.2f, 1.f, 0.3f), P + FVector(-26.f, 0.f, 85.f), FVector(0.04f, 0.4f, 0.35f));
				MakeLabel(TEXT("SAVE"), P + FVector(0.f, 0.f, 160.f), FColor(80, 255, 120), 30.f);
			}
			else if (C == 'B')
			{
				const FKQEnemyDef* Boss = DB.FindEnemy(Map.BossId);
				const FLinearColor BossColor = Boss ? Boss->Color : FLinearColor::Red;
				MakeMesh(ConeMesh, BossColor, P + FVector(0.f, 0.f, 95.f), FVector(1.3f, 1.3f, 1.9f), true);
				MakeMesh(SphereMesh, FLinearColor(1.f, 1.f, 1.f), P + FVector(-45.f, 0.f, 120.f), FVector(0.3f, 0.3f, 0.3f), true);
				MakeLabel(Boss ? Boss->Name : TEXT("???"), P + FVector(0.f, 0.f, 230.f), FColor(255, 70, 70), 34.f);
			}
			else if (C >= '1' && C <= '9')
			{
				const int32 Index = C - '1';
				if (Map.Npcs.IsValidIndex(Index))
				{
					const FKQNpcDef& Npc = Map.Npcs[Index];
					MakeMesh(CylinderMesh, Npc.Color, P + FVector(0.f, 0.f, 45.f), FVector(0.5f, 0.5f, 0.9f));
					MakeMesh(SphereMesh, Npc.Color * 1.2f, P + FVector(0.f, 0.f, 115.f), FVector(0.45f, 0.45f, 0.45f));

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
					if (!Marker.IsEmpty())
					{
						MakeLabel(Marker, P + FVector(0.f, 0.f, 215.f), MarkerColor, 48.f);
					}
					MakeLabel(Npc.Name, P + FVector(0.f, 0.f, 168.f), FColor::White, 24.f);
				}
			}
			else if (AKQGameMode::IsWarpTile(C))
			{
				Warps->AddInstance(FTransform(FRotator::ZeroRotator, P + FVector(0.f, 0.f, 4.f), FVector(0.9f, 0.9f, 0.06f)));
				if (!LabelledWarps.Contains(C))
				{
					LabelledWarps.Add(C);
					if (const FKQWarpDef* Warp = Map.FindWarp(C))
					{
						if (DB.Maps.IsValidIndex(Warp->TargetMap))
						{
							MakeLabel(FString::Printf(TEXT("> %s"), *DB.Maps[Warp->TargetMap].Name), P + FVector(0.f, 0.f, 90.f), FColor(60, 255, 230), 22.f);
						}
					}
				}
			}
		}
	}
}
