// Hitmen — Blueprint graph layout tools

#include "HitmenBlueprintGraphTools.h"
#include "Engine/Blueprint.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphNode_Comment.h"
#include "EdGraphSchema_K2.h"
#include "K2Node_Event.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameModeBase.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_DynamicCast.h"
#include "K2Node_CallFunction.h"
#include "K2Node_AddDelegate.h"
#include "K2Node_AssignDelegate.h"
#include "K2Node_Knot.h"
#include "K2Node_Tunnel.h"
#include "K2Node_FunctionEntry.h"
#include "K2Node_FunctionResult.h"
#include "WidgetBlueprint.h"
#include "Animation/AnimBlueprint.h"
#include "Blueprint/UserWidget.h"
#include "Kismet/GameplayStatics.h"

const FLinearColor UHitmenBlueprintGraphTools::InitColor(0.15f, 0.55f, 0.20f);
const FLinearColor UHitmenBlueprintGraphTools::InputColor(0.70f, 0.15f, 0.15f);
const FLinearColor UHitmenBlueprintGraphTools::GameplayColor(0.15f, 0.35f, 0.75f);
const FLinearColor UHitmenBlueprintGraphTools::UIColor(0.85f, 0.45f, 0.10f);
const FLinearColor UHitmenBlueprintGraphTools::JuiceColor(0.55f, 0.20f, 0.70f);
const FLinearColor UHitmenBlueprintGraphTools::NetworkColor(0.10f, 0.60f, 0.65f);
const FLinearColor UHitmenBlueprintGraphTools::DebugColor(0.35f, 0.35f, 0.35f);

namespace HitmenGraphLayout
{
	const FName JuiceGraph(TEXT("Juice"));
	const FName InitGraph(TEXT("Init"));
	const TCHAR* JuicePrefix = TEXT("Juice_On");
	constexpr int32 EventSpacingY = 180;
	constexpr int32 CommentPadding = 60;
	constexpr int32 CommentWidth = 520;

	UK2Node_Event* AddOverrideEvent(UEdGraph* Graph, UFunction* Function, int32 PosX, int32 PosY)
	{
		UClass* OwnerClass = Function->GetOwnerClass();
		UK2Node_Event* EventNode = NewObject<UK2Node_Event>(Graph);
		EventNode->EventReference.SetExternalMember(Function->GetFName(), OwnerClass);
		EventNode->bOverrideFunction = true;
		EventNode->CreateNewGuid();
		EventNode->PostPlacedNewNode();
		EventNode->NodePosX = PosX;
		EventNode->NodePosY = PosY;
		EventNode->AllocateDefaultPins();
		Graph->AddNode(EventNode, /*bFromUI*/ false, /*bSelectNewNode*/ false);
		return EventNode;
	}

	/** Greyed default nodes Unreal places in a new EventGraph (BeginPlay, ActorBeginOverlap, Tick). */
	void RemoveGhostDefaultEvents(UBlueprint* Blueprint)
	{
		for (UEdGraph* Graph : Blueprint->UbergraphPages)
		{
			TArray<UEdGraphNode*> Ghosts;
			for (UEdGraphNode* Node : Graph->Nodes)
			{
				if (UK2Node_Event* Event = Cast<UK2Node_Event>(Node); Event && Event->IsAutomaticallyPlacedGhostNode())
				{
					Ghosts.Add(Event);
				}
			}
			for (UEdGraphNode* Ghost : Ghosts)
			{
				FBlueprintEditorUtils::RemoveNode(Blueprint, Ghost, /*bDontRecompile*/ true);
			}
		}
	}
}

