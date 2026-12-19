// Kernel Quest - pion du héros : déplacement case par case et caméra isométrique
#include "KQPlayerPawn.h"
#include "KQUtils.h"
#include "KQGameMode.h"
#include "KQTypes.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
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

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Visual = CreateDefaultSubobject<USceneComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Root);

	auto SetupMesh = [&](UStaticMeshComponent* Mesh, UStaticMesh* Asset, const FVector& Location, const FVector& Scale)
	{
		Mesh->SetupAttachment(Visual);
		Mesh->SetStaticMesh(Asset);
		Mesh->SetRelativeLocation(Location);
		Mesh->SetRelativeScale3D(Scale);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (Material.Object)
		{
			Mesh->SetMaterial(0, Material.Object);
		}
	};

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	SetupMesh(Body, Cylinder.Object, FVector(0.f, 0.f, 40.f), FVector(0.55f, 0.55f, 0.8f));

	Head = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Head"));
	SetupMesh(Head, Sphere.Object, FVector(0.f, 0.f, 105.f), FVector(0.5f, 0.5f, 0.5f));

	// La visière indique la direction du regard (+X local).
	Visor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visor"));
	SetupMesh(Visor, Cube.Object, FVector(22.f, 0.f, 108.f), FVector(0.12f, 0.36f, 0.12f));

	Halo = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Halo"));
	SetupMesh(Halo, Cylinder.Object, FVector(0.f, 0.f, 2.f), FVector(0.85f, 0.85f, 0.02f));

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

	BodyMaterial = Body->CreateDynamicMaterialInstance(0);
	HeadMaterial = Head->CreateDynamicMaterialInstance(0);
	if (UMaterialInstanceDynamic* VisorMaterial = Visor->CreateDynamicMaterialInstance(0))
	{
		VisorMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.1f, 1.f, 0.9f));
	}
	if (UMaterialInstanceDynamic* HaloMaterial = Halo->CreateDynamicMaterialInstance(0))
	{
		HaloMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 1.f, 1.f));
	}
	SetBodyColor(FLinearColor(0.15f, 0.55f, 1.f));
}

void AKQPlayerPawn::SetBodyColor(const FLinearColor& Color)
{
	if (BodyMaterial)
	{
		BodyMaterial->SetVectorParameterValue(TEXT("Color"), Color);
	}
	if (HeadMaterial)
	{
		HeadMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.95f, 0.85f, 0.75f));
	}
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
			SetActorLocation(MoveTo);
			if (AKQGameMode* GM = GetWorld()->GetAuthGameMode<AKQGameMode>())
			{
				GM->OnStepFinished();
			}
		}
	}

	// Rotation douce vers la direction du regard
	const FRotator Current = Visual->GetRelativeRotation();
	const FRotator Wanted(0.f, TargetYaw, 0.f);
	Visual->SetRelativeRotation(FMath::RInterpTo(Current, Wanted, DeltaSeconds, 18.f));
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
