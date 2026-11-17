// Hitmen — match HUD

#include "UI/HitmenHUDWidgets.h"
#include "UI/HitmenMapFloorSubsystem.h"
#include "Core/HitmenInterfaces.h"
#include "Core/HitmenText.h"
#include "Components/HitmenMapMarkerComponent.h"
#include "Data/HitmenMapMarkerType.h"
#include "Core/HitmenGameSettings.h"
#include "Engine/Texture2D.h"
#include "Data/HitmenMapDefinition.h"
#include "UI/HitmenHUDElements.h"
#include "UI/HitmenUIFactory.h"
#include "UI/HitmenUIEventSubsystem.h"
#include "Framework/HitmenGameState.h"
#include "Characters/HitmenCharacterBase.h"  // GameState::GetVIP() type only
#include "GameFramework/Pawn.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/HorizontalBox.h"
#include "Components/Border.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "HitmenHUD"

namespace
{
	void DrawLine(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, FVector2D A, FVector2D B, const FLinearColor& Color, float Thickness = 2.f)
	{
		TArray<FVector2D> Points = { A, B };
		FSlateDrawElement::MakeLines(Out, Layer, Geo.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true, Thickness);
	}

	void DrawArc(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, FVector2D Center, float Radius, float StartDeg, float EndDeg, const FLinearColor& Color, float Thickness, int32 Segments = 12)
	{
		TArray<FVector2D> Points;
		for (int32 Index = 0; Index <= Segments; ++Index)
		{
			const float Angle = FMath::DegreesToRadians(FMath::Lerp(StartDeg, EndDeg, static_cast<float>(Index) / Segments));
			Points.Add(Center + FVector2D(FMath::Sin(Angle), -FMath::Cos(Angle)) * Radius);
		}
		FSlateDrawElement::MakeLines(Out, Layer, Geo.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true, Thickness);
	}

	void DrawText(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FString& Text, FVector2D Position, int32 Size, const FLinearColor& Color)
	{
		FSlateDrawElement::MakeText(Out, Layer, Geo.ToPaintGeometry(FVector2f(200.f, 40.f), FSlateLayoutTransform(FVector2f(Position))), Text, HitmenUI::Font(Size), ESlateDrawEffect::None, Color);
	}

	void DrawBox(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, FVector2D Position, FVector2D Size, const FLinearColor& Color)
	{
		FSlateDrawElement::MakeBox(Out, Layer, Geo.ToPaintGeometry(FVector2f(Size), FSlateLayoutTransform(FVector2f(Position))), FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, Color);
	}

	/** Yaw of a world direction relative to the view (degrees, 0 = ahead, clockwise). */
	float RelativeYaw(const FVector& Direction, float ViewYaw)
	{
		return FRotator::NormalizeAxis(Direction.Rotation().Yaw - ViewYaw);
	}
}

// =============================================================================================
// Compass
// =============================================================================================

int32 UHitmenCompassWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const APlayerController* PC = GetOwningPlayer();
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	if (!PC)
	{
		return LayerId;
	}
	const float Heading = PC->GetControlRotation().Yaw;
	const float HalfAngle = VisibleAngle * 0.5f;
	const float CenterX = Size.X * 0.5f;

	auto ToX = [&](float WorldYaw, bool& bVisible)
	{
		const float Delta = FRotator::NormalizeAxis(WorldYaw - Heading);
		bVisible = FMath::Abs(Delta) <= HalfAngle;
		return CenterX + Delta / HalfAngle * CenterX;
	};

	// Ticks and cardinal letters (north = +X world).
	static const TCHAR* Letters[] = { TEXT("N"), TEXT("NE"), TEXT("E"), TEXT("SE"), TEXT("S"), TEXT("SW"), TEXT("W"), TEXT("NW") };
	for (int32 Step = 0; Step < 24; ++Step)
	{
		const float Yaw = Step * 15.f;
		bool bVisible = false;
		const float X = ToX(Yaw, bVisible);
		if (!bVisible)
		{
			continue;
		}
		const bool bCardinal = Step % 3 == 0;
		const bool bMainCardinal = Step % 6 == 0;
		DrawLine(OutDrawElements, LayerId, AllottedGeometry, FVector2D(X, Size.Y - (bCardinal ? 12.f : 6.f)), FVector2D(X, Size.Y), HitmenUI::Text() * FLinearColor(1.f, 1.f, 1.f, 0.6f), 1.5f);
		if (bCardinal && (bMainCardinal || bShowIntercardinals))
		{
			const TCHAR* Letter = Letters[(Step / 3) % 8];
			DrawText(OutDrawElements, LayerId + 1, AllottedGeometry, Letter, FVector2D(X - 8.f, 0.f), Step % 6 == 0 ? 16 : 11, HitmenUI::Text());
		}
	}

	// Markers.
	const APawn* Pawn = PC->GetPawn();
	const AHitmenGameState* GS = GetWorld() ? GetWorld()->GetGameState<AHitmenGameState>() : nullptr;
	if (Pawn && GS)
	{
		const UHitmenUIEventSubsystem* UI = GetUIEvents();
		if (UI && UI->IsCarryingVIP())
		{
			for (const AActor* Point : GS->GetActiveRetrievalPoints())
			{
				if (!Point)
				{
					continue;
				}
				bool bVisible = false;
				const float X = ToX((Point->GetActorLocation() - Pawn->GetActorLocation()).Rotation().Yaw, bVisible);
				if (bVisible)
				{
					DrawBox(OutDrawElements, LayerId + 2, AllottedGeometry, FVector2D(X - 4.f, Size.Y - 20.f), FVector2D(8.f, 8.f), FLinearColor(1.f, 0.78f, 0.1f));
				}
			}
		}
		else if (bShowVIPMarker && GS->GetVIP())
		{
			bool bVisible = false;
			const float X = ToX((GS->GetVIP()->GetActorLocation() - Pawn->GetActorLocation()).Rotation().Yaw, bVisible);
			if (bVisible)
			{
				const FLinearColor Color = GS->IsVIPDead() ? FLinearColor(1.f, 0.78f, 0.1f) : HitmenUI::Accent();
				DrawBox(OutDrawElements, LayerId + 2, AllottedGeometry, FVector2D(X - 4.f, Size.Y - 20.f), FVector2D(8.f, 8.f), Color);
			}
		}
	}
	return Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 3, InWidgetStyle, bParentEnabled);
}

