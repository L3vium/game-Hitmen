// Hitmen — HUD elements

#include "UI/HitmenHUDElements.h"
#include "Core/HitmenText.h"
#include "GameFramework/SpectatorPawn.h"
#include "Framework/HitmenPlayerState.h"
#include "Framework/HitmenPlayerController.h"
#include "Engine/Texture2D.h"
#include "Data/HitmenMapDefinition.h"
#include "Framework/HitmenGameState.h"
#include "UI/HitmenUIFactory.h"
#include "Data/HitmenSoundSet.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Rendering/DrawElements.h"
#include "Engine/World.h"
#include "UI/HitmenMenuKit.h"
#include "Characters/HitmenCharacterBase.h"
#include "StatusEffects/HitmenStatusEffectComponent.h"

namespace
{
	/** Splits "Open  [Locked - Keycard 1]" into the action and the bracketed reason. */
	void SplitPrompt(const FString& Full, FString& OutAction, FString& OutReason)
	{
		int32 Bracket = INDEX_NONE;
		if (Full.FindChar(TEXT('['), Bracket))
		{
			OutAction = Full.Left(Bracket).TrimStartAndEnd();
			OutReason = Full.Mid(Bracket).TrimStartAndEnd();
		}
		else
		{
			OutAction = Full.TrimStartAndEnd();
			OutReason.Reset();
		}
	}
}

// =============================================================================================
// Action prompt
// =============================================================================================

void UHitmenActionPromptWidget::BindEvents()
{
	if (UHitmenUIEventSubsystem* UI = GetUIEvents())
	{
		UI->OnInteractionPromptChanged.AddUniqueDynamic(this, &UHitmenActionPromptWidget::HandlePrompt);
		UI->OnTraversalHintChanged.AddUniqueDynamic(this, &UHitmenActionPromptWidget::HandleTraversal);
		HandleTraversal(UI->GetTraversalHint());
	}
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UHitmenActionPromptWidget::UnbindEvents()
{
	if (UHitmenUIEventSubsystem* UI = GetUIEvents())
	{
		UI->OnInteractionPromptChanged.RemoveAll(this);
		UI->OnTraversalHintChanged.RemoveAll(this);
	}
}

void UHitmenActionPromptWidget::HandlePrompt(const FText& Prompt, bool bVisible)
{
	bPromptVisible = bVisible && !Prompt.IsEmpty();
	if (bPromptVisible)
	{
		SplitPrompt(Prompt.ToString(), Action, Reason);
	}
}

void UHitmenActionPromptWidget::HandleTraversal(const FText& Hint)
{
	if (!Hint.IsEmpty())
	{
		Traversal = Hint.ToString();
	}
}

void UHitmenActionPromptWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	PromptAlpha = FMath::FInterpConstantTo(PromptAlpha, bPromptVisible ? 1.f : 0.f, InDeltaTime, FadeSpeed);
	const UHitmenUIEventSubsystem* UI = GetUIEvents();
	const FString NewInfo = UI ? UI->GetInteractionInfo().ToString() : FString();
	if (!NewInfo.IsEmpty())
	{
		Info = NewInfo;
	}
	InfoAlpha = FMath::FInterpConstantTo(InfoAlpha, NewInfo.IsEmpty() ? 0.f : 1.f, InDeltaTime, FadeSpeed);
	const bool bTraversal = UI && !UI->GetTraversalHint().IsEmpty() && !bPromptVisible;
	TraversalAlpha = FMath::FInterpConstantTo(TraversalAlpha, bTraversal ? 1.f : 0.f, InDeltaTime, FadeSpeed);
}

int32 UHitmenActionPromptWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	// Keys follow the player's rebinding.
	const UHitmenUIEventSubsystem* KeyUI = GetUIEvents();
	const FString InteractKey = KeyUI ? KeyUI->GetKeyLabel(EHitmenKeyLabel::Interact) : FString(TEXT("F"));
	const FString JumpKey = KeyUI ? KeyUI->GetKeyLabel(EHitmenKeyLabel::Jump) : FString(TEXT("SPACE"));
	auto KeyCapWidth = [](const FString& Key, int32 FontSize)
	{
		return FMath::Max(FontSize * 1.55f, HitmenUI::MeasureText(Key, HitmenUI::Font(FontSize, TEXT("SemiBold"))).X + FontSize * 0.9f);
	};
	auto PaintRow = [&](const FString& Key, const FString& Label, const FString& Extra, float Y, float Alpha)
	{
		const FSlateFontInfo LabelFont = HitmenUI::SpacedFont(19, TEXT("SemiBold"), 60);
		const FSlateFontInfo ExtraFont = HitmenUI::SpacedFont(17, TEXT("Italic"), 30);
		const FString Upper = FText::FromString(Label).ToUpper().ToString();
		const FVector2D LabelSize = HitmenUI::MeasureText(Upper, LabelFont);
		const FVector2D ExtraSize = Extra.IsEmpty() ? FVector2D::ZeroVector : HitmenUI::MeasureText(Extra, ExtraFont);
		const float KeyWidth = KeyCapWidth(Key, 17);
		const float Total = KeyWidth + 10.f + LabelSize.X + (Extra.IsEmpty() ? 0.f : 12.f + ExtraSize.X);
		float X = (Size.X - Total) * 0.5f;
		// Soft backing so the prompt reads on bright walls.
		HitmenUI::PaintGradient(OutDrawElements, LayerId, AllottedGeometry, FVector2D(X - 40.f, Y - 6.f), FVector2D(Total * 0.5f + 40.f, 42.f), FLinearColor(0, 0, 0, 0), FLinearColor(0, 0, 0, 0.45f * Alpha), true);
		HitmenUI::PaintGradient(OutDrawElements, LayerId, AllottedGeometry, FVector2D(X + Total * 0.5f, Y - 6.f), FVector2D(Total * 0.5f + 40.f, 42.f), FLinearColor(0, 0, 0, 0.45f * Alpha), FLinearColor(0, 0, 0, 0), true);
		const FVector2D KeySize = HitmenUI::PaintKey(OutDrawElements, LayerId + 1, AllottedGeometry, Key, FVector2D(X, Y), 17, Alpha);
		X += KeySize.X + 10.f;
		HitmenUI::PaintText(OutDrawElements, LayerId + 1, AllottedGeometry, Upper, FVector2D(X, Y + (KeySize.Y - LabelSize.Y) * 0.5f), LabelFont, HitmenUI::Text() * FLinearColor(1, 1, 1, Alpha));
		if (!Extra.IsEmpty())
		{
			X += LabelSize.X + 12.f;
			HitmenUI::PaintText(OutDrawElements, LayerId + 1, AllottedGeometry, Extra, FVector2D(X, Y + (KeySize.Y - ExtraSize.Y) * 0.5f), ExtraFont, HitmenUI::Accent() * FLinearColor(1.2f, 1.2f, 1.2f, Alpha));
		}
	};
	// The info line: under the prompt, or in its place when the thing cannot be used now (no key).
	if (InfoAlpha > 0.01f && !Info.IsEmpty())
	{
		const FSlateFontInfo InfoFont = HitmenUI::SpacedFont(15, TEXT("Medium"), 40);
		const FVector2D InfoSize = HitmenUI::MeasureText(Info, InfoFont);
		// Always under the prompt row (the traversal hint takes that row when nothing can be used).
		const float InfoY = 40.f;
		const float X = (Size.X - InfoSize.X) * 0.5f;
		HitmenUI::PaintGradient(OutDrawElements, LayerId, AllottedGeometry, FVector2D(X - 30.f, InfoY - 3.f), FVector2D(InfoSize.X * 0.5f + 30.f, InfoSize.Y + 6.f), FLinearColor(0, 0, 0, 0), FLinearColor(0, 0, 0, 0.35f * InfoAlpha), true);
		HitmenUI::PaintGradient(OutDrawElements, LayerId, AllottedGeometry, FVector2D(X + InfoSize.X * 0.5f, InfoY - 3.f), FVector2D(InfoSize.X * 0.5f + 30.f, InfoSize.Y + 6.f), FLinearColor(0, 0, 0, 0.35f * InfoAlpha), FLinearColor(0, 0, 0, 0), true);
		HitmenUI::PaintText(OutDrawElements, LayerId + 1, AllottedGeometry, Info, FVector2D(X, InfoY), InfoFont, FLinearColor(0.85f, 0.85f, 0.85f, 0.95f * InfoAlpha));
	}
	if (PromptAlpha > 0.01f && !Action.IsEmpty())
	{
		PaintRow(InteractKey, Action, Reason, 0.f, PromptAlpha);
		// Hold to interact (hacking): a ring fills around the F key.
		const UHitmenUIEventSubsystem* HoldUI = GetUIEvents();
		const float Hold = HoldUI ? HoldUI->GetInteractProgress() : -1.f;
		if (Hold >= 0.f)
		{
			const FSlateFontInfo LabelFont = HitmenUI::SpacedFont(19, TEXT("SemiBold"), 60);
			const FSlateFontInfo ExtraFont = HitmenUI::SpacedFont(17, TEXT("Italic"), 30);
			const float LabelWidth = HitmenUI::MeasureText(Action.ToUpper(), LabelFont).X;
			const float ExtraWidth = Reason.IsEmpty() ? 0.f : 12.f + HitmenUI::MeasureText(Reason, ExtraFont).X;
			const float KeyWidth = KeyCapWidth(InteractKey, 17);
			const float Total = KeyWidth + 10.f + LabelWidth + ExtraWidth;
			const FVector2D KeyCenter((Size.X - Total) * 0.5f + KeyWidth * 0.5f, 17.f * 1.55f * 0.5f);
			HitmenUI::PaintArc(OutDrawElements, LayerId + 3, AllottedGeometry, KeyCenter, 20.f, 0.f, 360.f, FLinearColor(1.f, 1.f, 1.f, 0.2f), 3.f, 40);
			HitmenUI::PaintArc(OutDrawElements, LayerId + 4, AllottedGeometry, KeyCenter, 20.f, 0.f, 360.f * FMath::Clamp(Hold, 0.f, 1.f), HitmenUI::Text(), 3.f, 40);
		}
	}
	if (TraversalAlpha > 0.01f && !Traversal.IsEmpty())
	{
		PaintRow(JumpKey, Traversal, FString(), 0.f, TraversalAlpha * 0.85f);
	}
	return Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 2, InWidgetStyle, bParentEnabled);
}

