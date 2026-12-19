// Kernel Quest - construction procédurale du monde 3D à partir des cartes ASCII
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KQWorldBuilder.generated.h"

class AKQGameMode;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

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

	/** Éléments animés (PNJ, boss, coffres...) : flottement léger. */
	UPROPERTY()
	TArray<TObjectPtr<USceneComponent>> Floaters;

	UPROPERTY()
	TObjectPtr<UStaticMesh> CubeMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> CylinderMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> SphereMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> ConeMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> BaseMaterial;

	TArray<FVector> FloaterBase;

	void SpawnLighting();
	void Clear();
	UInstancedStaticMeshComponent* MakeInstanced(UStaticMesh* Mesh, const FLinearColor& Color);
	UStaticMeshComponent* MakeMesh(UStaticMesh* Mesh, const FLinearColor& Color, const FVector& Location, const FVector& Scale, bool bFloat = false);
	void MakeLabel(const FString& Text, const FVector& Location, const FColor& Color, float Size = 26.f);
	UMaterialInterface* MakeMaterial(const FLinearColor& Color);
};