// =============================================================================================
// Crosshair
// =============================================================================================

void UHitmenCrosshairWidget::BindEvents()
{
	if (UHitmenUIEventSubsystem* UI = GetUIEvents())
	{
		UI->OnHitMarker.AddUniqueDynamic(this, &UHitmenCrosshairWidget::HandleHitMarker);
	}
}

void UHitmenCrosshairWidget::UnbindEvents()
{
	if (UHitmenUIEventSubsystem* UI = GetUIEvents())
	{
		UI->OnHitMarker.RemoveAll(this);
	}
}

void UHitmenCrosshairWidget::HandleHitMarker(bool bKill, bool bHeadshot)
{
	ShowHitMarker(bKill, bHeadshot);
}

void UHitmenCrosshairWidget::ShowHitMarker(bool bKill, bool bHeadshot)
{
	HitMarkerTime = HitMarkerDuration * (bHeadshot ? 1.6f : 1.f);
	bLastHitWasKill = bKill;
	bLastHitHeadshot = bHeadshot;
	if (bKill)
	{
		KillCrossTime = KillCrossDuration;
		bLastKillHeadshot = bHeadshot;
	}
}

void UHitmenCrosshairWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	HitMarkerTime = FMath::Max(0.f, HitMarkerTime - InDeltaTime);
	KillCrossTime = FMath::Max(0.f, KillCrossTime - InDeltaTime);
}

