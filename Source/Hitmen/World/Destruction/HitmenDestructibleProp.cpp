// Hitmen — destructible prop

#include "World/Destruction/HitmenDestructibleProp.h"
#include "World/Destruction/HitmenDestructibleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

AHitmenDestructibleProp::AHitmenDestructibleProp()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded())
	{
		Mesh->SetStaticMesh(Cube.Object);
	}
	// A prop: blasts break it, and bullets too (the Blueprint sets how many).
	Destructible = CreateDefaultSubobject<UHitmenDestructibleComponent>(TEXT("Destructible"));
	Destructible->InitDefaults(EHitmenDestructibleCategory::Prop, 25.f, 60.f);
}