UEdGraph* UHitmenBlueprintGraphTools::FindOrAddGraph(UBlueprint* Blueprint, FName GraphName)
{
	if (!Blueprint)
	{
		return nullptr;
	}
	for (UEdGraph* Graph : Blueprint->UbergraphPages)
	{
		if (Graph && Graph->GetFName() == GraphName)
		{
			return Graph;
		}
	}
	UEdGraph* Graph = FBlueprintEditorUtils::CreateNewGraph(Blueprint, GraphName, UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
	FBlueprintEditorUtils::AddUbergraphPage(Blueprint, Graph);
	return Graph;
}

UEdGraphNode_Comment* UHitmenBlueprintGraphTools::AddCommentBox(UBlueprint* Blueprint, FName GraphName, const FString& Text, FLinearColor Color, FVector2D Position, FVector2D Size)
{
	UEdGraph* Graph = FindOrAddGraph(Blueprint, GraphName);
	if (!Graph)
	{
		return nullptr;
	}
	UEdGraphNode_Comment* Comment = NewObject<UEdGraphNode_Comment>(Graph);
	// PostPlacedNewNode applies the editor's defaults (white "Comment"): ours go after it.
	Comment->CreateNewGuid();
	Comment->PostPlacedNewNode();
	Comment->NodeComment = Text;
	Comment->CommentColor = Color;
	Comment->NodePosX = FMath::RoundToInt(Position.X);
	Comment->NodePosY = FMath::RoundToInt(Position.Y);
	Comment->NodeWidth = FMath::RoundToInt(Size.X);
	Comment->NodeHeight = FMath::RoundToInt(Size.Y);
	Comment->bCommentBubbleVisible = false;
	Graph->AddNode(Comment, false, false);
	FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
	return Comment;
}

int32 UHitmenBlueprintGraphTools::LayOutConventionGraphs(UBlueprint* Blueprint, bool bCompile)
{
	using namespace HitmenGraphLayout;
	if (!Blueprint || !Blueprint->ParentClass)
	{
		return -1;
	}

	// A Blueprint child of another Blueprint inherits its parent's Juice / Init graphs: stubs here
	// would silently replace the parent's juice (and an empty BeginPlay would skip the parent's).
	if (!Blueprint->ParentClass->HasAnyClassFlags(CLASS_Native))
	{
		bool bRemoved = false;
		for (const FName GraphName : { JuiceGraph, InitGraph })
		{
			for (UEdGraph* Graph : TArray<UEdGraph*>(Blueprint->UbergraphPages))
			{
				if (Graph && Graph->GetFName() == GraphName)
				{
					FBlueprintEditorUtils::RemoveGraph(Blueprint, Graph, EGraphRemoveFlags::Recompile);
					bRemoved = true;
				}
			}
		}
		if (bRemoved && bCompile)
		{
			FKismetEditorUtilities::CompileBlueprint(Blueprint);
		}
		return 0;
	}

	// Juice hooks declared by the native parents, in declaration order (most derived last).
	TArray<UFunction*> JuiceEvents;
	TSet<FName> Seen;
	for (TFieldIterator<UFunction> It(Blueprint->ParentClass, EFieldIteratorFlags::IncludeSuper); It; ++It)
	{
		UFunction* Function = *It;
		bool bAlreadySeen = false;
		Seen.Add(Function->GetFName(), &bAlreadySeen);
		if (!bAlreadySeen && Function->GetOwnerClass()->HasAnyClassFlags(CLASS_Native)
			&& Function->HasAnyFunctionFlags(FUNC_BlueprintEvent) && !Function->HasAnyFunctionFlags(FUNC_Native)
			&& Function->GetName().StartsWith(JuicePrefix)
			&& !FBlueprintEditorUtils::FindOverrideForFunction(Blueprint, Function->GetOwnerClass(), Function->GetFName()))
		{
			JuiceEvents.AddUnique(Function);
		}
	}

	int32 Added = 0;
	if (JuiceEvents.Num() > 0)
	{
		UEdGraph* Juice = FindOrAddGraph(Blueprint, JuiceGraph);
		// New stubs go below whatever the graph already holds.
		int32 StartY = 0;
		for (const UEdGraphNode* Node : Juice->Nodes)
		{
			StartY = FMath::Max(StartY, Node->NodePosY + EventSpacingY);
		}
		for (int32 Index = 0; Index < JuiceEvents.Num(); ++Index)
		{
			AddOverrideEvent(Juice, JuiceEvents[Index], 0, StartY + Index * EventSpacingY);
			++Added;
		}
		AddCommentBox(Blueprint, JuiceGraph,
			TEXT("JUICE - cosmetic only (VFX, SFX, camera shake, UI feedback). Runs on every machine that sees the event; never put gameplay here."),
			JuiceColor, FVector2D(-CommentPadding, StartY - CommentPadding - 40),
			FVector2D(CommentWidth, JuiceEvents.Num() * EventSpacingY + CommentPadding * 2));
	}

	// Actors: an Init graph with BeginPlay instead of the greyed defaults in the EventGraph.
	if (Blueprint->ParentClass->IsChildOf(AActor::StaticClass()))
	{
		RemoveGhostDefaultEvents(Blueprint);
		UFunction* BeginPlay = AActor::StaticClass()->FindFunctionByName(FName(TEXT("ReceiveBeginPlay")));
		if (BeginPlay && !FBlueprintEditorUtils::FindOverrideForFunction(Blueprint, AActor::StaticClass(), BeginPlay->GetFName()))
		{
			UEdGraph* Init = FindOrAddGraph(Blueprint, InitGraph);
			AddOverrideEvent(Init, BeginPlay, 0, 0);
			AddCommentBox(Blueprint, InitGraph,
				TEXT("INIT - BeginPlay: bind delegates here with Create Event (C++ already binds its own at BeginPlay)."),
				InitColor, FVector2D(-CommentPadding, -CommentPadding - 40), FVector2D(CommentWidth, EventSpacingY + CommentPadding * 2));
		}
	}

	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	if (bCompile)
	{
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
	}
	return Added;
}

namespace HitmenGraphLayout
{
	/** A node's box: its size when the editor has measured it, else an estimate from its pins. */
	FBox2D NodeBox(const UEdGraphNode* Node)
	{
		int32 Inputs = 0;
		int32 Outputs = 0;
		for (const UEdGraphPin* Pin : Node->Pins)
		{
			if (Pin && !Pin->bHidden)
			{
				(Pin->Direction == EGPD_Input ? Inputs : Outputs)++;
			}
		}
		const float Width = Node->NodeWidth > 0 ? Node->NodeWidth : 260.f;
		const float Height = Node->NodeHeight > 0 ? Node->NodeHeight : 48.f + 26.f * FMath::Max(Inputs, Outputs);
		return FBox2D(FVector2D(Node->NodePosX, Node->NodePosY), FVector2D(Node->NodePosX + Width, Node->NodePosY + Height));
	}

	bool IsInsideComment(const UEdGraphNode* Node, const TArray<UEdGraphNode_Comment*>& Comments)
	{
		const FBox2D Box = NodeBox(Node);
		const FVector2D Corner(Node->NodePosX, Node->NodePosY);
		for (const UEdGraphNode_Comment* Comment : Comments)
		{
			const FBox2D Area(FVector2D(Comment->NodePosX, Comment->NodePosY), FVector2D(Comment->NodePosX + Comment->NodeWidth, Comment->NodePosY + Comment->NodeHeight));
			if (Area.IsInside(Corner) || Area.Intersect(Box))
			{
				return true;
			}
		}
		return false;
	}

	/** Nodes that start a chain: events (no execution coming in, execution going out). */
	bool IsChainStart(const UEdGraphNode* Node)
	{
		if (Cast<UEdGraphNode_Comment>(Node) || Cast<UK2Node_Knot>(Node))
		{
			return false;
		}
		if (Node->IsA<UK2Node_Event>())
		{
			return true;
		}
		bool bExecIn = false;
		bool bExecOut = false;
		for (const UEdGraphPin* Pin : Node->Pins)
		{
			if (Pin && Pin->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec)
			{
				(Pin->Direction == EGPD_Input ? bExecIn : bExecOut) = true;
			}
		}
		return bExecOut && !bExecIn;
	}

	/** The event, everything its execution reaches, and the pure nodes feeding those. */
	TArray<UEdGraphNode*> CollectChain(UEdGraphNode* Start)
	{
		TArray<UEdGraphNode*> Chain;
		TArray<UEdGraphNode*> Stack = { Start };
		while (Stack.Num() > 0)
		{
			UEdGraphNode* Node = Stack.Pop();
			if (!Node || Chain.Contains(Node))
			{
				continue;
			}
			Chain.Add(Node);
			for (const UEdGraphPin* Pin : Node->Pins)
			{
				if (!Pin)
				{
					continue;
				}
				const bool bExec = Pin->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec;
				for (const UEdGraphPin* Linked : Pin->LinkedTo)
				{
					UEdGraphNode* Other = Linked ? Linked->GetOwningNode() : nullptr;
					if (!Other)
					{
						continue;
					}
					// Execution onwards, data from nodes without execution pins (pure) or knots.
					const bool bOtherHasExec = Other->Pins.ContainsByPredicate([](const UEdGraphPin* P) { return P && P->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec; });
					if ((bExec && Pin->Direction == EGPD_Output) || (!bExec && Pin->Direction == EGPD_Input && (!bOtherHasExec || Other->IsA<UK2Node_Knot>())))
					{
						Stack.Add(Other);
					}
				}
			}
		}
		return Chain;
	}

	FString EventName(const UEdGraphNode* Node)
	{
		if (const UK2Node_CustomEvent* Custom = Cast<UK2Node_CustomEvent>(Node))
		{
			return Custom->CustomFunctionName.ToString();
		}
		if (const UK2Node_Event* Event = Cast<UK2Node_Event>(Node))
		{
			return Event->EventReference.GetMemberName().ToString();
		}
		return Node->GetNodeTitle(ENodeTitleType::ListView).ToString();
	}

	EHitmenGraphBlock Classify(const UBlueprint* Blueprint, const UEdGraph* Graph, const UEdGraphNode* Start)
	{
		const FString Name = EventName(Start);
		const FString GraphName = Graph->GetName();
		if (Name.StartsWith(TEXT("Juice_On")) || GraphName == TEXT("Juice"))
		{
			return EHitmenGraphBlock::Juice;
		}
		if (GraphName.Contains(TEXT("Debug")) || Name.Contains(TEXT("Debug")))
		{
			return EHitmenGraphBlock::Debug;
		}
		if (const UK2Node_CustomEvent* Custom = Cast<UK2Node_CustomEvent>(Start); (Custom && Custom->GetNetFlags() != 0) || Name.StartsWith(TEXT("OnRep_")))
		{
			return EHitmenGraphBlock::Network;
		}
		const FString Class = Start->GetClass()->GetName();
		if (Class.Contains(TEXT("InputAction")) || Class.Contains(TEXT("InputKey")) || Class.Contains(TEXT("InputAxis")))
		{
			return EHitmenGraphBlock::Input;
		}
		if (Name == TEXT("ReceiveBeginPlay") || Name == TEXT("UserConstructionScript") || Name == TEXT("Construct") || Name == TEXT("PreConstruct")
			|| Name == TEXT("OnInitialized") || Name == TEXT("BlueprintInitializeAnimation") || GraphName == TEXT("Init"))
		{
			return EHitmenGraphBlock::Init;
		}
		if (Blueprint->IsA<UWidgetBlueprint>() || GraphName == TEXT("UI"))
		{
			return EHitmenGraphBlock::UI;
		}
		return EHitmenGraphBlock::Gameplay;
	}

	void GatherGraphs(UBlueprint* Blueprint, TArray<UEdGraph*>& Out)
	{
		Out.Append(Blueprint->UbergraphPages);
		Out.Append(Blueprint->FunctionGraphs);
		Out.Append(Blueprint->MacroGraphs);
	}
}

FLinearColor UHitmenBlueprintGraphTools::GetBlockColor(EHitmenGraphBlock Block)
{
	switch (Block)
	{
	case EHitmenGraphBlock::Init: return InitColor;
	case EHitmenGraphBlock::Input: return InputColor;
	case EHitmenGraphBlock::UI: return UIColor;
	case EHitmenGraphBlock::Juice: return JuiceColor;
	case EHitmenGraphBlock::Network: return NetworkColor;
	case EHitmenGraphBlock::Debug: return DebugColor;
	default: return GameplayColor;
	}
}

int32 UHitmenBlueprintGraphTools::CommentEventChains(UBlueprint* Blueprint, bool bCompile)
{
	using namespace HitmenGraphLayout;
	if (!Blueprint)
	{
		return -1;
	}
	int32 Added = 0;
	for (UEdGraph* Graph : Blueprint->UbergraphPages)
	{
		if (!Graph)
		{
			continue;
		}
		TArray<UEdGraphNode_Comment*> Comments;
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			if (UEdGraphNode_Comment* Comment = Cast<UEdGraphNode_Comment>(Node))
			{
				Comments.Add(Comment);
			}
		}
		const TArray<UEdGraphNode*> Nodes = Graph->Nodes;
		for (UEdGraphNode* Node : Nodes)
		{
			if (!Node || !IsChainStart(Node))
			{
				continue;
			}
			const TArray<UEdGraphNode*> Chain = CollectChain(Node);
			if (!Chain.ContainsByPredicate([&](const UEdGraphNode* Member) { return !IsInsideComment(Member, Comments); }))
			{
				continue;
			}
			FBox2D Bounds(ForceInit);
			for (const UEdGraphNode* Member : Chain)
			{
				Bounds += NodeBox(Member);
			}
			const EHitmenGraphBlock Block = Classify(Blueprint, Graph, Node);
			UEdGraphNode_Comment* Comment = NewObject<UEdGraphNode_Comment>(Graph);
			Comment->CreateNewGuid();
			Comment->PostPlacedNewNode();
			Comment->NodeComment = Node->GetNodeTitle(ENodeTitleType::ListView).ToString();
			Comment->CommentColor = GetBlockColor(Block);
			Comment->NodePosX = FMath::RoundToInt(Bounds.Min.X) - CommentPadding;
			Comment->NodePosY = FMath::RoundToInt(Bounds.Min.Y) - CommentPadding - 40;
			Comment->NodeWidth = FMath::RoundToInt(Bounds.GetSize().X) + CommentPadding * 2;
			Comment->NodeHeight = FMath::RoundToInt(Bounds.GetSize().Y) + CommentPadding * 2 + 40;
			Comment->bCommentBubbleVisible = false;
			Graph->AddNode(Comment, false, false);
			Comments.Add(Comment);
			++Added;
		}
		// Whatever no event reaches (leftovers, half-wired nodes): a grey box each, to wire up or delete.
		for (UEdGraphNode* Node : Nodes)
		{
			const bool bStructural = !Node || Cast<UEdGraphNode_Comment>(Node) || Node->IsA<UK2Node_Knot>() || Node->IsA<UK2Node_Tunnel>()
				|| Node->IsA<UK2Node_FunctionEntry>() || Node->IsA<UK2Node_FunctionResult>();
			if (bStructural || IsInsideComment(Node, Comments))
			{
				continue;
			}
			const FBox2D Box = NodeBox(Node);
			UEdGraphNode_Comment* Comment = NewObject<UEdGraphNode_Comment>(Graph);
			Comment->CreateNewGuid();
			Comment->PostPlacedNewNode();
			Comment->NodeComment = FString::Printf(TEXT("NOT WIRED - %s (wire it to an event or delete it)"), *Node->GetNodeTitle(ENodeTitleType::ListView).ToString());
			Comment->CommentColor = DebugColor;
			Comment->NodePosX = FMath::RoundToInt(Box.Min.X) - CommentPadding / 2;
			Comment->NodePosY = FMath::RoundToInt(Box.Min.Y) - CommentPadding / 2 - 40;
			Comment->NodeWidth = FMath::RoundToInt(Box.GetSize().X) + CommentPadding;
			Comment->NodeHeight = FMath::RoundToInt(Box.GetSize().Y) + CommentPadding + 40;
			Comment->bCommentBubbleVisible = false;
			Graph->AddNode(Comment, false, false);
			Comments.Add(Comment);
			++Added;
		}
	}
	if (Added > 0)
	{
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		if (bCompile)
		{
			FKismetEditorUtilities::CompileBlueprint(Blueprint);
		}
	}
	return Added;
}