// =============================================================================================
// Damage vignette
// =============================================================================================

void UHitmenDamageVignetteWidget::BindEvents()
{
	if (UHitmenUIEventSubsystem* UI = GetUIEvents())
	{
		UI->OnDamageTaken.AddUniqueDynamic(this, &UHitmenDamageVignetteWidget::HandleDamage);
		UI->OnVitalsChanged.AddUniqueDynamic(this, &UHitmenDamageVignetteWidget::HandleVitals);
		UI->OnPawnChanged.AddUniqueDynamic(this, &UHitmenDamageVignetteWidget::HandlePawnChanged);
		HandleVitals(UI->GetVitals());
	}
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UHitmenDamageVignetteWidget::UnbindEvents()
{
	if (UHitmenUIEventSubsystem* UI = GetUIEvents())
	{
		UI->OnDamageTaken.RemoveAll(this);
		UI->OnVitalsChanged.RemoveAll(this);
		UI->OnPawnChanged.RemoveAll(this);
	}
}

void UHitmenDamageVignetteWidget::HandleDamage(float DirectionYaw)
{
	Pulse = 1.f;
	LastDamageYaw = DirectionYaw;
}

void UHitmenDamageVignetteWidget::HandleVitals(const FHitmenHUDVitalsView& View)
{
	HealthRatio = View.HealthNormalized;
}

void UHitmenDamageVignetteWidget::HandlePawnChanged(APawn* NewPawn)
{
	// A new body starts healthy.
	Pulse = 0.f;
	HealthRatio = 1.f;
}

void UHitmenDamageVignetteWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Pulse = FMath::Max(0.f, Pulse - InDeltaTime * PulseDecay);
	const AHitmenCharacterBase* Character = GetOwningPlayer() ? Cast<AHitmenCharacterBase>(GetOwningPlayer()->GetPawn()) : nullptr;
	const bool bConcealed = Character && Character->GetStatusEffects() && Character->GetStatusEffects()->HasStatus(EHitmenStatusEffect::Concealed);
	HiddenAlpha = FMath::FInterpTo(HiddenAlpha, bConcealed ? 1.f : 0.f, InDeltaTime, 6.f);
	const UHitmenUIEventSubsystem* UIEvents = GetUIEvents();
	CoverAlpha = FMath::FInterpTo(CoverAlpha, UIEvents && UIEvents->IsInCover() ? 1.f : 0.f, InDeltaTime, 10.f);
	const float TargetLow = HealthRatio < LowHealthThreshold && HealthRatio > 0.f ? 1.f - HealthRatio / LowHealthThreshold : 0.f;
	LowHealth = FMath::FInterpTo(LowHealth, TargetLow, InDeltaTime, 3.f);
	if (TargetLow > 0.f)
	{
		HeartbeatTimer -= InDeltaTime;
		if (HeartbeatTimer <= 0.f)
		{
			HeartbeatTimer = FMath::Lerp(HeartbeatInterval, HeartbeatInterval * 0.6f, TargetLow);
			UHitmenSoundLibrary::PlayHitmenSound2D(this, EHitmenSound::Heartbeat);
		}
	}
	else
	{
		HeartbeatTimer = 0.f;
	}
}

int32 UHitmenDamageVignetteWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	// Low health breathes; hits flash on top.
	const float Breath = LowHealth > 0.f ? 0.75f + 0.25f * FMath::Sin(GetWorld() ? GetWorld()->GetTimeSeconds() * 5.f : 0.f) : 0.f;
	const float Strength = FMath::Clamp(Pulse * 0.8f + LowHealth * 0.65f * Breath, 0.f, 1.f);
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	if (HiddenAlpha > 0.01f)
	{
		const FLinearColor Dark = HiddenVignetteColor * FLinearColor(1.f, 1.f, 1.f, HiddenAlpha);
		const FLinearColor DarkClear(HiddenVignetteColor.R, HiddenVignetteColor.G, HiddenVignetteColor.B, 0.f);
		const float HideX = Size.X * 0.26f;
		const float HideY = Size.Y * 0.3f;
		HitmenUI::PaintGradient(OutDrawElements, LayerId, AllottedGeometry, FVector2D::ZeroVector, FVector2D(HideX, Size.Y), Dark, DarkClear, true);
		HitmenUI::PaintGradient(OutDrawElements, LayerId, AllottedGeometry, FVector2D(Size.X - HideX, 0.f), FVector2D(HideX, Size.Y), DarkClear, Dark, true);
		HitmenUI::PaintGradient(OutDrawElements, LayerId, AllottedGeometry, FVector2D::ZeroVector, FVector2D(Size.X, HideY), Dark, DarkClear, false);
		HitmenUI::PaintGradient(OutDrawElements, LayerId, AllottedGeometry, FVector2D(0.f, Size.Y - HideY), FVector2D(Size.X, HideY), DarkClear, Dark, false);
		UHitmenIconButton::PaintGlyph(OutDrawElements, LayerId + 1, AllottedGeometry, EHitmenIconGlyph::EyeOff, FVector2D(Size.X * 0.5f, Size.Y * 0.5f + 70.f), 12.f,
			FLinearColor(1.f, 1.f, 1.f, 0.7f * HiddenAlpha), 2.f);
	}
	if (CoverAlpha > 0.01f)
	{
		// In cover: a low wall with a head ducked behind it, under the crosshair.
		const FVector2D Mark(Size.X * 0.5f, Size.Y * 0.5f + 46.f);
		const FLinearColor Ink(1.f, 1.f, 1.f, 0.65f * CoverAlpha);
		HitmenUI::PaintBox(OutDrawElements, LayerId + 1, AllottedGeometry, Mark + FVector2D(-11.f, 0.f), FVector2D(22.f, 7.f), Ink);
		HitmenUI::PaintArc(OutDrawElements, LayerId + 1, AllottedGeometry, Mark + FVector2D(0.f, -1.f), 5.f, 180.f, 360.f, Ink, 2.f, 12);
	}
	if (Strength <= 0.01f)
	{
		return (HiddenAlpha > 0.01f || CoverAlpha > 0.01f) ? Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 2, InWidgetStyle, bParentEnabled) : LayerId;
	}
	// Where the hit came from: a red arc around the crosshair toward the shooter (0 = ahead, clockwise).
	if (Pulse > 0.02f)
	{
		const FVector2D Center = Size * 0.5f;
		const float Radius = FMath::Min(Size.X, Size.Y) * 0.22f;
		HitmenUI::PaintArcFill(OutDrawElements, LayerId + 2, AllottedGeometry, Center, Radius, Radius + 10.f, LastDamageYaw - 22.f, LastDamageYaw + 22.f,
			FLinearColor(0.95f, 0.05f, 0.05f, 0.9f * Pulse), 16);
	}
	const FLinearColor Red(0.55f, 0.f, 0.f, 0.85f * Strength);
	const FLinearColor Clear(0.55f, 0.f, 0.f, 0.f);
	const float EdgeX = Size.X * (0.18f + 0.1f * Strength);
	const float EdgeY = Size.Y * (0.18f + 0.1f * Strength);
	HitmenUI::PaintGradient(OutDrawElements, LayerId, AllottedGeometry, FVector2D::ZeroVector, FVector2D(EdgeX, Size.Y), Red, Clear, true);
	HitmenUI::PaintGradient(OutDrawElements, LayerId, AllottedGeometry, FVector2D(Size.X - EdgeX, 0.f), FVector2D(EdgeX, Size.Y), Clear, Red, true);
	HitmenUI::PaintGradient(OutDrawElements, LayerId, AllottedGeometry, FVector2D::ZeroVector, FVector2D(Size.X, EdgeY), Red, Clear, false);
	HitmenUI::PaintGradient(OutDrawElements, LayerId, AllottedGeometry, FVector2D(0.f, Size.Y - EdgeY), FVector2D(Size.X, EdgeY), Clear, Red, false);
	return Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 1, InWidgetStyle, bParentEnabled);
}

// =============================================================================================
// Subtitles
// =============================================================================================

void UHitmenSubtitlesWidget::BindEvents()
{
	if (UHitmenUIEventSubsystem* UI = GetUIEvents())
	{
		UI->OnBark.AddUniqueDynamic(this, &UHitmenSubtitlesWidget::HandleBark);
	}
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UHitmenSubtitlesWidget::UnbindEvents()
{
	if (UHitmenUIEventSubsystem* UI = GetUIEvents())
	{
		UI->OnBark.RemoveAll(this);
	}
}

void UHitmenSubtitlesWidget::HandleBark(const FHitmenBarkView& Bark)
{
	const FString Text = Bark.Line.ToString();
	if (Text.IsEmpty())
	{
		return;
	}
	// Two guards reacting to the same thing say it once.
	for (const FSubtitleLine& Line : Lines)
	{
		if (Line.Text == Text && Line.Age < 1.f)
		{
			return;
		}
	}
	FSubtitleLine& New = Lines.AddDefaulted_GetRef();
	New.Speaker = Bark.Speaker.ToString();
	New.Text = Text;
	New.Color = Bark.Color;
	New.Duration = Bark.Duration;
	while (Lines.Num() > MaxLines)
	{
		Lines.RemoveAt(0);
	}
}

void UHitmenSubtitlesWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	for (FSubtitleLine& Line : Lines)
	{
		Line.Age += InDeltaTime;
	}
	Lines.RemoveAll([this](const FSubtitleLine& Line) { return Line.Age > Line.Duration + FadeTime; });
}

int32 UHitmenSubtitlesWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const FSlateFontInfo SpeakerFont = HitmenUI::Font(FontSize, TEXT("SemiBold"));
	const FSlateFontInfo LineFont = HitmenUI::Font(FontSize, TEXT("Medium"));
	const float RowHeight = FontSize * 1.8f;
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		const FSubtitleLine& Line = Lines[Index];
		const float Alpha = FMath::Clamp(FMath::Min(Line.Age, Line.Duration + FadeTime - Line.Age) / FadeTime, 0.f, 1.f);
		const FString Speaker = Line.Speaker.IsEmpty() ? FString() : Line.Speaker + TEXT(":  ");
		const FVector2D SpeakerSize = HitmenUI::MeasureText(Speaker, SpeakerFont);
		const FVector2D TextSize = HitmenUI::MeasureText(Line.Text, LineFont);
		const float Total = SpeakerSize.X + TextSize.X;
		const float Y = Size.Y - (Lines.Num() - Index) * RowHeight;
		const float X = (Size.X - Total) * 0.5f;
		// Soft backing so the line reads on bright scenes.
		HitmenUI::PaintGradient(OutDrawElements, LayerId, AllottedGeometry, FVector2D(X - 60.f, Y - 5.f), FVector2D(Total * 0.5f + 60.f, RowHeight - 2.f), FLinearColor(0, 0, 0, 0), FLinearColor(0, 0, 0, 0.5f * Alpha), true);
		HitmenUI::PaintGradient(OutDrawElements, LayerId, AllottedGeometry, FVector2D(X + Total * 0.5f, Y - 5.f), FVector2D(Total * 0.5f + 60.f, RowHeight - 2.f), FLinearColor(0, 0, 0, 0.5f * Alpha), FLinearColor(0, 0, 0, 0), true);
		HitmenUI::PaintText(OutDrawElements, LayerId + 1, AllottedGeometry, Speaker, FVector2D(X, Y), SpeakerFont, Line.Color * FLinearColor(1.f, 1.f, 1.f, Alpha));
		HitmenUI::PaintText(OutDrawElements, LayerId + 1, AllottedGeometry, Line.Text, FVector2D(X + SpeakerSize.X, Y), LineFont, HitmenUI::Text() * FLinearColor(1.f, 1.f, 1.f, Alpha));
	}
	return Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 1, InWidgetStyle, bParentEnabled);
}

// =============================================================================================
// Scope
// =============================================================================================

