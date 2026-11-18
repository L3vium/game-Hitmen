// Hitmen — editor tools exposed to Python / the MCP: lay out Blueprint graphs by the project
// convention (named graphs, colour-coded comment boxes, one stub per Juice_On… hook)

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "HitmenBlueprintGraphTools.generated.h"

class UBlueprint;
class UEdGraph;
class UEdGraphNode_Comment;

/** Kinds of graph blocks and their comment colours (docs/Conventions.md). */
UENUM(BlueprintType)
enum class EHitmenGraphBlock : uint8
{
	Init,
	Input,
	Gameplay,
	UI,
	Juice,
	Network,
	Debug
};

UCLASS()
class HITMENEDITOR_API UHitmenBlueprintGraphTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Lays out a Blueprint by docs/Conventions.md:
	 * - a "Juice" graph with an override event for every Juice_On… BlueprintImplementableEvent of
	 *   its parent classes, inside a purple comment box (cosmetic only);
	 * - for actors, an "Init" graph with BeginPlay inside a green comment box, replacing the
	 *   greyed default BeginPlay / ActorBeginOverlap / Tick ghost nodes of the EventGraph.
	 * Idempotent: events already overridden anywhere are left where they are.
	 * @return Number of Juice events added, or -1 when the Blueprint is invalid.
	 */
	UFUNCTION(BlueprintCallable, Category="Hitmen|Editor")
	static int32 LayOutConventionGraphs(UBlueprint* Blueprint, bool bCompile = true);

	/** Returns the ubergraph page named GraphName, creating it when missing. */
	UFUNCTION(BlueprintCallable, Category="Hitmen|Editor")
	static UEdGraph* FindOrAddGraph(UBlueprint* Blueprint, FName GraphName);

	/** Adds a coloured comment box (project colour code) to a graph of the Blueprint. */
	UFUNCTION(BlueprintCallable, Category="Hitmen|Editor")
	static UEdGraphNode_Comment* AddCommentBox(UBlueprint* Blueprint, FName GraphName, const FString& Text, FLinearColor Color, FVector2D Position, FVector2D Size);

	/** The comment colour of a block kind (docs/Conventions.md). */
	UFUNCTION(BlueprintPure, Category="Hitmen|Editor")
	static FLinearColor GetBlockColor(EHitmenGraphBlock Block);

	/**
	 * Wraps every event chain that is not inside a comment box (an event, the nodes its execution reaches and the pure
	 * nodes feeding them) in a comment sized to it, coloured by kind: Juice_On... events Juice, BeginPlay / Construct
	 * Init, input events Input, replicated events and OnRep_ Network, widgets UI, "Debug" graphs or events Debug, the
	 * rest Gameplay. Returns the boxes added (-1: invalid Blueprint).
	 */
	UFUNCTION(BlueprintCallable, Category="Hitmen|Editor")
	static int32 CommentEventChains(UBlueprint* Blueprint, bool bCompile = true);

	/** LayOutConventionGraphs then CommentEventChains, compiled once. */
	UFUNCTION(BlueprintCallable, Category="Hitmen|Editor")
	static int32 OrganizeBlueprint(UBlueprint* Blueprint);

	/**
	 * What a Blueprint breaks of docs/Conventions.md (empty: nothing): its prefix, an Event Tick in use, casts to a game
	 * mode outside game modes, nodes outside comment boxes, comment colours off the palette, delegate binds outside the
	 * Init graph (actors), widgets reaching gameplay actors (casts, Get All Actors Of Class), a missing Juice graph.
	 */
	UFUNCTION(BlueprintCallable, Category="Hitmen|Editor")
	static TArray<FString> AuditBlueprint(UBlueprint* Blueprint);

	/** Colours of docs/Conventions.md. */
	static const FLinearColor InitColor;
	static const FLinearColor InputColor;
	static const FLinearColor GameplayColor;
	static const FLinearColor UIColor;
	static const FLinearColor JuiceColor;
	static const FLinearColor NetworkColor;
	static const FLinearColor DebugColor;
};
