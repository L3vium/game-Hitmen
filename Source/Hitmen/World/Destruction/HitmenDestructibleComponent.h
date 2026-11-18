// Hitmen — destructible: a wall, a cover or a prop that blasts (and, for some, bullets) break, piece by piece

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "World/Destruction/HitmenDestructionTypes.h"
#include "HitmenDestructibleComponent.generated.h"

class UInstancedStaticMeshComponent;
class UNiagaraSystem;
class USoundBase;

/** One instance of one of the owner's instanced meshes. */
USTRUCT()
struct FHitmenBrokenPiece
{
	GENERATED_BODY()

	UPROPERTY()
	uint8 MeshIndex = 0;

	UPROPERTY()
	int32 Instance = INDEX_NONE;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHitmenDestructibleBroken, FVector, Location);

/**
 * Add it to any replicated actor that should break. An owner built from instanced meshes (a cover barrier, a wall of
 * blocks) breaks piece by piece: only the instances a blast reaches go; any other owner breaks whole (every mesh
 * hidden, collision off). Each piece throws dust, chunks and a sound on every machine (BreakFX, DebrisCount...).
 * Toggles: bDestructible here, and the category's switch in Project Settings -> Hitmen -> Destruction.
 */
UCLASS(ClassGroup=(Hitmen), meta=(BlueprintSpawnableComponent))
class HITMEN_API UHitmenDestructibleComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHitmenDestructibleComponent();

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** This piece can break now (its toggle, its category's switch, not broken yet). */
	UFUNCTION(BlueprintPure, Category="Hitmen|Destruction")
	bool CanBreak() const;

	/** Server: a blast at Origin; the pieces it reaches strongly enough break. */
	void ApplyBlast(const FVector& Origin, const FHitmenBlastDestruction& Blast);

	/** Server: breaks it all now. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Hitmen|Destruction")
	void BreakAll();

	UFUNCTION(BlueprintPure, Category="Hitmen|Destruction")
	bool IsBroken() const { return bBrokenWhole; }

	/** A piece is broken (instanced owners): every machine. */
	bool IsPieceBroken(int32 MeshIndex, int32 Instance) const;

	/** Every machine: something broke (after the pieces are gone). */
	UPROPERTY(BlueprintAssignable, Category="Hitmen|Destruction")
	FOnHitmenDestructibleBroken OnBroken;

	/** The owner's constructor: its kind, the blast strength it takes, the bullets it takes (0 = only blasts). */
	void InitDefaults(EHitmenDestructibleCategory InCategory, float InBreakDamage, float InBulletHealth)
	{
		Category = InCategory;
		BreakDamage = InBreakDamage;
		BulletHealth = InBulletHealth;
	}

	/** Cosmetic chunks thrown out of a box (local physics, no pawn collision), gone after Lifetime. */
	static void SpawnDebris(AActor* Owner, const FBox& Box, class UMaterialInterface* Material, int32 Count, float Lifetime, class UStaticMesh* Mesh = nullptr);

protected:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Destruction")
	EHitmenDestructibleCategory Category = EHitmenDestructibleCategory::Wall;

	/** This piece can break at all. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Destruction")
	bool bDestructible = true;

	/** A blast must reach a piece with this much of its strength (FHitmenBlastDestruction::Damage, falling off). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Destruction", meta=(ClampMin="0"))
	float BreakDamage = 40.f;

	/** Bullets break it after this much damage (crates, fences); 0 = only blasts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Destruction", meta=(ClampMin="0"))
	float BulletHealth = 0.f;

	/** Dust where a piece gives way (scaled to it), its sound (EHitmenSound::WallBreak when empty), its chunks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Destruction|Juice")
	TObjectPtr<UNiagaraSystem> BreakFX;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Destruction|Juice", meta=(ClampMin="0.01"))
	float BreakFXScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Destruction|Juice")
	TObjectPtr<USoundBase> BreakSound;

	/** Chunks per piece (or for the whole thing). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Destruction|Juice", meta=(ClampMin="0", ClampMax="40"))
	int32 DebrisCount = 6;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Destruction|Juice", meta=(ClampMin="0", Units="s"))
	float DebrisLifetime = 6.f;

	/** The chunk mesh (the engine cube when empty), in the piece's material. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hitmen|Destruction|Juice")
	TObjectPtr<class UStaticMesh> DebrisMesh;

	UFUNCTION(BlueprintImplementableEvent, Category="Hitmen|Juice")
	void Juice_OnBroken(FVector Location);

private:
	UPROPERTY(ReplicatedUsing=OnRep_Broken)
	TArray<FHitmenBrokenPiece> BrokenPieces;

	UPROPERTY(ReplicatedUsing=OnRep_Broken)
	bool bBrokenWhole = false;

	UFUNCTION()
	void OnRep_Broken();

	/** The owner's instanced meshes (pieces), found at BeginPlay. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> PieceMeshes;

	int32 AppliedPieces = 0;
	bool bAppliedWhole = false;
	bool bReceivedFirstState = false;
	float BulletDamageTaken = 0.f;

	/** Every machine: hides what broke since last time (with its juice unless it is the state a late joiner gets). */
	void ApplyBroken(bool bWithJuice);
	void PlayPieceJuice(const FBox& Box, class UMaterialInterface* Material) const;
	FBox GetPieceBox(int32 MeshIndex, int32 Instance) const;

	UFUNCTION()
	void HandleOwnerDamaged(AActor* DamagedActor, float Damage, const class UDamageType* DamageType, class AController* InstigatedBy, AActor* DamageCauser);
};