void UHitmenScopeWidget::BindEvents()
{
	if (UHitmenUIEventSubsystem* UI = GetUIEvents())
	{
		UI->OnScopeToggled.AddUniqueDynamic(this, &UHitmenScopeWidget::HandleScope);
		HandleScope(UI->IsScoped());
	}
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UHitmenScopeWidget::UnbindEvents()
{
	if (UHitmenUIEventSubsystem* UI = GetUIEvents())
	{
		UI->OnScopeToggled.RemoveAll(this);
	}
}

void UHitmenScopeWidget::HandleScope(bool bScoped)
{
	bScopedNow = bScoped;
}

void UHitmenScopeWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Alpha = FMath::FInterpConstantTo(Alpha, bScopedNow ? 1.f : 0.f, InDeltaTime, 7.f);
	SwayTime += InDeltaTime;
}

int32 UHitmenScopeWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	if (Alpha <= 0.01f)
	{
		return LayerId;
	}
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	// Slight breathing sway of the whole scope.
	const FVector2D Sway(FMath::Sin(SwayTime * 0.9f) * 3.f, FMath::Sin(SwayTime * 1.3f) * 2.f);
	const FVector2D Center = Size * 0.5f + Sway;
	const float Radius = Size.Y * 0.44f;
	const FLinearColor Black(0.f, 0.f, 0.f, Alpha);
	// Outside the lens: black (sides as boxes, the ring as thick arcs).
	HitmenUI::PaintBox(OutDrawElements, LayerId, AllottedGeometry, FVector2D(-10.f, -10.f), FVector2D(Center.X - Radius + 12.f, Size.Y + 20.f), Black);
	HitmenUI::PaintBox(OutDrawElements, LayerId, AllottedGeometry, FVector2D(Center.X + Radius - 2.f, -10.f), FVector2D(Size.X - Center.X - Radius + 12.f, Size.Y + 20.f), Black);
	const float Outer = FMath::Max(Size.X, Size.Y);
	for (float R = Radius + 8.f; R < Outer; R += 22.f)
	{
		HitmenUI::PaintArc(OutDrawElements, LayerId, AllottedGeometry, Center, R, 0.f, 360.f, Black, 26.f, 96);
	}
	// Lens rim and inner vignette.
	HitmenUI::PaintArc(OutDrawElements, LayerId + 1, AllottedGeometry, Center, Radius, 0.f, 360.f, FLinearColor(0.f, 0.f, 0.f, Alpha), 6.f, 128);
	for (int32 Ring = 0; Ring < 6; ++Ring)
	{
		HitmenUI::PaintArc(OutDrawElements, LayerId + 1, AllottedGeometry, Center, Radius - 4.f - Ring * 8.f, 0.f, 360.f, FLinearColor(0.f, 0.f, 0.f, Alpha * (0.35f - Ring * 0.055f)), 9.f, 96);
	}
	// Reticle: thin cross with thick outer posts and range dots.
	const FLinearColor Ink(0.02f, 0.02f, 0.02f, 0.95f * Alpha);
	HitmenUI::PaintLine(OutDrawElements, LayerId + 2, AllottedGeometry, Center - FVector2D(Radius, 0.f), Center - FVector2D(Radius * 0.35f, 0.f), Ink, 5.f);
	HitmenUI::PaintLine(OutDrawElements, LayerId + 2, AllottedGeometry, Center + FVector2D(Radius * 0.35f, 0.f), Center + FVector2D(Radius, 0.f), Ink, 5.f);
	HitmenUI::PaintLine(OutDrawElements, LayerId + 2, AllottedGeometry, Center + FVector2D(0.f, Radius * 0.35f), Center + FVector2D(0.f, Radius), Ink, 5.f);
	HitmenUI::PaintLine(OutDrawElements, LayerId + 2, AllottedGeometry, Center - FVector2D(Radius * 0.35f, 0.f), Center + FVector2D(Radius * 0.35f, 0.f), Ink, 1.2f);
	HitmenUI::PaintLine(OutDrawElements, LayerId + 2, AllottedGeometry, Center - FVector2D(0.f, Radius * 0.35f), Center + FVector2D(0.f, Radius * 0.35f), Ink, 1.2f);
	for (int32 Dot = 1; Dot <= 4; ++Dot)
	{
		const float Offset = Radius * 0.07f * Dot;
		HitmenUI::PaintBox(OutDrawElements, LayerId + 2, AllottedGeometry, Center + FVector2D(-2.f, Offset - 2.f), FVector2D(4.f), Ink);
		HitmenUI::PaintBox(OutDrawElements, LayerId + 2, AllottedGeometry, Center + FVector2D(Offset - 2.f, -2.f), FVector2D(4.f), Ink);
		HitmenUI::PaintBox(OutDrawElements, LayerId + 2, AllottedGeometry, Center + FVector2D(-Offset - 2.f, -2.f), FVector2D(4.f), Ink);
	}
	HitmenUI::PaintBox(OutDrawElements, LayerId + 3, AllottedGeometry, Center - FVector2D(1.5f), FVector2D(3.f), FLinearColor(0.9f, 0.05f, 0.05f, Alpha));
	return Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 4, InWidgetStyle, bParentEnabled);
}

// =============================================================================================
// Inventory bar
// =============================================================================================

void UHitmenInventoryBarWidget::BindEvents()
{
	if (UHitmenUIEventSubsystem* UI = GetUIEvents())
	{
		UI->OnInventoryViewChanged.AddUniqueDynamic(this, &UHitmenInventoryBarWidget::HandleInventory);
		UI->OnAbilityViewsChanged.AddUniqueDynamic(this, &UHitmenInventoryBarWidget::HandleAbilities);
		UI->OnVitalsChanged.AddUniqueDynamic(this, &UHitmenInventoryBarWidget::HandleVitals);
		HandleInventory(UI->GetInventoryView());
		HandleAbilities(UI->GetMoveAbilityView(), UI->GetManipulationAbilityView());
		HandleVitals(UI->GetVitals());
	}
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UHitmenInventoryBarWidget::UnbindEvents()
{
	if (UHitmenUIEventSubsystem* UI = GetUIEvents())
	{
		UI->OnInventoryViewChanged.RemoveAll(this);
		UI->OnAbilityViewsChanged.RemoveAll(this);
		UI->OnVitalsChanged.RemoveAll(this);
	}
}

void UHitmenInventoryBarWidget::HandleInventory(const FHitmenHUDInventoryView& View)
{
	for (int32 Index = 0; Index < View.Slots.Num(); ++Index)
	{
		if (View.Slots[Index].bActive)
		{
			ActiveSlot = Index;
		}
	}
	// A switch between two weapons: the cards trade places (the held one comes to the left).
	if (LastActiveSlot >= 0 && LastActiveSlot != ActiveSlot)
	{
		SwapAlpha = 0.f;
	}
	LastActiveSlot = ActiveSlot;
	Inventory = View;
}

void UHitmenInventoryBarWidget::HandleAbilities(const FHitmenHUDAbilityView& Move, const FHitmenHUDAbilityView& Manipulation)
{
	MoveAbility = Move;
	ManipulationAbility = Manipulation;
}

void UHitmenInventoryBarWidget::HandleVitals(const FHitmenHUDVitalsView& View)
{
	// Health has no bar: the red screen edges and the heartbeat say it (HitmenHUDWidgets damage overlay).
}

void UHitmenInventoryBarWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	SwapAlpha = FMath::Min(1.f, SwapAlpha + InDeltaTime / FMath::Max(SwapTime, 0.01f));
}

