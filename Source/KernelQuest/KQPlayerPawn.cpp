// Kernel Quest - pion du héros : déplacement case par case et caméra isométrique
#include "KQPlayerPawn.h"
#include "KQUtils.h"
#include "KQGameMode.h"
#include "KQTypes.h"
#include "Camera/CameraComponent.h"
#include "KQLowPoly.h"
#include "ProceduralMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/SpringArmComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** Durée d'un pas d'une case, en secondes. */
	constexpr float StepDuration = 0.16f;
}

AKQPlayerPawn::AKQPlayerPawn()
{
	PrimaryActorTick.bCanEverTick = true;

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	BaseMaterial = Material.Object;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Visual = CreateDefaultSubobject<USceneComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Root);

	Model = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Model"));
	Model->SetupAttachment(Visual);
	Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(Root);
	SpringArm->SetUsingAbsoluteRotation(true);
	SpringArm->SetRelativeRotation(FRotator(-55.f, 0.f, 0.f));
	SpringArm->TargetArmLength = 1500.f;
	SpringArm->bDoCollisionTest = false;
	SpringArm->bEnableCameraLag = true;
	SpringArm->CameraLagSpeed = 8.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
	Camera->SetFieldOfView(55.f);
}

void AKQPlayerPawn::BeginPlay()
{
	Super::BeginPlay();
	RebuildModel();
}

void AKQPlayerPawn::SetBodyColor(const FLinearColor& Color)
{
	BodyColor = Color;
	RebuildModel();
}

void AKQPlayerPawn::RebuildModel()
{
	if (!Model || !BaseMaterial)
	{
		return;
	}

	FKQCharacterStyle Style;
	Style.Body = BodyColor;
	Style.Legs = FLinearColor(0.1f, 0.11f, 0.18f);
	Style.Hair = FLinearColor(0.12f, 0.08f, 0.06f);
	Style.Accent = FLinearColor(0.1f, 1.f, 0.9f);
	Style.Headgear = EKQHeadgear::Hair;
	Style.bVisor = true;
	Style.bBackpack = true;

	FKQLowPolyMesh Mesh;
	// Anneau lumineux au sol : repère le héros d'un coup d'œil.
	Mesh.AddPrism(FVector(0.f, 0.f, 2.f), 38.f, 36.f, 2.f, 8, FLinearColor(0.85f, 0.95f, 1.f), 22.5f);
	Mesh.AddPrism(FVector(0.f, 0.f, 2.5f), 30.f, 30.f, 2.f, 8, FLinearColor(0.03f, 0.03f, 0.05f), 22.5f);
	Mesh.AddCharacter(FVector::ZeroVector, 0.f, Style, 1.15f);

	Materials.Reset();
	Mesh.Commit(Model, [this](const FLinearColor& Color) -> UMaterialInterface*
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		if (!MID)
		{
			return BaseMaterial;
		}
		MID->SetVectorParameterValue(TEXT("Color"), Color);
		Materials.Add(MID);
		return MID;
	});
}

void AKQPlayerPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bMoving)
	{
		MoveAlpha = FMath::Min(1.f, MoveAlpha + DeltaSeconds / StepDuration);
		FVector Location = FMath::Lerp(MoveFrom, MoveTo, MoveAlpha);
		Location.Z += FMath::Sin(MoveAlpha * PI) * 12.f; // petit saut
		SetActorLocation(Location);
		if (MoveAlpha >= 1.f)
		{
			bMoving = false;
			StepSide = -StepSide;
			SetActorLocation(MoveTo);
			if (AKQGameMode* GM = GetWorld()->GetAuthGameMode<AKQGameMode>())
			{
				GM->OnStepFinished();
			}
		}
	}

	// Rotation douce vers la direction du regard, dandinement pendant la marche
	CurrentYaw = FMath::RInterpTo(FRotator(0.f, CurrentYaw, 0.f), FRotator(0.f, TargetYaw, 0.f), DeltaSeconds, 18.f).Yaw;
	const float Waddle = bMoving ? FMath::Sin(MoveAlpha * PI) * 8.f * StepSide : 0.f;
	Visual->SetRelativeRotation(FRotator(0.f, CurrentYaw, Waddle));

	// Légère respiration au repos
	const float Breath = bMoving ? 0.f : FMath::Sin(GetWorld()->GetTimeSeconds() * 3.f) * 0.015f;
	Visual->SetRelativeScale3D(FVector(1.f, 1.f, 1.f + Breath));
}

void AKQPlayerPawn::MoveToTile(FIntPoint Tile)
{
	MoveFrom = GetActorLocation();
	MoveTo = KQ::TileToWorld(Tile);
	MoveAlpha = 0.f;
	bMoving = true;
}

void AKQPlayerPawn::TeleportToTile(FIntPoint Tile)
{
	bMoving = false;
	MoveAlpha = 1.f;
	MoveTo = KQ::TileToWorld(Tile);
	SetActorLocation(MoveTo);
}

void AKQPlayerPawn::SetFacing(FIntPoint Dir)
{
	// Haut de l'écran = +X monde, droite = +Y monde.
	if (Dir.Y < 0) { TargetYaw = 0.f; }
	else if (Dir.Y > 0) { TargetYaw = 180.f; }
	else if (Dir.X > 0) { TargetYaw = 90.f; }
	else if (Dir.X < 0) { TargetYaw = -90.f; }
}