int32 UHitmenCrosshairWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2D Center = AllottedGeometry.GetLocalSize() * 0.5f;
	const APlayerController* PC = GetOwningPlayer();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const UHitmenUIEventSubsystem* UI = GetUIEvents();
	if (UI && UI->IsScoped())
	{
		return LayerId; // The scope draws its own reticle.
	}
	// Emoting: the view is a third-person orbit, nothing to aim at.
	if (const IHitmenInputReceiver* Receiver = Cast<IHitmenInputReceiver>(const_cast<APawn*>(Pawn)); Receiver && Receiver->Input_IsEmoting())
	{
		return LayerId;
	}
	const FLinearColor White = HitmenUI::Text() * FLinearColor(1.f, 1.f, 1.f, 0.9f);
	const FLinearColor Shadow(0.f, 0.f, 0.f, 0.35f);

	// Timed effects on you (invisibility, pill, armor): small rings in a row above the crosshair, emptying clockwise.
	if (UI)
	{
		const TArray<FHitmenHUDStatusTimer>& Timers = UI->GetStatusTimers();
		const float RingRadius = 9.f;
		const float Spacing = 26.f;
		for (int32 Index = 0; Index < Timers.Num(); ++Index)
		{
			const FHitmenHUDStatusTimer& Timer = Timers[Index];
			const FVector2D RingCenter = Center + FVector2D((Index - (Timers.Num() - 1) * 0.5f) * Spacing, -40.f);
			const float Left = FMath::Clamp(Timer.Remaining / FMath::Max(Timer.Duration, 0.01f), 0.f, 1.f);
			const FLinearColor Tint = Timer.Status == EHitmenStatusEffect::Invisible ? FLinearColor(0.55f, 0.85f, 1.f, 0.95f)
				: (Timer.Status == EHitmenStatusEffect::Boosted ? FLinearColor(1.f, 0.55f, 0.85f, 0.95f) : FLinearColor(0.7f, 0.8f, 0.95f, 0.95f));
			// The last seconds blink.
			const float Blink = Timer.Remaining < 1.5f ? 0.55f + 0.45f * FMath::Cos(Timer.Remaining * 12.f) : 1.f;
			HitmenUI::PaintArc(OutDrawElements, LayerId, AllottedGeometry, RingCenter, RingRadius, 0.f, 360.f, FLinearColor(0.f, 0.f, 0.f, 0.4f), 4.f, 32);
			HitmenUI::PaintArc(OutDrawElements, LayerId + 1, AllottedGeometry, RingCenter, RingRadius, 0.f, 360.f * Left, Tint * FLinearColor(1.f, 1.f, 1.f, Blink), 2.5f, 32);
		}
	}

	// A kill turns the "+" into an "x" (red on a headshot) for a moment.
	const float KillAlpha = KillCrossDuration > 0.f ? KillCrossTime / KillCrossDuration : 0.f;
	const float Angle = KillAlpha > 0.f ? 45.f : 0.f;
	const FLinearColor Ink = KillAlpha > 0.f ? FMath::Lerp(White, bLastKillHeadshot ? HitmenUI::Accent() : White, 1.f) : White;
	const float Length = ArmLength + KillAlpha * 5.f;
	for (int32 Arm = 0; Arm < 4; ++Arm)
	{
		const float Rad = FMath::DegreesToRadians(Angle + Arm * 90.f);
		const FVector2D Dir(FMath::Cos(Rad), FMath::Sin(Rad));
		HitmenUI::PaintLine(OutDrawElements, LayerId, AllottedGeometry, Center + Dir * ArmGap + FVector2D(1.f, 1.f), Center + Dir * (ArmGap + Length) + FVector2D(1.f, 1.f), Shadow, 2.5f);
		HitmenUI::PaintLine(OutDrawElements, LayerId + 1, AllottedGeometry, Center + Dir * ArmGap, Center + Dir * (ArmGap + Length), Ink, KillAlpha > 0.f ? 3.f : 2.f);
	}

	// Hit marker: four short ticks; a headshot makes them red, longer and thicker.
	if (HitMarkerTime > 0.f && KillAlpha <= 0.f)
	{
		const float Alpha = FMath::Clamp(HitMarkerTime / HitMarkerDuration, 0.f, 1.f);
		const FLinearColor TickColor = (bLastHitHeadshot ? HitmenUI::Accent() : White) * FLinearColor(1.f, 1.f, 1.f, Alpha);
		const float Outer = bLastHitHeadshot ? 21.f : 15.f;
		for (const FVector2D& Dir : { FVector2D(1, 1), FVector2D(-1, 1), FVector2D(1, -1), FVector2D(-1, -1) })
		{
			HitmenUI::PaintLine(OutDrawElements, LayerId + 2, AllottedGeometry, Center + Dir * 9.f, Center + Dir * Outer, TickColor, bLastHitHeadshot ? 3.f : 2.f);
		}
	}

	// Hold-to-interact (hacking) is a ring around the prompt's F key (UHitmenActionPromptWidget).

	// Awareness arcs (Hitman-like): one arc around the crosshair per guard or camera that is noticing you,
	// placed toward it. It fills from its middle as suspicion grows (white), then turns yellow / red.
	if (Pawn && PC && UI)
	{
		const float ViewYaw = PC->GetControlRotation().Yaw;
		const float Time = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
		const float Inner = ThreatRadius;
		const float Outer = ThreatRadius + 7.f;
		for (const FHitmenHUDAlertBlip& Blip : UI->GetAlertBlips())
		{
			if (!Blip.bTargetsViewer || (Blip.Color == EHitmenAlertColor::None && Blip.Suspicion <= 0.01f))
			{
				continue;
			}
			const float Yaw = RelativeYaw(Blip.Location - Pawn->GetActorLocation(), ViewYaw);
			const EHitmenAlertColor ArcColor = Blip.Color == EHitmenAlertColor::None ? EHitmenAlertColor::White : Blip.Color;
			FLinearColor Tint = HitmenAlert::ToLinearColor(ArcColor);
			if (ArcColor == EHitmenAlertColor::Red)
			{
				Tint.A = 0.75f + 0.25f * FMath::Sin(Time * 12.f);
			}
			const float Fill = ArcColor == EHitmenAlertColor::White ? FMath::Clamp(Blip.Suspicion, 0.08f, 1.f) : 1.f;
			const float Half = AwarenessArcWidth * 0.5f;
			HitmenUI::PaintArcFill(OutDrawElements, LayerId + 3, AllottedGeometry, Center, Inner - 1.f, Outer + 1.f, Yaw - Half, Yaw + Half, FLinearColor(0.f, 0.f, 0.f, 0.35f), 16);
			HitmenUI::PaintArcFill(OutDrawElements, LayerId + 4, AllottedGeometry, Center, Inner, Outer, Yaw - Half * Fill, Yaw + Half * Fill, Tint, 16);
			if (Blip.bIsCamera)
			{
				// A small camera mark outside the arc: body and lens.
				const float Rad = FMath::DegreesToRadians(Yaw);
				const FVector2D Mark = Center + FVector2D(FMath::Sin(Rad), -FMath::Cos(Rad)) * (Outer + 14.f);
				HitmenUI::PaintBox(OutDrawElements, LayerId + 4, AllottedGeometry, Mark - FVector2D(7.f, 5.f), FVector2D(11.f, 10.f), Tint);
				HitmenUI::PaintTriangle(OutDrawElements, LayerId + 4, AllottedGeometry, Mark + FVector2D(4.f, 0.f), Mark + FVector2D(9.f, -5.f), Mark + FVector2D(9.f, 5.f), Tint);
			}
		}
	}
	return Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 5, InWidgetStyle, bParentEnabled);
}

// =============================================================================================
// Minimap
// =============================================================================================

void UHitmenMinimapWidget::BindEvents()
{
	if (UHitmenUIEventSubsystem* UI = GetUIEvents())
	{
		UI->OnSonarPing.AddUniqueDynamic(this, &UHitmenMinimapWidget::HandleSonar);
	}
}

void UHitmenMinimapWidget::UnbindEvents()
{
	if (UHitmenUIEventSubsystem* UI = GetUIEvents())
	{
		UI->OnSonarPing.RemoveAll(this);
	}
}

