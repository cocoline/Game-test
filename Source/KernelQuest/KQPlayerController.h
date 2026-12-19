// Kernel Quest - contrôleur : clavier (AZERTY et QWERTY) et manette
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "KQTypes.h"
#include "KQPlayerController.generated.h"

class AKQGameMode;

UCLASS()
class AKQPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AKQPlayerController();

	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;

private:
	FIntPoint LastHeldDir = FIntPoint::ZeroValue;

	AKQGameMode* GetKQGameMode() const;
	void Send(EKQInput Input);
	FIntPoint ReadHeldDirection() const;

	void OnUp() { Send(EKQInput::Up); }
	void OnDown() { Send(EKQInput::Down); }
	void OnLeft() { Send(EKQInput::Left); }
	void OnRight() { Send(EKQInput::Right); }
	void OnConfirm() { Send(EKQInput::Confirm); }
	void OnCancel() { Send(EKQInput::Cancel); }
	void OnMenu() { Send(EKQInput::Menu); }
};