namespace
{
	/** The biggest font (MaxSize down to MinSize) that keeps Text inside Room; shortened with "." below that. */
	FSlateFontInfo FitCardFont(FString& Text, float Room, int32 MaxSize, int32 MinSize)
	{
		FSlateFontInfo Font;
		for (int32 FontSize = MaxSize; FontSize >= MinSize; --FontSize)
		{
			Font = HitmenUI::SpacedFont(FontSize, TEXT("SemiBold"), 40);
			if (HitmenUI::MeasureText(Text, Font).X <= Room)
			{
				return Font;
			}
		}
		while (Text.Len() > 1 && HitmenUI::MeasureText(Text + TEXT("."), Font).X > Room)
		{
			Text.LeftChopInline(1);
		}
		Text += TEXT(".");
		return Font;
	}
}

int32 UHitmenInventoryBarWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	// Four cards of one size: the held weapon on the left and the other one beside it (switching makes them trade
	// places), a divider, then the manipulation and move abilities, each with the key that triggers it. Icon + name.
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const FVector2D Card(212.f, 70.f);
	const float Gap = 8.f;
	const float DividerGap = 24.f;
	// Cards + the two gaps inside each pair + one divider gap: the bar is centred on the screen.
	const float Total = Card.X * 4.f + Gap * 2.f + DividerGap;
	const UHitmenUIEventSubsystem* KeyUI = GetUIEvents();
	const float StartX = (Size.X - Total) * 0.5f;
	const float Y = Size.Y - Card.Y;
	const FSlateFontInfo SubFont = HitmenUI::Font(16, TEXT("Italic"));
	const FSlateFontInfo SmallFont = HitmenUI::SpacedFont(13, TEXT("Medium"), 120);
	const float IconSize = 46.f;

	auto PaintCard = [&](float X, bool bLit, float Alpha, UTexture2D* Icon, FString Name, const FString& Sub, const FLinearColor& SubColor)
	{
		const FVector2D Position(X, Y);
		HitmenUI::PaintGradient(OutDrawElements, LayerId, AllottedGeometry, Position, Card,
			FLinearColor(0.f, 0.f, 0.f, (bLit ? 0.74f : 0.5f) * Alpha), FLinearColor(0.f, 0.f, 0.f, (bLit ? 0.5f : 0.3f) * Alpha), true);
		HitmenUI::PaintBox(OutDrawElements, LayerId + 1, AllottedGeometry, Position, FVector2D(Card.X, bLit ? 3.f : 1.f),
			bLit ? HitmenUI::Text() * FLinearColor(1, 1, 1, Alpha) : HitmenUI::Hairline() * FLinearColor(1, 1, 1, Alpha));
		float TextX = X + 14.f;
		if (Icon)
		{
			FSlateBrush Brush;
			Brush.SetResourceObject(Icon);
			Brush.ImageSize = FVector2D(IconSize);
			HitmenUI::PaintImage(OutDrawElements, LayerId + 2, AllottedGeometry, &Brush, Position + FVector2D(10.f, (Card.Y - IconSize) * 0.5f), FVector2D(IconSize),
				FLinearColor(1.f, 1.f, 1.f, (bLit ? 1.f : 0.65f) * Alpha));
			TextX = X + 18.f + IconSize;
		}
		const float Room = X + Card.X - 10.f - TextX;
		const FSlateFontInfo NameFont = FitCardFont(Name, Room, 20, 13);
		HitmenUI::PaintText(OutDrawElements, LayerId + 2, AllottedGeometry, Name, FVector2D(TextX, Y + 10.f), NameFont, HitmenUI::Text() * FLinearColor(1, 1, 1, (bLit ? 1.f : 0.7f) * Alpha));
		if (!Sub.IsEmpty())
		{
			HitmenUI::PaintText(OutDrawElements, LayerId + 2, AllottedGeometry, Sub, FVector2D(TextX, Y + 38.f), SubFont, SubColor * FLinearColor(1, 1, 1, Alpha));
		}
	};

	// ---- Weapons: the held one on the left, the other beside it; a switch slides them past each other ----
	const float Eased = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp(SwapAlpha, 0.f, 1.f), 3.f);
	const float LeftX = StartX;
	const float RightX = StartX + Card.X + Gap;
	for (int32 Place = 0; Place < 2; ++Place)
	{
		const int32 SlotIndex = Place == 0 ? ActiveSlot : 1 - ActiveSlot;
		const bool bActive = Place == 0;
		const bool bValid = Inventory.Slots.IsValidIndex(SlotIndex) && !Inventory.Slots[SlotIndex].bEmpty;
		const FHitmenHUDSlotView* View = bValid ? &Inventory.Slots[SlotIndex] : nullptr;
		FString Name = View ? View->Name.ToUpper().ToString() : (bActive ? HITMEN_TEXT("Hud.Fists", "FISTS").ToString() : HITMEN_TEXT("Hud.Empty", "EMPTY").ToString());
		FString Sub;
		FLinearColor SubColor = HitmenUI::TextDim();
		if (Place == 0 && Inventory.bCarryingBody)
		{
			// The body fills the left card while it is in your arms.
			PaintCard(LeftX, true, 1.f, nullptr, Inventory.bCarryingVIP ? HITMEN_TEXT("Hud.TargetCard", "TARGET").ToString() : HITMEN_TEXT("Hud.BodyCard", "BODY").ToString(),
				FText::Format(HITMEN_TEXT("Hud.PutDown", "{0} / wheel: put down"), FText::FromString(KeyUI ? KeyUI->GetKeyLabel(EHitmenKeyLabel::Interact) : FString(TEXT("F")))).ToString(), HitmenUI::TextDim());
			continue;
		}
		if (View && View->Ammo >= 0)
		{
			Sub = View->MaxAmmo > 0 ? FString::Printf(TEXT("%d / %d"), View->Ammo, View->MaxAmmo) : FString::FromInt(View->Ammo);
			SubColor = View->Ammo == 0 ? HitmenUI::Accent() : HitmenUI::TextDim();
		}
		// Coming from the other place (they trade places, the held card passes in front).
		const float FromX = Place == 0 ? RightX : LeftX;
		const float ToX = Place == 0 ? LeftX : RightX;
		const float CardX = FMath::Lerp(FromX, ToX, Inventory.bCarryingBody ? 1.f : Eased);
		PaintCard(CardX, bActive, bActive ? 1.f : 0.62f, View ? View->Icon.Get() : nullptr, Name, Sub, SubColor);
	}
	float X = StartX + Card.X * 2.f + Gap + DividerGap;

	// ---- Divider: weapons | abilities ----
	HitmenUI::PaintBox(OutDrawElements, LayerId, AllottedGeometry, FVector2D(X - DividerGap * 0.5f - 1.5f, Y), FVector2D(3.f, Card.Y), FLinearColor(1.f, 1.f, 1.f, 0.55f));

	// ---- Abilities: manipulation (A), then move (E) ----
	auto PaintAbility = [&](const FHitmenHUDAbilityView& View, float CardX, EHitmenKeyLabel KeyLabel)
	{
		// The key in the top-right corner: the one the equipped ability runs on (Shift for the dash, Space for the
		// jetpack...), as bound on this keyboard (AZERTY / QWERTY, rebinding). An empty slot shows no key.
		const FString Key = KeyUI && View.bValid ? KeyUI->GetKeyLabel(KeyLabel) : FString();
		if (!Key.IsEmpty())
		{
			const float KeyWidth = FMath::Max(13.f * 1.55f, HitmenUI::MeasureText(Key, HitmenUI::Font(13, TEXT("SemiBold"))).X + 13.f * 0.9f);
			// Left of the gauge strip on the right edge.
			HitmenUI::PaintKey(OutDrawElements, LayerId + 4, AllottedGeometry, Key, FVector2D(CardX + Card.X - KeyWidth - 14.f, Y + 6.f), 13, 0.95f);
		}
		const bool bReady = View.bValid && View.CooldownAlpha >= 1.f && (View.MaxCharges <= 0 || View.Charges > 0);
		FString Sub;
		if (View.bValid && View.CooldownRemaining > 0.f)
		{
			Sub = FString::Printf(TEXT("%.0fs"), FMath::CeilToFloat(View.CooldownRemaining));
		}
		PaintCard(CardX, bReady, View.bValid ? 1.f : 0.5f, View.Icon.Get(), View.bValid ? View.Name.ToUpper().ToString() : HITMEN_TEXT("Hud.NoAbility", "NONE").ToString(), Sub, HitmenUI::TextDim());
		if (!View.bValid)
		{
			return;
		}
		// Cooldown: a shade that shrinks to the right as the ability comes back.
		if (View.CooldownAlpha < 1.f)
		{
			const float Shade = Card.X * (1.f - FMath::Clamp(View.CooldownAlpha, 0.f, 1.f));
			HitmenUI::PaintBox(OutDrawElements, LayerId + 3, AllottedGeometry, FVector2D(CardX + Card.X - Shade, Y), FVector2D(Shade, Card.Y), FLinearColor(0.f, 0.f, 0.f, 0.55f));
		}
		// Charges: small squares in the bottom-right corner.
		if (View.MaxCharges > 1)
		{
			for (int32 Pip = 0; Pip < View.MaxCharges; ++Pip)
			{
				const FVector2D PipPos(CardX + Card.X - 14.f - Pip * 11.f, Y + Card.Y - 14.f);
				HitmenUI::PaintBox(OutDrawElements, LayerId + 4, AllottedGeometry, PipPos, FVector2D(7.f), FLinearColor(1.f, 1.f, 1.f, Pip < View.Charges ? 0.95f : 0.18f));
			}
		}
		// Gauge (jetpack fuel): a vertical bar along the right edge.
		if (View.Meter >= 0.f)
		{
			const float Fill = FMath::Clamp(View.Meter, 0.f, 1.f);
			const FVector2D BarPos(CardX + Card.X - 7.f, Y + 6.f);
			const float BarHeight = Card.Y - 12.f;
			HitmenUI::PaintBox(OutDrawElements, LayerId + 4, AllottedGeometry, BarPos, FVector2D(4.f, BarHeight), FLinearColor(1.f, 1.f, 1.f, 0.15f));
			HitmenUI::PaintBox(OutDrawElements, LayerId + 5, AllottedGeometry, BarPos + FVector2D(0.f, BarHeight * (1.f - Fill)), FVector2D(4.f, BarHeight * Fill),
				Fill < 0.2f ? HitmenUI::Accent() : HitmenUI::Text());
		}
	};
	// Each card shows the key that really triggers its ability (jetpack: Space, dash: Shift).
	PaintAbility(ManipulationAbility, X, ManipulationAbility.Key);
	PaintAbility(MoveAbility, X + Card.X + Gap, MoveAbility.Key);

	// Keycards are drawn bottom right (UHitmenStatusCornerWidget).
	return Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 6, InWidgetStyle, bParentEnabled);
}