void UHitmenMinimapWidget::NativeConstruct()
{
	Super::NativeConstruct();
	bHasMap = false;
	FloorBrushes.Reset();
	if (const UHitmenMapDefinition* Map = HitmenUI::FindCurrentMap(this))
	{
		MapBounds = Map->WorldBounds;
		for (int32 Floor = 0; Floor < Map->GetFloorCount(); ++Floor)
		{
			FSlateBrush& Brush = FloorBrushes.AddDefaulted_GetRef();
			if (UTexture2D* Texture = Map->GetFloorTexture(Floor).LoadSynchronous())
			{
				Brush.SetResourceObject(Texture);
				Brush.ImageSize = FVector2D(Texture->GetSizeX(), Texture->GetSizeY());
				Brush.DrawAs = ESlateBrushDrawType::Image;
				bHasMap = true;
			}
		}
		if (FloorBrushes.Num() > 0)
		{
			MapBrush = FloorBrushes[0];
		}
	}
}

void UHitmenMinimapWidget::HandleSonar(const FHitmenSonarPing& Ping)
{
	LastPing = Ping;
	LastPingLocalTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
}

int32 UHitmenMinimapWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const FVector2D Center = Size * 0.5f;
	HitmenUI::PaintBox(OutDrawElements, LayerId, AllottedGeometry, FVector2D::ZeroVector, Size, FLinearColor(0.035f, 0.038f, 0.045f, 0.82f));

	const APlayerController* PC = GetOwningPlayer();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const UHitmenUIEventSubsystem* UIView = GetUIEvents();

	// Highest alert aimed at you: outline colour and status line.
	EHitmenAlertColor Worst = EHitmenAlertColor::None;
	bool bTargeted = false;
	bool bSearching = false;
	if (UIView)
	{
		for (const FHitmenHUDAlertBlip& Blip : UIView->GetAlertBlips())
		{
			if (Blip.bTargetsViewer && static_cast<uint8>(Blip.Color) > static_cast<uint8>(Worst))
			{
				Worst = Blip.Color;
			}
			bTargeted |= Blip.bTargetsViewer && Blip.State == EHitmenAlertState::Combat;
			bSearching |= Blip.State == EHitmenAlertState::Searching;
		}
	}
	const float Time = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	FLinearColor Outline = HitmenUI::Hairline();
	if (Worst != EHitmenAlertColor::None)
	{
		Outline = HitmenAlert::ToLinearColor(Worst);
		Outline.A = Worst == EHitmenAlertColor::Red ? 0.7f + 0.3f * FMath::Sin(Time * 10.f) : 0.9f;
	}
	if (!Pawn)
	{
		HitmenUI::PaintFrame(OutDrawElements, LayerId + 6, AllottedGeometry, FVector2D::ZeroVector, Size, Outline, 2.f);
		return LayerId + 7;
	}
	const FVector Origin = Pawn->GetActorLocation();
	const float ViewYaw = PC->GetControlRotation().Yaw;
	const float Scale = (Size.X * 0.5f) / WorldRadius;

	// North-up map centred on you: the map never turns, your arrow does.
	auto ToMap = [&](const FVector& World, bool& bInside)
	{
		const FVector Delta = World - Origin;
		const FVector2D Point = Center + FVector2D(Delta.Y, -Delta.X) * Scale;
		bInside = Point.X >= 0.f && Point.Y >= 0.f && Point.X <= Size.X && Point.Y <= Size.Y;
		return Point;
	};

	// Baked map image: north (+X) up in the texture, rotated around you.
	OutDrawElements.PushClip(FSlateClippingZone(AllottedGeometry));
	if (bHasMap && MapBounds.bIsValid)
	{
		const FVector2D WorldSize = MapBounds.GetSize();
		// Texture: u along +Y (east), v along -X (north at the top).
		const FVector2D ImageSize(WorldSize.Y * Scale, WorldSize.X * Scale);
		const FVector2D PlayerInImage((Origin.Y - MapBounds.Min.Y) * Scale, (MapBounds.Max.X - Origin.X) * Scale);
		const FVector2D TopLeft = Center - PlayerInImage;
		const int32 ShownFloor = UIView ? FMath::Clamp(UIView->GetMapFloor(), 0, FMath::Max(0, FloorBrushes.Num() - 1)) : 0;
		const FSlateBrush* FloorBrush = FloorBrushes.IsValidIndex(ShownFloor) && FloorBrushes[ShownFloor].GetResourceObject() ? &FloorBrushes[ShownFloor] : &MapBrush;
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1,
			AllottedGeometry.ToPaintGeometry(FVector2f(ImageSize), FSlateLayoutTransform(FVector2f(TopLeft))),
			FloorBrush, ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, 0.92f));
	}

	// NPCs (Project Settings -> Hitmen -> Maps): diamonds in their alert colour, grey when calm; cones under them.
	const UHitmenGameSettings* MapSettings = UHitmenGameSettings::Get();
	if (const UHitmenUIEventSubsystem* UI = MapSettings->bMinimapShowNPCs ? GetUIEvents() : nullptr)
	{
		UHitmenMapFloorSubsystem* Floors = FloorBrushes.Num() > 1 ? UHitmenMapFloorSubsystem::Get(this) : nullptr;
		const int32 MyFloor = UI->GetMapFloor();
		for (const FHitmenHUDAlertBlip& Blip : UI->GetAlertBlips())
		{
			bool bInside = false;
			const FVector2D Point = ToMap(Blip.Location, bInside);
			FLinearColor Tint = HitmenUI::GetMapNPCColor(Blip.Color);
			// On another floor: faint.
			if (Floors && Floors->FindFloorAt(Blip.Location - FVector(0.f, 0.f, 90.f)) != MyFloor)
			{
				Tint.A *= MapSettings->MapOtherFloorOpacity;
			}
			if (MapSettings->bMinimapShowVisionCones && !Blip.bIsCamera && Blip.SightRadius > 0.f)
			{
				HitmenUI::PaintVisionCone(OutDrawElements, LayerId + 2, AllottedGeometry, Point, Blip.SightRadius * Scale, Blip.Yaw,
					Blip.SightHalfAngle, HitmenUI::GetMapConeColor(Blip.Color) * FLinearColor(1.f, 1.f, 1.f, MapSettings->MapVisionConeOpacity));
			}
			if (bInside)
			{
				HitmenUI::PaintDiamond(OutDrawElements, LayerId + 3, AllottedGeometry, Point, MapSettings->MinimapNPCSize * 0.5f, Tint);
			}
		}
	}

	// Map markers (retrieval points, cameras, anything with a UHitmenMapMarkerComponent) at their kind's minimap size
	// when their layer is on; kinds marked as objectives stick to the frame when out of range.
	if (const UHitmenMapMarkerSubsystem* Markers = UHitmenMapMarkerSubsystem::Get(this))
	{
		for (const TWeakObjectPtr<UHitmenMapMarkerComponent>& MapMarker : Markers->GetMarkers())
		{
			const UHitmenMapMarkerType* Type = MapMarker.IsValid() ? MapMarker->GetType() : nullptr;
			if (!Type || !Type->IsShownOn(false) || !MapMarker->IsMarkerVisible())
			{
				continue;
			}
			bool bInside = false;
			FVector2D Point = ToMap(MapMarker->GetMarkerLocation(), bInside);
			const float MarkerSize = Type->Size * Type->MinimapScale;
			if (!bInside)
			{
				if (!Type->bClampToMinimapEdge)
				{
					continue;
				}
				const FVector2D Delta = Point - Center;
				const float Margin = MarkerSize * 0.5f + 3.f;
				const float Fit = FMath::Min((Center.X - Margin) / FMath::Max(FMath::Abs(Delta.X), 1.f), (Center.Y - Margin) / FMath::Max(FMath::Abs(Delta.Y), 1.f));
				Point = Center + Delta * FMath::Min(Fit, 1.f);
			}
			HitmenUI::PaintMapMarker(OutDrawElements, LayerId + 2, AllottedGeometry, Point, MarkerSize, Type, Markers->GetIconBrush(Type));
		}
	}

	// Sonar ping of the dead VIP's body (yellow, like its marker).
	if (LastPing.IsValid() && LastPing.NextInterval > 0.f)
	{
		const float Age = GetWorld()->GetTimeSeconds() - LastPingLocalTime;
		const float Alpha = 1.f - FMath::Clamp(Age / LastPing.NextInterval, 0.f, 1.f);
		bool bInside = false;
		const FVector2D Point = ToMap(LastPing.Location, bInside);
		if (bInside && Alpha > 0.f)
		{
			DrawArc(OutDrawElements, LayerId + 3, AllottedGeometry, Point, 6.f + (1.f - Alpha) * 18.f, 0.f, 360.f, FLinearColor(1.f, 0.86f, 0.12f, Alpha), 2.f, 20);
		}
	}

	// You: an arrow turned to where you look (no view cone).
	const float YawRad = FMath::DegreesToRadians(ViewYaw);
	const float CosYaw = FMath::Cos(YawRad);
	const float SinYaw = FMath::Sin(YawRad);
	auto Turn = [&](const FVector2D& Local) { return Center + FVector2D(Local.X * CosYaw - Local.Y * SinYaw, Local.X * SinYaw + Local.Y * CosYaw); };
	const FLinearColor Me = HitmenUI::Text();
	HitmenUI::PaintLines(OutDrawElements, LayerId + 5, AllottedGeometry,
		{ Turn(FVector2D(0.f, -9.f)), Turn(FVector2D(-6.5f, 7.f)), Turn(FVector2D(0.f, 3.f)), Turn(FVector2D(6.5f, 7.f)), Turn(FVector2D(0.f, -9.f)) }, Me, 2.f);
	OutDrawElements.PopClip();

	// Frame coloured by the worst alert aimed at you; a status line above when it matters.
	HitmenUI::PaintFrame(OutDrawElements, LayerId + 6, AllottedGeometry, FVector2D::ZeroVector, Size, Outline, Worst == EHitmenAlertColor::None ? 1.f : 3.f);
	FString Status;
	FLinearColor StatusColor = HitmenUI::Text();
	if (bTargeted)
	{
		Status = HITMEN_TEXT("Hud.UnderFire", "UNDER FIRE").ToString();
		StatusColor = HitmenAlert::ToLinearColor(EHitmenAlertColor::Red);
	}
	else if (Worst == EHitmenAlertColor::Red)
	{
		Status = HITMEN_TEXT("Hud.Spotted", "SPOTTED").ToString();
		StatusColor = HitmenAlert::ToLinearColor(EHitmenAlertColor::Red);
	}
	else if (Worst == EHitmenAlertColor::Yellow || bSearching)
	{
		Status = bSearching ? HITMEN_TEXT("Hud.Searching", "SEARCHING").ToString() : HITMEN_TEXT("Hud.Alerted", "ALERTED").ToString();
		StatusColor = HitmenAlert::ToLinearColor(EHitmenAlertColor::Yellow);
	}
	else if (Worst == EHitmenAlertColor::White)
	{
		Status = HITMEN_TEXT("Hud.Suspicious", "SUSPICIOUS").ToString();
	}
	if (Status != ShownStatus)
	{
		ShownStatus = Status;
		StatusShownAt = Time;
	}
	if (!Status.IsEmpty())
	{
		// A solid banner across the top of the map: it opens from the centre, flashes white, then holds.
		// UNDER FIRE is taller and pulses.
		const bool bUnderFire = bTargeted;
		const float Age = Time - StatusShownAt;
		const float Open = 1.f - FMath::Pow(1.f - FMath::Clamp(Age / 0.16f, 0.f, 1.f), 3.f);
		const float Flash = FMath::Clamp(1.f - Age / 0.45f, 0.f, 1.f);
		const float BannerHeight = bUnderFire ? 34.f : 26.f;
		const float Width = Size.X * Open;
		const FVector2D BannerPos((Size.X - Width) * 0.5f, 0.f);
		const bool bColoured = StatusColor != HitmenUI::Text();
		FLinearColor Fill = bColoured ? StatusColor : FLinearColor(0.f, 0.f, 0.f, 0.72f);
		if (bUnderFire)
		{
			Fill.A = 0.82f + 0.18f * FMath::Sin(Time * 14.f);
		}
		HitmenUI::PaintBox(OutDrawElements, LayerId + 7, AllottedGeometry, BannerPos, FVector2D(Width, BannerHeight), Fill);
		if (Flash > 0.f)
		{
			HitmenUI::PaintBox(OutDrawElements, LayerId + 8, AllottedGeometry, BannerPos, FVector2D(Width, BannerHeight), FLinearColor(1.f, 1.f, 1.f, 0.85f * Flash));
		}
		if (Open > 0.6f)
		{
			const FSlateFontInfo StatusFont = HitmenUI::SpacedFont(bUnderFire ? 20 : 15, TEXT("Bold"), 160);
			const FVector2D TextSize = HitmenUI::MeasureText(Status, StatusFont);
			const FLinearColor TextColor = StatusColor == HitmenAlert::ToLinearColor(EHitmenAlertColor::Yellow) ? HitmenUI::Ink() : HitmenUI::Text();
			HitmenUI::PaintText(OutDrawElements, LayerId + 9, AllottedGeometry, Status, FVector2D((Size.X - TextSize.X) * 0.5f, (BannerHeight - TextSize.Y) * 0.5f), StatusFont, TextColor);
		}
	}
	return Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 10, InWidgetStyle, bParentEnabled);
}

