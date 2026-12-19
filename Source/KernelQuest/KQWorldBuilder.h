// Kernel Quest - construction procédurale du monde 3D (style low poly) à partir des cartes ASCII
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KQWorldBuilder.generated.h"

class AKQGameMode;
class FKQLowPolyMesh;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
struct FKQMapDef;
struct FKQNpcDef;

UCLASS()
class AKQWorldBuilder : public AActor
{
	GENERATED_BODY()

public:
	AKQWorldBuilder();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Détruit la carte courante et reconstruit celle du GameMode. */
	void Build(const AKQGameMode* GameMode);

private:
	UPROPERTY()
	TObjectPtr<USceneComponent> Root;

	UPROPERTY()
	TArray<TObjectPtr<UActorComponent>> Spawned;

	/** Éléments animés (boss, coffres, cristaux des téléporteurs) : flottement léger. */
	UPROPERTY()
	TArray<TObjectPtr<USceneComponent>> Floaters;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> BaseMaterial;

	/** Un matériau par couleur, réutilisé d'une carte à l'autre. */
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> MaterialCache;

	TMap<uint32, int32> MaterialIndexByColor;
	TArray<FVector> FloaterBase;
	TArray<float> FloaterSpin;

	void SpawnLighting();
	void Clear();
	UMaterialInterface* GetMaterial(const FLinearColor& Color);
	UProceduralMeshComponent* SpawnMesh(const FKQLowPolyMesh& Mesh, const FVector& Location, bool bFloat = false, float Spin = 0.f);
	void MakeLabel(const FString& Text, const FVector& Location, const FColor& Color, float Size = 26.f);

	// Éléments du décor
	void BuildIsland(FKQLowPolyMesh& Mesh, const FKQMapDef& Map, int32 MapIndex);
	void AddZoneProp(FKQLowPolyMesh& Mesh, const FVector& P, int32 MapIndex, const FKQMapDef& Map, int32 Seed, float Scale);
	void AddRock(FKQLowPolyMesh& Mesh, const FVector& P, const FLinearColor& Color, int32 Seed, float Size);
	void AddNpc(FKQLowPolyMesh& Mesh, const FVector& P, const FKQNpcDef& Npc);
};