// =============================================================================================
// Cheat panel
// =============================================================================================

int32 UHitmenCheatPanelWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const AHitmenGameState* GS = GetHitmenGameState();
	const APlayerController* PC = GetOwningPlayer();
	const AHitmenPlayerState* PS = PC ? PC->GetPlayerState<AHitmenPlayerState>() : nullptr;
	const UHitmenUIEventSubsystem* CheatUI = GetUIEvents();
	// Hidden under the pause menu (its legend sits on the same side). The HUD's panel while in a body (dead too, until
	// the spectator views take over), the spectator screen's one while spectating.
	const AHitmenPlayerController* HitmenPC = Cast<AHitmenPlayerController>(PC);
	const bool bSpectating = HitmenPC && HitmenPC->IsSpectating();
	if (!GS || !GS->AreDebugCommandsAllowed() || !PS || bSpectating != bForSpectator || (CheatUI && CheatUI->IsPauseMenuOpen()))
	{
		return LayerId;
	}
	// A watcher who never played has nothing to revive or cheat with.
	if (bSpectating && PS->IsWatcher())
	{
		return LayerId;
	}
	struct FRow { const TCHAR* Key; FString Label; EHitmenCheat Cheat; bool bToggle; };
	const FRow Rows[] = {
		{ TEXT("F1"), HITMEN_TEXT("Cheat.Invulnerable", "Invulnerable").ToString(), EHitmenCheat::Invulnerable, true },
		{ TEXT("F2"), HITMEN_TEXT("Cheat.InfiniteAmmo", "Infinite ammo").ToString(), EHitmenCheat::InfiniteAmmo, true },
		{ TEXT("F3"), HITMEN_TEXT("Cheat.NoCooldown", "No cooldown").ToString(), EHitmenCheat::NoCooldown, true },
		{ TEXT("F4"), HITMEN_TEXT("Cheat.InvisibleToAI", "Invisible to AI").ToString(), EHitmenCheat::InvisibleToAI, true },
		{ TEXT("F5"), HITMEN_TEXT("Cheat.RespawnEnemies", "Respawn enemies").ToString(), EHitmenCheat::RespawnEnemies, false },
		{ TEXT("F6"), HITMEN_TEXT("Cheat.KillEnemies", "Kill all enemies").ToString(), EHitmenCheat::KillEnemies, false },
		{ TEXT("F7"), HITMEN_TEXT("Cheat.ResetMap", "Reset the map").ToString(), EHitmenCheat::ResetGym, false },
		{ TEXT("F8"), HITMEN_TEXT("Cheat.Fly", "Fly (no collision)").ToString(), EHitmenCheat::Fly, true },
		{ TEXT("F9"), HITMEN_TEXT("Cheat.Revive", "Revive (dead)").ToString(), EHitmenCheat::Revive, false },
	};
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const float Width = 250.f;
	const float RowHeight = 27.f;
	const float TitleHeight = 28.f;
	// One more row: F10 outside view (local, not a server cheat).
	const float Height = TitleHeight + RowHeight * (UE_ARRAY_COUNT(Rows) + 1) + 8.f;
	const FVector2D Origin(Size.X - 24.f - Width, (Size.Y - Height) * 0.5f);
	HitmenUI::PaintGradient(OutDrawElements, LayerId, AllottedGeometry, Origin - FVector2D(30.f, 0.f), FVector2D(Width + 54.f, Height),
		FLinearColor(0.f, 0.f, 0.f, 0.f), FLinearColor(0.f, 0.f, 0.f, 0.5f), true);
	HitmenUI::PaintText(OutDrawElements, LayerId + 1, AllottedGeometry, HITMEN_TEXT("Cheat.Title", "CHEATS").ToString(), Origin + FVector2D(0.f, 2.f), HitmenUI::SpacedFont(14, TEXT("SemiBold"), 240), HitmenUI::TextDim());
	const FSlateFontInfo LabelFont = HitmenUI::Font(16, TEXT("SemiBold"));
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Rows); ++Index)
	{
		const FRow& Row = Rows[Index];
		const bool bOn = Row.bToggle && PS->HasCheat(Row.Cheat);
		const float Y = Origin.Y + TitleHeight + Index * RowHeight;
		// Revive stands out while you are dead.
		const bool bReviveNow = Row.Cheat == EHitmenCheat::Revive && !PS->IsAlive();
		const float Alpha = bOn || bReviveNow ? 1.f : 0.62f;
		const FVector2D KeySize = HitmenUI::PaintKey(OutDrawElements, LayerId + 1, AllottedGeometry, Row.Key, FVector2D(Origin.X, Y), 12, Alpha);
		const FVector2D LabelSize = HitmenUI::MeasureText(Row.Label, LabelFont);
		HitmenUI::PaintText(OutDrawElements, LayerId + 1, AllottedGeometry, Row.Label, FVector2D(Origin.X + KeySize.X + 10.f, Y + (KeySize.Y - LabelSize.Y) * 0.5f), LabelFont,
			FLinearColor(1.f, 1.f, 1.f, Alpha));
		if (Row.bToggle)
		{
			// A lit square when on, a hollow one when off.
			const FVector2D Box(Origin.X + Width - 14.f, Y + (KeySize.Y - 12.f) * 0.5f);
			if (bOn)
			{
				HitmenUI::PaintBox(OutDrawElements, LayerId + 1, AllottedGeometry, Box, FVector2D(12.f), HitmenUI::Warning());
			}
			else
			{
				HitmenUI::PaintFrame(OutDrawElements, LayerId + 1, AllottedGeometry, Box, FVector2D(12.f), FLinearColor(1.f, 1.f, 1.f, 0.45f), 1.f);
			}
		}
	}
	if (!bSpectating)
	{
		const bool bOn = CheatUI && CheatUI->IsOutsideView();
		const float Y = Origin.Y + TitleHeight + UE_ARRAY_COUNT(Rows) * RowHeight;
		const float Alpha = bOn ? 1.f : 0.62f;
		const FString Label = HITMEN_TEXT("Cheat.OutsideView", "Outside view (third person)").ToString();
		const FVector2D KeySize = HitmenUI::PaintKey(OutDrawElements, LayerId + 1, AllottedGeometry, TEXT("F10"), FVector2D(Origin.X, Y), 12, Alpha);
		const FVector2D LabelSize = HitmenUI::MeasureText(Label, LabelFont);
		HitmenUI::PaintText(OutDrawElements, LayerId + 1, AllottedGeometry, Label, FVector2D(Origin.X + KeySize.X + 10.f, Y + (KeySize.Y - LabelSize.Y) * 0.5f), LabelFont,
			FLinearColor(1.f, 1.f, 1.f, Alpha));
		const FVector2D Box(Origin.X + Width - 14.f, Y + (KeySize.Y - 12.f) * 0.5f);
		if (bOn)
		{
			HitmenUI::PaintBox(OutDrawElements, LayerId + 1, AllottedGeometry, Box, FVector2D(12.f), HitmenUI::Warning());
		}
		else
		{
			HitmenUI::PaintFrame(OutDrawElements, LayerId + 1, AllottedGeometry, Box, FVector2D(12.f), FLinearColor(1.f, 1.f, 1.f, 0.45f), 1.f);
		}
	}
	return Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 2, InWidgetStyle, bParentEnabled);
}