// =============================================================================================
// HUD root
// =============================================================================================

void UHitmenHUDWidget::BuildDefaultLayout()
{
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = Canvas;
	const FAnchors Full(0.f, 0.f, 1.f, 1.f);

	// Back to front: damage edges, scope, world hints, then the HUD itself.
	DamageVignette = WidgetTree->ConstructWidget<UHitmenDamageVignetteWidget>(UHitmenDamageVignetteWidget::StaticClass());
	if (UCanvasPanelSlot* VignetteSlot = Canvas->AddChildToCanvas(DamageVignette)) { VignetteSlot->SetAnchors(Full); VignetteSlot->SetOffsets(FMargin(0.f)); }
	Scope = WidgetTree->ConstructWidget<UHitmenScopeWidget>(UHitmenScopeWidget::StaticClass());
	if (UCanvasPanelSlot* ScopeSlot = Canvas->AddChildToCanvas(Scope)) { ScopeSlot->SetAnchors(Full); ScopeSlot->SetOffsets(FMargin(0.f)); }
	WorldHint = WidgetTree->ConstructWidget<UHitmenWorldHintWidget>(UHitmenWorldHintWidget::StaticClass());
	if (UCanvasPanelSlot* HintSlot = Canvas->AddChildToCanvas(WorldHint)) { HintSlot->SetAnchors(Full); HintSlot->SetOffsets(FMargin(0.f)); }

	Compass = WidgetTree->ConstructWidget<UHitmenCompassWidget>(UHitmenCompassWidget::StaticClass());
	Compass->SetVisibility(ESlateVisibility::HitTestInvisible);
	HitmenUI::AddToCanvas(Canvas, Compass, FAnchors(0.5f, 0.f), FVector2D(0.f, 22.f), FVector2D(0.5f, 0.f), FVector2D(560.f, 40.f));

	Crosshair = WidgetTree->ConstructWidget<UHitmenCrosshairWidget>(UHitmenCrosshairWidget::StaticClass());
	Crosshair->SetVisibility(ESlateVisibility::HitTestInvisible);
	HitmenUI::AddToCanvas(Canvas, Crosshair, FAnchors(0.5f, 0.5f), FVector2D::ZeroVector, FVector2D(0.5f, 0.5f), FVector2D(220.f, 220.f));

	// Action prompt just under the crosshair.
	ActionPrompt = WidgetTree->ConstructWidget<UHitmenActionPromptWidget>(UHitmenActionPromptWidget::StaticClass());
	HitmenUI::AddToCanvas(Canvas, ActionPrompt, FAnchors(0.5f, 0.5f), FVector2D(0.f, 36.f), FVector2D(0.5f, 0.f), FVector2D(900.f, 44.f));

	// Inventory bar, bottom centre (weapons | abilities, keycards above, health line).
	const float Margin = 28.f;
	InventoryBar = WidgetTree->ConstructWidget<UHitmenInventoryBarWidget>(UHitmenInventoryBarWidget::StaticClass());
	HitmenUI::AddToCanvas(Canvas, InventoryBar, FAnchors(0.5f, 1.f), FVector2D(0.f, -Margin), FVector2D(0.5f, 1.f), FVector2D(1100.f, 110.f));

	// NPC barks, above the inventory bar.
	Subtitles = WidgetTree->ConstructWidget<UHitmenSubtitlesWidget>(UHitmenSubtitlesWidget::StaticClass());
	HitmenUI::AddToCanvas(Canvas, Subtitles, FAnchors(0.5f, 1.f), FVector2D(0.f, -Margin - 150.f), FVector2D(0.5f, 1.f), FVector2D(1400.f, 80.f));

	// Vehicle health / reload and the bottom-right stack (keycards, "[F] Exit"), full screen.
	StatusCorner = WidgetTree->ConstructWidget<UHitmenStatusCornerWidget>(UHitmenStatusCornerWidget::StaticClass());
	StatusCorner->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* CornerSlot = Canvas->AddChildToCanvas(StatusCorner)) { CornerSlot->SetAnchors(Full); CornerSlot->SetOffsets(FMargin(0.f)); }

	// Cheats (F1-F8), right, centred vertically: shown where debug commands are allowed.
	CheatPanel = WidgetTree->ConstructWidget<UHitmenCheatPanelWidget>(UHitmenCheatPanelWidget::StaticClass());
	CheatPanel->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* CheatSlot = Canvas->AddChildToCanvas(CheatPanel)) { CheatSlot->SetAnchors(Full); CheatSlot->SetOffsets(FMargin(0.f)); }

	// Match intro (dropping in + countdown), over everything.
	Intro = WidgetTree->ConstructWidget<UHitmenIntroWidget>(UHitmenIntroWidget::StaticClass());
	if (UCanvasPanelSlot* IntroSlot = Canvas->AddChildToCanvas(Intro)) { IntroSlot->SetAnchors(Full); IntroSlot->SetOffsets(FMargin(0.f)); }

	// Square minimap, bottom left.
	const float MinimapSize = 230.f;
	Minimap = WidgetTree->ConstructWidget<UHitmenMinimapWidget>(UHitmenMinimapWidget::StaticClass());
	Minimap->SetVisibility(ESlateVisibility::HitTestInvisible);
	HitmenUI::AddToCanvas(Canvas, Minimap, FAnchors(0.f, 1.f), FVector2D(Margin, -Margin), FVector2D(0.f, 1.f), FVector2D(MinimapSize, MinimapSize));
}

