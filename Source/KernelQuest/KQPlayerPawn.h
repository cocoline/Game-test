// Kernel Quest - pion du héros : déplacement case par case et caméra isométrique
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "KQPlayerPawn.generated.h"

class UCameraComponent;
class USpringArmComponent;
class UStaticMeshComponent;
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

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Head;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Visor;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Halo;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USpringArmComponent> SpringArm;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BodyMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> HeadMaterial;

	FVector MoveFrom = FVector::ZeroVector;
	FVector MoveTo = FVector::ZeroVector;
	float MoveAlpha = 1.f;
	bool bMoving = false;
	float TargetYaw = 0.f;
};