int32 UHitmenBlueprintGraphTools::OrganizeBlueprint(UBlueprint* Blueprint)
{
	if (!Blueprint)
	{
		return -1;
	}
	using namespace HitmenGraphLayout;
	LayOutConventionGraphs(Blueprint, false);
	// Boxes left white "Comment" by an earlier version of this tool get their graph's colour and text back; any other
	// box off the colour code takes the closest colour of the code.
	const TArray<FLinearColor> Palette = { InitColor, InputColor, GameplayColor, UIColor, JuiceColor, NetworkColor, DebugColor };
	for (UEdGraph* Graph : Blueprint->UbergraphPages)
	{
		for (UEdGraphNode* Node : Graph ? Graph->Nodes : TArray<TObjectPtr<UEdGraphNode>>())
		{
			UEdGraphNode_Comment* Comment = Cast<UEdGraphNode_Comment>(Node);
			if (!Comment)
			{
				continue;
			}
			const bool bDefault = Comment->NodeComment == TEXT("Comment");
			if (bDefault && Graph->GetFName() == JuiceGraph)
			{
				Comment->NodeComment = TEXT("JUICE - cosmetic only (VFX, SFX, camera shake, UI feedback). Runs on every machine that sees the event; never put gameplay here.");
				Comment->CommentColor = JuiceColor;
				continue;
			}
			if (bDefault && Graph->GetFName() == InitGraph)
			{
				Comment->NodeComment = TEXT("INIT - BeginPlay: bind delegates here with Create Event (C++ already binds its own at BeginPlay).");
				Comment->CommentColor = InitColor;
				continue;
			}
			const FLinearColor Current = Comment->CommentColor.CopyWithNewOpacity(1.f);
			const FLinearColor* Closest = nullptr;
			for (const FLinearColor& Color : Palette)
			{
				if (!Closest || FLinearColor::Dist(Color, Current) < FLinearColor::Dist(*Closest, Current))
				{
					Closest = &Color;
				}
			}
			if (Closest && FLinearColor::Dist(*Closest, Current) >= 0.08f)
			{
				Comment->CommentColor = *Closest;
			}
		}
	}
	const int32 Boxes = CommentEventChains(Blueprint, false);
	FKismetEditorUtilities::CompileBlueprint(Blueprint);
	return Boxes;
}