// =============================================================================================
// World hint
// =============================================================================================

void UHitmenWorldHintWidget::BindEvents()
{
	if (UHitmenUIEventSubsystem* UI = GetUIEvents())
	{
		UI->OnAbilityHintChanged.AddUniqueDynamic(this, &UHitmenWorldHintWidget::HandleHint);
		HandleHint(UI->GetAbilityHint());
	}
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UHitmenWorldHintWidget::UnbindEvents()
{
	if (UHitmenUIEventSubsystem* UI = GetUIEvents())
	{
		UI->OnAbilityHintChanged.RemoveAll(this);
	}
}

void UHitmenWorldHintWidget::HandleHint(const FHitmenWorldHint& InHint)
{
	Hint = InHint;
}

int32 UHitmenWorldHintWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const AActor* Target = Hint.Target.Get();
	APlayerController* PC = GetOwningPlayer();
	if (!Target || !PC)
	{
		return LayerId;
	}
	// Anchor under the target's bounds.
	FVector Origin, Extent;
	Target->GetActorBounds(true, Origin, Extent);
	FVector2D Screen;
	if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, Origin - FVector(0.f, 0.f, Extent.Z), Screen, true))
	{
		return LayerId;
	}
	const FSlateFontInfo LabelFont = HitmenUI::SpacedFont(17, TEXT("SemiBold"), 60);
	const FString Label = Hint.Action.ToUpper().ToString();
	const FVector2D LabelSize = HitmenUI::MeasureText(Label, LabelFont);
	const float Total = 30.f + 8.f + LabelSize.X;
	const FVector2D Position(Screen.X - Total * 0.5f, Screen.Y + 10.f);
	HitmenUI::PaintBox(OutDrawElements, LayerId, AllottedGeometry, Position - FVector2D(8.f, 5.f), FVector2D(Total + 16.f, 36.f), FLinearColor(0.f, 0.f, 0.f, 0.55f));
	const FVector2D KeySize = HitmenUI::PaintKey(OutDrawElements, LayerId + 1, AllottedGeometry, Hint.Key.ToString(), Position, 15);
	HitmenUI::PaintText(OutDrawElements, LayerId + 1, AllottedGeometry, Label, Position + FVector2D(KeySize.X + 8.f, (KeySize.Y - LabelSize.Y) * 0.5f), LabelFont,
		FLinearColor(0.55f, 0.85f, 1.f, 1.f));
	return Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 2, InWidgetStyle, bParentEnabled);
}

// =============================================================================================
// Intro countdown
// =============================================================================================

void UHitmenIntroWidget::NativeConstruct()
{
	Super::NativeConstruct();
	const UHitmenMapDefinition* Map = HitmenUI::FindCurrentMap(this);
	MapName = Map ? Map->DisplayName : FText::GetEmpty();
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UHitmenIntroWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const AHitmenGameState* GS = GetWorld() ? GetWorld()->GetGameState<AHitmenGameState>() : nullptr;
	const bool bIntro = GS && GS->GetMatchPhase() == EHitmenMatchPhase::Intro;
	Alpha = FMath::FInterpConstantTo(Alpha, bIntro ? 1.f : 0.f, InDeltaTime, 2.5f);
	// No countdown and no sting: the drop just shows the map name.
}

int32 UHitmenIntroWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	if (Alpha <= 0.01f)
	{
		return LayerId;
	}
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	HitmenUI::PaintGradient(OutDrawElements, LayerId, AllottedGeometry, FVector2D::ZeroVector, FVector2D(Size.X, Size.Y * 0.4f), FLinearColor(0, 0, 0, 0.75f * Alpha), FLinearColor(0, 0, 0, 0), false);
	const FSlateFontInfo Overline = HitmenUI::SpacedFont(18, TEXT("Medium"), 300);
	const FSlateFontInfo Title = HitmenUI::SpacedFont(64, TEXT("Bold"), 40);
	const FString Over = HITMEN_TEXT("Hud.DroppingIn", "DROPPING IN").ToString();
	const FString Name = UHitmenTextSubsystem::Translate(MapName).ToUpper().ToString();
	const FVector2D OverSize = HitmenUI::MeasureText(Over, Overline);
	const FVector2D NameSize = HitmenUI::MeasureText(Name, Title);
	const float Y = Size.Y * 0.08f;
	HitmenUI::PaintText(OutDrawElements, LayerId + 1, AllottedGeometry, Over, FVector2D((Size.X - OverSize.X) * 0.5f, Y), Overline, HitmenUI::TextDim() * FLinearColor(1, 1, 1, Alpha));
	HitmenUI::PaintText(OutDrawElements, LayerId + 1, AllottedGeometry, Name, FVector2D((Size.X - NameSize.X) * 0.5f, Y + 26.f), Title, HitmenUI::Text() * FLinearColor(1, 1, 1, Alpha));
	HitmenUI::PaintBox(OutDrawElements, LayerId + 1, AllottedGeometry, FVector2D(Size.X * 0.5f - 50.f, Y + 26.f + NameSize.Y + 6.f), FVector2D(100.f, 4.f), HitmenUI::Accent() * FLinearColor(1, 1, 1, Alpha));
	return Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 2, InWidgetStyle, bParentEnabled);
}