void UHitmenHUDWidget::BindEvents()
{
	if (UHitmenUIEventSubsystem* UI = GetUIEvents())
	{
		UI->OnPawnChanged.AddUniqueDynamic(this, &UHitmenHUDWidget::HandlePawnChanged);
		UI->OnCinematicChanged.AddUniqueDynamic(this, &UHitmenHUDWidget::HandleCinematic);
		UI->OnInteractionPromptChanged.AddUniqueDynamic(this, &UHitmenHUDWidget::HandlePrompt);
		UI->OnInventoryViewChanged.AddUniqueDynamic(this, &UHitmenHUDWidget::HandleInventoryView);
		UI->OnAbilityViewsChanged.AddUniqueDynamic(this, &UHitmenHUDWidget::HandleAbilityViews);
		UI->OnVitalsChanged.AddUniqueDynamic(this, &UHitmenHUDWidget::HandleVitals);
		// Catch up with views published before this widget existed.
		HandleInventoryView(UI->GetInventoryView());
		HandleAbilityViews(UI->GetMoveAbilityView(), UI->GetManipulationAbilityView());
		HandleVitals(UI->GetVitals());
	}
	HandlePawnChanged(GetOwningPlayerPawn());
}

void UHitmenHUDWidget::UnbindEvents()
{
	if (UHitmenUIEventSubsystem* UI = GetUIEvents())
	{
		UI->OnPawnChanged.RemoveAll(this);
		UI->OnCinematicChanged.RemoveAll(this);
		UI->OnInteractionPromptChanged.RemoveAll(this);
		UI->OnInventoryViewChanged.RemoveAll(this);
		UI->OnAbilityViewsChanged.RemoveAll(this);
		UI->OnVitalsChanged.RemoveAll(this);
	}
}