TArray<FString> UHitmenBlueprintGraphTools::AuditBlueprint(UBlueprint* Blueprint)
{
	using namespace HitmenGraphLayout;
	TArray<FString> Problems;
	if (!Blueprint || !Blueprint->ParentClass)
	{
		Problems.Add(TEXT("not a Blueprint"));
		return Problems;
	}
	const FString Name = Blueprint->GetName();
	const bool bWidget = Blueprint->IsA<UWidgetBlueprint>();
	const bool bAnim = Blueprint->IsA<UAnimBlueprint>();
	const bool bInterface = Blueprint->BlueprintType == BPTYPE_Interface;
	const bool bLibrary = Blueprint->BlueprintType == BPTYPE_FunctionLibrary;
	const bool bMacros = Blueprint->BlueprintType == BPTYPE_MacroLibrary;
	const TCHAR* Prefix = bWidget ? TEXT("WBP_") : bAnim ? TEXT("ABP_") : bInterface ? TEXT("BPI_") : bLibrary ? TEXT("BFL_") : bMacros ? TEXT("BPML_") : TEXT("BP_");
	if (!Name.StartsWith(Prefix))
	{
		Problems.Add(FString::Printf(TEXT("prefix: should start with %s"), Prefix));
	}
	const bool bGameMode = Blueprint->ParentClass->IsChildOf(AGameModeBase::StaticClass());
	const bool bActor = Blueprint->ParentClass->IsChildOf(AActor::StaticClass());
	const TArray<FLinearColor> Palette = { InitColor, InputColor, GameplayColor, UIColor, JuiceColor, NetworkColor, DebugColor };

	TArray<UEdGraph*> Graphs;
	GatherGraphs(Blueprint, Graphs);
	int32 Loose = 0;
	for (UEdGraph* Graph : Graphs)
	{
		if (!Graph)
		{
			continue;
		}
		const bool bUbergraph = Blueprint->UbergraphPages.Contains(Graph);
		TArray<UEdGraphNode_Comment*> Comments;
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			if (UEdGraphNode_Comment* Comment = Cast<UEdGraphNode_Comment>(Node))
			{
				Comments.Add(Comment);
				if (!Palette.ContainsByPredicate([&](const FLinearColor& Color) { return FLinearColor::Dist(Color, Comment->CommentColor.CopyWithNewOpacity(1.f)) < 0.08f; }))
				{
					Problems.Add(FString::Printf(TEXT("%s: comment \"%s\" off the colour code"), *Graph->GetName(), *Comment->NodeComment.Left(40)));
				}
			}
		}
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			if (!Node || Cast<UEdGraphNode_Comment>(Node))
			{
				continue;
			}
			// Event Tick in use (an enabled event with something wired to it).
			if (const UK2Node_Event* Event = Cast<UK2Node_Event>(Node); Event && Event->EventReference.GetMemberName() == TEXT("ReceiveTick") && Event->IsNodeEnabled())
			{
				const UEdGraphPin* Then = Event->FindPin(UEdGraphSchema_K2::PN_Then);
				if (Then && Then->LinkedTo.Num() > 0)
				{
					Problems.Add(FString::Printf(TEXT("%s: Event Tick in use (timers or events instead)"), *Graph->GetName()));
				}
			}
			if (const UK2Node_DynamicCast* CastNode = Cast<UK2Node_DynamicCast>(Node); CastNode && CastNode->TargetType)
			{
				if (!bGameMode && CastNode->TargetType->IsChildOf(AGameModeBase::StaticClass()))
				{
					Problems.Add(FString::Printf(TEXT("%s: casts to the game mode %s (use the game state or the game events)"), *Graph->GetName(), *CastNode->TargetType->GetName()));
				}
				if (bWidget && CastNode->TargetType->IsChildOf(AActor::StaticClass()))
				{
					Problems.Add(FString::Printf(TEXT("%s: widget casts to %s (bind to the UI event hub / player state / game state)"), *Graph->GetName(), *CastNode->TargetType->GetName()));
				}
			}
			if (const UK2Node_CallFunction* Call = Cast<UK2Node_CallFunction>(Node); bWidget && Call && Call->FunctionReference.GetMemberName().ToString().StartsWith(TEXT("GetAllActorsOf")))
			{
				Problems.Add(FString::Printf(TEXT("%s: widget looks actors up (%s)"), *Graph->GetName(), *Call->FunctionReference.GetMemberName().ToString()));
			}
			if (bActor && bUbergraph && Graph->GetFName() != InitGraph && (Node->IsA<UK2Node_AddDelegate>() || Node->IsA<UK2Node_AssignDelegate>()))
			{
				Problems.Add(FString::Printf(TEXT("%s: binds a delegate outside the Init graph"), *Graph->GetName()));
			}
			const bool bStructural = Node->IsA<UK2Node_FunctionEntry>() || Node->IsA<UK2Node_FunctionResult>() || Node->IsA<UK2Node_Tunnel>() || Node->IsA<UK2Node_Knot>();
			if (bUbergraph && !bStructural && !IsInsideComment(Node, Comments))
			{
				++Loose;
			}
		}
	}
	if (Loose > 0)
	{
		Problems.Add(FString::Printf(TEXT("%d node(s) outside comment boxes (CommentEventChains)"), Loose));
	}
	// A native parent with Juice hooks: the Blueprint has a Juice graph (LayOutConventionGraphs).
	if (Blueprint->ParentClass->HasAnyClassFlags(CLASS_Native) && !bWidget && !bAnim)
	{
		bool bHasHooks = false;
		for (TFieldIterator<UFunction> It(Blueprint->ParentClass, EFieldIteratorFlags::IncludeSuper); It && !bHasHooks; ++It)
		{
			bHasHooks = It->HasAnyFunctionFlags(FUNC_BlueprintEvent) && !It->HasAnyFunctionFlags(FUNC_Native) && It->GetName().StartsWith(JuicePrefix);
		}
		const bool bHasJuiceGraph = Blueprint->UbergraphPages.ContainsByPredicate([](const UEdGraph* Graph) { return Graph && Graph->GetFName() == JuiceGraph; });
		if (bHasHooks && !bHasJuiceGraph)
		{
			Problems.Add(TEXT("no Juice graph (LayOutConventionGraphs)"));
		}
	}
	return Problems;
}