// =============================================================================================
// Status corner: vehicle health bar (top), reload ring (centre), keycards + "[F] Exit" (bottom right)
// =============================================================================================

void UHitmenStatusCornerWidget::BindEvents()
{
	if (UHitmenUIEventSubsystem* UI = GetUIEvents())
	{
		UI->OnInventoryViewChanged.AddUniqueDynamic(this, &UHitmenStatusCornerWidget::HandleInventory);
		HandleInventory(UI->GetInventoryView());
	}
}

void UHitmenStatusCornerWidget::UnbindEvents()
{
	if (UHitmenUIEventSubsystem* UI = GetUIEvents())
	{
		UI->OnInventoryViewChanged.RemoveAll(this);
	}
}

void UHitmenStatusCornerWidget::HandleInventory(const FHitmenHUDInventoryView& View)
{
	Keycards = View.Keycards;
}

int32 UHitmenStatusCornerWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const UHitmenUIEventSubsystem* UI = GetUIEvents();
	const FHitmenHUDVehicleView Vehicle = UI ? UI->GetVehicleView() : FHitmenHUDVehicleView();
	const float Margin = 28.f;
	const FSlateFontInfo SmallFont = HitmenUI::SpacedFont(13, TEXT("Medium"), 120);
	const FSlateFontInfo TitleFont = HitmenUI::SpacedFont(15, TEXT("SemiBold"), 160);

	if (Vehicle.bActive)
	{
		// Health: a bar at the top centre, under the compass.
		const FVector2D BarSize(420.f, 8.f);
		const FVector2D BarPos((Size.X - BarSize.X) * 0.5f, 86.f);
		const FString Title = Vehicle.Name.ToUpper().ToString();
		const FVector2D TitleSize = HitmenUI::MeasureText(Title, TitleFont);
		HitmenUI::PaintText(OutDrawElements, LayerId + 1, AllottedGeometry, Title, FVector2D((Size.X - TitleSize.X) * 0.5f, BarPos.Y - TitleSize.Y - 4.f), TitleFont, HitmenUI::Text());
		HitmenUI::PaintBox(OutDrawElements, LayerId, AllottedGeometry, BarPos - FVector2D(2.f), BarSize + FVector2D(4.f), FLinearColor(0.f, 0.f, 0.f, 0.55f));
		const FLinearColor Fill = Vehicle.Health < 0.3f ? HitmenUI::Accent() : HitmenUI::Text();
		HitmenUI::PaintBox(OutDrawElements, LayerId + 1, AllottedGeometry, BarPos, FVector2D(BarSize.X * FMath::Clamp(Vehicle.Health, 0.f, 1.f), BarSize.Y), Fill);

		// Reload: a ring around the crosshair that closes when the cannon is ready.
		if (Vehicle.Reload >= 0.f && Vehicle.Reload < 1.f)
		{
			const FVector2D Center = Size * 0.5f;
			HitmenUI::PaintArc(OutDrawElements, LayerId, AllottedGeometry, Center, 30.f, 0.f, 360.f, FLinearColor(1.f, 1.f, 1.f, 0.18f), 3.f, 48);
			HitmenUI::PaintArc(OutDrawElements, LayerId + 1, AllottedGeometry, Center, 30.f, 0.f, 360.f * Vehicle.Reload, HitmenUI::Text(), 3.f, 48);
		}
	}

	// Bottom right, from the bottom up: a small plain hint ("F  Throw" while aiming), "[F] Exit" while driving, then
	// the keycards.
	float Bottom = Size.Y - Margin;
	if (UI && !UI->GetCornerHint().IsEmpty())
	{
		const FString Hint = UI->GetCornerHint().ToString();
		const FSlateFontInfo HintFont = HitmenUI::SpacedFont(15, TEXT("Medium"), 80);
		const FVector2D HintSize = HitmenUI::MeasureText(Hint, HintFont);
		HitmenUI::PaintText(OutDrawElements, LayerId + 1, AllottedGeometry, Hint, FVector2D(Size.X - Margin - HintSize.X, Bottom - HintSize.Y), HintFont,
			FLinearColor(0.9f, 0.9f, 0.9f, 0.8f));
		Bottom -= HintSize.Y + 10.f;
	}
	if (Vehicle.bActive)
	{
		const FString Label = HITMEN_TEXT("Hud.Exit", "EXIT").ToString();
		const FSlateFontInfo LabelFont = HitmenUI::SpacedFont(19, TEXT("SemiBold"), 60);
		const FVector2D LabelSize = HitmenUI::MeasureText(Label, LabelFont);
		const float RowHeight = 30.f;
		const UHitmenUIEventSubsystem* KeyUI = GetUIEvents();
		const FString Key = KeyUI ? KeyUI->GetKeyLabel(EHitmenKeyLabel::Interact) : FString(TEXT("F"));
		const float KeyWidth = FMath::Max(17.f * 1.55f, HitmenUI::MeasureText(Key, HitmenUI::Font(17, TEXT("SemiBold"))).X + 17.f * 0.9f);
		const float Width = KeyWidth + 10.f + LabelSize.X;
		const FVector2D Pos(Size.X - Margin - Width, Bottom - RowHeight);
		const FVector2D KeySize = HitmenUI::PaintKey(OutDrawElements, LayerId + 1, AllottedGeometry, Key, Pos, 17, 1.f);
		HitmenUI::PaintText(OutDrawElements, LayerId + 1, AllottedGeometry, Label, Pos + FVector2D(KeySize.X + 10.f, (KeySize.Y - LabelSize.Y) * 0.5f), LabelFont, HitmenUI::Text());
		Bottom -= RowHeight + 10.f;
	}
	for (int32 Index = Keycards.Num() - 1; Index >= 0; --Index)
	{
		const FString Label = FText::Format(HITMEN_TEXT("Hud.Keycard", "KEYCARD {0}"), FText::AsNumber(Keycards[Index])).ToString();
		const FVector2D LabelSize = HitmenUI::MeasureText(Label, SmallFont);
		const FVector2D ChipSize(LabelSize.X + 22.f, 22.f);
		const FVector2D ChipPos(Size.X - Margin - ChipSize.X, Bottom - ChipSize.Y);
		HitmenUI::PaintBox(OutDrawElements, LayerId, AllottedGeometry, ChipPos, ChipSize, FLinearColor(0.08f, 0.32f, 0.85f, 0.85f));
		HitmenUI::PaintText(OutDrawElements, LayerId + 1, AllottedGeometry, Label, ChipPos + FVector2D(11.f, (22.f - LabelSize.Y) * 0.5f), SmallFont, HitmenUI::Text());
		Bottom -= ChipSize.Y + 6.f;
	}
	return Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 2, InWidgetStyle, bParentEnabled);
}
