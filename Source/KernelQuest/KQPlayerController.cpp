// Kernel Quest - contrôleur : clavier (AZERTY et QWERTY) et manette
#include "KQPlayerController.h"
#include "KQGameMode.h"
#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"

AKQPlayerController::AKQPlayerController()
{
	bShowMouseCursor = false;
}

void AKQPlayerController::BeginPlay()
{
	Super::BeginPlay();
	SetInputMode(FInputModeGameOnly());
}

void AKQPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	check(InputComponent);

	// Navigation (menus, combats) : un événement par appui.
	const TArray<FKey> UpKeys = { EKeys::Up, EKeys::Z, EKeys::W, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up };
	const TArray<FKey> DownKeys = { EKeys::Down, EKeys::S, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down };
	const TArray<FKey> LeftKeys = { EKeys::Left, EKeys::Q, EKeys::A, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_LeftStick_Left };
	const TArray<FKey> RightKeys = { EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_LeftStick_Right };
	const TArray<FKey> ConfirmKeys = { EKeys::Enter, EKeys::SpaceBar, EKeys::E, EKeys::Gamepad_FaceButton_Bottom };
	const TArray<FKey> CancelKeys = { EKeys::Escape, EKeys::BackSpace, EKeys::Gamepad_FaceButton_Right };
	const TArray<FKey> MenuKeys = { EKeys::Tab, EKeys::I, EKeys::M, EKeys::Gamepad_Special_Right };

	for (const FKey& Key : UpKeys) { InputComponent->BindKey(Key, IE_Pressed, this, &AKQPlayerController::OnUp); }
	for (const FKey& Key : DownKeys) { InputComponent->BindKey(Key, IE_Pressed, this, &AKQPlayerController::OnDown); }
	for (const FKey& Key : LeftKeys) { InputComponent->BindKey(Key, IE_Pressed, this, &AKQPlayerController::OnLeft); }
	for (const FKey& Key : RightKeys) { InputComponent->BindKey(Key, IE_Pressed, this, &AKQPlayerController::OnRight); }
	for (const FKey& Key : ConfirmKeys) { InputComponent->BindKey(Key, IE_Pressed, this, &AKQPlayerController::OnConfirm); }
	for (const FKey& Key : CancelKeys) { InputComponent->BindKey(Key, IE_Pressed, this, &AKQPlayerController::OnCancel); }
	for (const FKey& Key : MenuKeys) { InputComponent->BindKey(Key, IE_Pressed, this, &AKQPlayerController::OnMenu); }
}

AKQGameMode* AKQPlayerController::GetKQGameMode() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetAuthGameMode<AKQGameMode>() : nullptr;
}

void AKQPlayerController::Send(EKQInput Input)
{
	AKQGameMode* GM = GetKQGameMode();
	if (!GM)
	{
		return;
	}
	// En exploration, les directions sont gérées en continu par PlayerTick.
	const bool bDirection = Input == EKQInput::Up || Input == EKQInput::Down || Input == EKQInput::Left || Input == EKQInput::Right;
	if (bDirection && GM->State == EKQGameState::Exploration)
	{
		return;
	}
	GM->HandleInput(Input);
}

FIntPoint AKQPlayerController::ReadHeldDirection() const
{
	auto Down = [this](const TArray<FKey>& Keys)
	{
		for (const FKey& Key : Keys)
		{
			if (IsInputKeyDown(Key))
			{
				return true;
			}
		}
		return false;
	};

	if (Down({ EKeys::Up, EKeys::Z, EKeys::W, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up })) { return FIntPoint(0, -1); }
	if (Down({ EKeys::Down, EKeys::S, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down })) { return FIntPoint(0, 1); }
	if (Down({ EKeys::Left, EKeys::Q, EKeys::A, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_LeftStick_Left })) { return FIntPoint(-1, 0); }
	if (Down({ EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_LeftStick_Right })) { return FIntPoint(1, 0); }
	return FIntPoint::ZeroValue;
}

void AKQPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	AKQGameMode* GM = GetKQGameMode();
	const FIntPoint Dir = ReadHeldDirection();
	if (GM && GM->State == EKQGameState::Exploration && Dir != FIntPoint::ZeroValue)
	{
		GM->TryMove(Dir, Dir != LastHeldDir);
	}
	LastHeldDir = Dir;
}
