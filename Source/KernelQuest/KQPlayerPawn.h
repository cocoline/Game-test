// Kernel Quest - pion du héros : déplacement case par case et caméra isométrique
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "KQPlayerPawn.generated.h"

class UCameraComponent;
class USpringArmComponent;
class UProceduralMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

UCLASS()
class AKQPlayerPawn : public APawn
{
	GENERATED_BODY()

public:
	AKQPlayerPawn();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	void MoveToTile(FIntPoint Tile);
	void TeleportToTile(FIntPoint Tile);
	void SetFacing(FIntPoint Dir);
	void SetBodyColor(const FLinearColor& Color);
	bool IsMoving() const { return bMoving; }

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Root;

	/** Partie visible, orientée selon la direction du regard. */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Visual;

	/** Modèle low poly du héros (reconstruit quand la couleur de classe change). */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProceduralMeshComponent> Model;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USpringArmComponent> SpringArm;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> BaseMaterial;

	/** Matériaux du modèle, un par couleur. */
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;

	FLinearColor BodyColor = FLinearColor(0.15f, 0.55f, 1.f);
	void RebuildModel();

	FVector MoveFrom = FVector::ZeroVector;
	FVector MoveTo = FVector::ZeroVector;
	float MoveAlpha = 1.f;
	bool bMoving = false;
	float TargetYaw = 0.f;
	float CurrentYaw = 0.f;
	/** Alterne le sens du dandinement à chaque pas. */
	float StepSide = 1.f;
};