void UHitmenHUDWidget::HandlePawnChanged(APawn* NewPawn)
{
	const UHitmenUIEventSubsystem* UI = GetUIEvents();
	SetVisibility(NewPawn && !(UI && UI->IsCinematic()) ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
}

void UHitmenHUDWidget::HandleCinematic(bool bCinematic)
{
	HandlePawnChanged(GetOwningPlayerPawn());
}

void UHitmenHUDWidget::HandlePrompt(const FText& Prompt, bool bVisible)
{
	if (PromptText)
	{
		PromptText->SetText(bVisible ? FText::Format(HITMEN_TEXT("HitmenHUD.Prompt", "[F]  {0}"), Prompt) : FText::GetEmpty());
	}
	// The default layout shows prompts through ActionPrompt (it binds the same event).
}

void UHitmenHUDWidget::HandleInventoryView(const FHitmenHUDInventoryView& View)
{
	auto SlotLabel = [&View](int32 Index) -> FText
	{
		if (!View.Slots.IsValidIndex(Index) || View.Slots[Index].bEmpty)
		{
			return FText::Format(HITMEN_TEXT("HitmenHUD.EmptySlot", "{0}  -"), FText::AsNumber(Index + 1));
		}
		const FHitmenHUDSlotView& SlotView = View.Slots[Index];
		const FText Ammo = SlotView.Ammo >= 0 ? FText::AsNumber(SlotView.Ammo) : FText::FromString(TEXT("-"));
		const FText Marker = SlotView.bActive ? FText::FromString(TEXT("> ")) : FText::GetEmpty();
		return FText::Format(HITMEN_TEXT("HitmenHUD.Slot", "{0}{1}  {2}  {3}"), Marker, FText::AsNumber(Index + 1), SlotView.Name, Ammo);
	};
	if (SlotOneText) { SlotOneText->SetText(SlotLabel(0)); }
	if (SlotTwoText) { SlotTwoText->SetText(SlotLabel(1)); }
	if (KeycardText)
	{
		FString Cards;
		for (const int32 Card : View.Keycards)
		{
			Cards += FString::Printf(TEXT(" [K%d]"), Card);
		}
		KeycardText->SetText(FText::FromString(Cards));
	}
}

void UHitmenHUDWidget::HandleAbilityViews(const FHitmenHUDAbilityView& Move, const FHitmenHUDAbilityView& Manipulation)
{
	// The key the ability runs on, as bound on this keyboard; an empty slot shows no key.
	const UHitmenUIEventSubsystem* KeyUI = GetUIEvents();
	auto AbilityLabel = [KeyUI](const FHitmenHUDAbilityView& View) -> FText
	{
		if (!View.bValid)
		{
			return FText::FromString(TEXT("-"));
		}
		const FString Key = KeyUI ? KeyUI->GetKeyLabel(View.Key) : FString();
		FString Text = FString::Printf(TEXT("[%s]  %s"), *Key, *View.Name.ToString());
		if (View.MaxCharges > 0)
		{
			Text += FString::Printf(TEXT("  x%d"), View.Charges);
		}
		if (View.CooldownRemaining > 0.f)
		{
			Text += FString::Printf(TEXT("  %.1fs"), View.CooldownRemaining);
		}
		return FText::FromString(Text);
	};
	if (MoveAbilityText) { MoveAbilityText->SetText(AbilityLabel(Move)); }
	if (ManipulationAbilityText) { ManipulationAbilityText->SetText(AbilityLabel(Manipulation)); }
}

void UHitmenHUDWidget::HandleVitals(const FHitmenHUDVitalsView& View)
{
	if (!HealthText)
	{
		return;
	}
	// No health readout: the red edges and the heartbeat show it.
	HealthText->SetText(FText::GetEmpty());
}

// =============================================================================================
// Alert indicator
// =============================================================================================

void UHitmenAlertIndicatorWidget::BuildDefaultLayout()
{
	USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Size->SetWidthOverride(28.f);
	Size->SetHeightOverride(28.f);
	WidgetTree->RootWidget = Size;
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UHitmenAlertIndicatorWidget::SetAlertView(EHitmenAlertColor InColor, float InSuspicion, bool bInCallingReinforcements)
{
	Color = InColor;
	Suspicion = FMath::Clamp(InSuspicion, 0.f, 1.f);
	bCallingReinforcements = bInCallingReinforcements;
}

void UHitmenAlertIndicatorWidget::SetAsleep(bool bInAsleep)
{
	bAsleep = bInAsleep;
}

int32 UHitmenAlertIndicatorWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	if (bAsleep)
	{
		// Asleep: three Z letters drifting up and fading, bigger as they rise.
		const float Time = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
		for (int32 Index = 0; Index < 3; ++Index)
		{
			const float Phase = FMath::Fmod(Time * 0.6f + Index / 3.f, 1.f);
			const FVector2D Position(6.f + Phase * 14.f + Index * 2.f, 14.f - Phase * 26.f);
			DrawText(OutDrawElements, LayerId, AllottedGeometry, TEXT("Z"), Position, FMath::RoundToInt(9.f + Phase * 7.f),
				FLinearColor(1.f, 1.f, 1.f, 0.9f * (1.f - Phase)));
		}
		return Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 1, InWidgetStyle, bParentEnabled);
	}
	if (Color == EHitmenAlertColor::None)
	{
		return LayerId;
	}
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const FVector2D C = Size * 0.5f;
	// Calling reinforcements: the diamond pulses (no extra mark).
	const float Pulse = bCallingReinforcements ? 0.5f + 0.5f * FMath::Sin((GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f) * 9.f) : 0.f;
	const float R = FMath::Min(Size.X, Size.Y) * 0.45f * (bCallingReinforcements ? 0.82f + 0.18f * Pulse : 1.f);
	FLinearColor Tint = HitmenAlert::ToLinearColor(Color);
	Tint.A = bCallingReinforcements ? 0.55f + 0.45f * Pulse : Tint.A;
	const TArray<FVector2D> Diamond = { C + FVector2D(0, -R), C + FVector2D(R, 0), C + FVector2D(0, R), C + FVector2D(-R, 0), C + FVector2D(0, -R) };
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), Diamond, ESlateDrawEffect::None, Tint, true, 2.5f);

	// Fill from the bottom by suspicion (white) or fully (yellow / red).
	const float Fill = Color == EHitmenAlertColor::White ? Suspicion : 1.f;
	const int32 Lines = 10;
	for (int32 Index = 0; Index < Lines; ++Index)
	{
		const float T = (Index + 0.5f) / Lines;
		if (T > Fill)
		{
			break;
		}
		const float Y = C.Y + R - T * 2.f * R;
		const float HalfWidth = R - FMath::Abs(Y - C.Y);
		DrawLine(OutDrawElements, LayerId + 1, AllottedGeometry, FVector2D(C.X - HalfWidth, Y), FVector2D(C.X + HalfWidth, Y), Tint * FLinearColor(1.f, 1.f, 1.f, 0.8f), 2.f);
	}
	return Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 3, InWidgetStyle, bParentEnabled);
}

#undef LOCTEXT_NAMESPACE
