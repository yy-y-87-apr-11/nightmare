// Copyright Epic Games, Inc. All Rights Reserved.
#include "NightmareGothicOrnamentWidget.h"
#include "Rendering/DrawElements.h"
#include "Styling/SlateBrush.h"
#include "Widgets/Layout/SSpacer.h"
#include "Engine/Texture2D.h"
#include "Misc/App.h"
#include "Widgets/SWidget.h"

void UNightmareGothicOrnamentWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (Mode != ENightmareGothicOrnamentMode::MenuBackdrop
		|| GetVisibility() == ESlateVisibility::Collapsed)
	{
		return;
	}
	// The menu pauses the world, so InDeltaTime can be 0; poll real
	// time like UNightmareMusicSubsystem does. Paint reads the same
	// real clock, so phase stays continuous across pauses.
	RepaintAccumulator += FApp::GetDeltaTime();
	if (RepaintAccumulator >= 1.0f / 30.0f)
	{
		RepaintAccumulator = 0.0f;
		TakeWidget()->Invalidate(EInvalidateWidgetReason::Paint);
	}
}

TSharedRef<SWidget> UNightmareGothicOrnamentWidget::RebuildWidget()
{
	return SNew(SSpacer);
}

namespace
{
	const FLinearColor Brass(0.62f, 0.47f, 0.22f, 0.95f);
	const FLinearColor BrassDim(0.38f, 0.29f, 0.15f, 0.8f);
	const FLinearColor Blood(0.55f, 0.05f, 0.06f, 0.95f);
	const FLinearColor BloodDim(0.32f, 0.03f, 0.04f, 0.85f);
	const FLinearColor Parchment(0.84f, 0.78f, 0.62f, 0.9f);
	const FLinearColor TealGlass(0.10f, 0.28f, 0.30f, 0.55f);
	const FLinearColor AmberGlass(0.55f, 0.34f, 0.10f, 0.5f);

	// Relief sprite cache: one load attempt per motif per process.
	// Missing asset (bake not imported yet) -> nullptr -> line art.
	UTexture2D* ReliefTexture(const TCHAR* Motif)
	{
		static TMap<FString, TWeakObjectPtr<UTexture2D>> Cache;
		const FString Key(Motif);
		if (TWeakObjectPtr<UTexture2D>* Found = Cache.Find(Key))
		{
			return Found->Get();
		}
		const FString Path = FString::Printf(
			TEXT("/Game/UI/Gothic/T_Gothic_%s_Relief"), Motif);
		UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, *Path);
		Cache.Add(Key, Tex);
		return Tex;
	}

	struct FPainter
	{
		const FGeometry& Geo;
		FSlateWindowElementList& Out;
		int32 Layer;
		// Real-clock seconds (wrapped hourly); 0 for static modes.
		float Time = 0.0f;
		FVector2D CanvasSize = FVector2D::ZeroVector;
		void Lines(const TArray<FVector2D>& Pts, const FLinearColor& C, float Thick = 1.5f) const
		{
			if (Pts.Num() >= 2)
				FSlateDrawElement::MakeLines(Out, Layer, Geo.ToPaintGeometry(), Pts,
					ESlateDrawEffect::None, C, true, Thick);
		}
		void Box(FVector2D Pos, FVector2D Size, const FLinearColor& C, float Radius = 0.0f) const
		{
			FSlateBrush Brush;
			Brush.DrawAs = Radius > 0 ? ESlateBrushDrawType::RoundedBox : ESlateBrushDrawType::Box;
			Brush.TintColor = FSlateColor(C);
			if (Radius > 0)
				Brush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(Radius, Radius, Radius, Radius),
					FSlateColor(FLinearColor::Transparent), 0.0f);
			FSlateDrawElement::MakeBox(Out, Layer,
				Geo.ToPaintGeometry(Size, FSlateLayoutTransform(Pos)), &Brush,
				ESlateDrawEffect::None, C);
		}
		bool Sprite(const TCHAR* Motif, FVector2D Pos, FVector2D Size,
			float Alpha = 1.0f) const
		{
			UTexture2D* Tex = ReliefTexture(Motif);
			if (!Tex)
			{
				return false;
			}
			FSlateBrush Brush;
			Brush.SetResourceObject(Tex);
			Brush.DrawAs = ESlateBrushDrawType::Image;
			Brush.TintColor = FSlateColor(FLinearColor(1, 1, 1, Alpha));
			FSlateDrawElement::MakeBox(Out, Layer,
				Geo.ToPaintGeometry(Size, FSlateLayoutTransform(Pos)),
				&Brush, ESlateDrawEffect::None,
				FLinearColor(1, 1, 1, Alpha));
			return true;
		}
		void Circle(FVector2D Center, float R, const FLinearColor& C, float Thick = 1.5f, int32 Seg = 48) const
		{
			TArray<FVector2D> Pts;
			for (int32 i = 0; i <= Seg; ++i)
			{
				const float A = 2.0f * PI * i / Seg;
				Pts.Add(Center + FVector2D(FMath::Cos(A), FMath::Sin(A)) * R);
			}
			Lines(Pts, C, Thick);
		}
		void Diamond(FVector2D Center, float R, const FLinearColor& C, float Thick = 1.5f) const
		{
			Lines({Center + FVector2D(0, -R), Center + FVector2D(R * 0.65f, 0),
				Center + FVector2D(0, R), Center + FVector2D(-R * 0.65f, 0),
				Center + FVector2D(0, -R)}, C, Thick);
		}
		// Pointed (lancet) arch outline: vertical jambs + two arcs meeting at apex.
		void PointedArch(float X, float Y, float W, float H, const FLinearColor& C, float Thick = 2.0f) const
		{
			TArray<FVector2D> Pts;
			const float SpringY = Y + H * 0.34f; // where arcs start
			Pts.Add(FVector2D(X, Y + H));
			Pts.Add(FVector2D(X, SpringY));
			for (int32 i = 1; i <= 16; ++i)
			{
				const float T = i / 16.0f;
				// Quadratic bezier left jamb -> apex, control near top-left.
				const FVector2D P0(X, SpringY), P1(X + W * 0.06f, Y + H * 0.02f), P2(X + W * 0.5f, Y);
				Pts.Add((1 - T) * (1 - T) * P0 + 2 * (1 - T) * T * P1 + T * T * P2);
			}
			for (int32 i = 1; i <= 16; ++i)
			{
				const float T = i / 16.0f;
				const FVector2D P0(X + W * 0.5f, Y), P1(X + W * 0.94f, Y + H * 0.02f), P2(X + W, SpringY);
				Pts.Add((1 - T) * (1 - T) * P0 + 2 * (1 - T) * T * P1 + T * T * P2);
			}
			Pts.Add(FVector2D(X + W, Y + H));
			Lines(Pts, C, Thick);
		}
		void RoseWindow(FVector2D Center, float R, float Rotation = 0.0f) const
		{
			Circle(Center, R, Brass, 2.5f, 64);
			Circle(Center, R * 0.82f, BrassDim, 1.2f, 64);
			Circle(Center, R * 0.30f, Blood, 2.0f, 40);
			Diamond(Center, R * 0.20f, Parchment, 1.5f);
			for (int32 i = 0; i < 12; ++i)
			{
				const float A = Rotation + 2.0f * PI * i / 12.0f;
				const FVector2D Dir(FMath::Cos(A), FMath::Sin(A));
				Lines({Center + Dir * R * 0.30f, Center + Dir * R * 0.82f}, BrassDim, 1.2f);
				const FVector2D Petal = Center + Dir * R * 0.58f;
				Circle(Petal, R * 0.20f, i % 3 == 0 ? BloodDim : (i % 3 == 1 ? TealGlass : AmberGlass), 1.4f, 28);
			}
		}
		// Slow-turning outer tracery: tick ring + orbiting diamonds.
		// Drawn over the static relief sprite so the rose window still
		// visibly creeps (one turn in ~5 minutes) in the menu.
		void RotatingTraceryRing(FVector2D Center, float R, float Rotation) const
		{
			Circle(Center, R, BrassDim, 1.2f, 64);
			for (int32 i = 0; i < 24; ++i)
			{
				const float A = Rotation + 2.0f * PI * i / 24.0f;
				const FVector2D Dir(FMath::Cos(A), FMath::Sin(A));
				Lines({Center + Dir * R * 0.94f, Center + Dir * R * 1.06f},
					i % 6 == 0 ? Brass : BrassDim, 1.3f);
			}
			for (int32 i = 0; i < 6; ++i)
			{
				const float A = -Rotation * 1.6f + 2.0f * PI * i / 6.0f;
				const FVector2D Dir(FMath::Cos(A), FMath::Sin(A));
				Diamond(Center + Dir * R * 1.13f, R * 0.07f,
					i % 2 == 0 ? BloodDim : Brass, 1.2f);
			}
		}
		// One soft horizontal fog bank drifting across the backdrop.
		// Two overlapping rounded slabs wrap around the screen width;
		// alpha is low enough to sit behind the menu column.
		void FogBand(float Y, float Height, float Speed, float Phase, float Alpha) const
		{
			const float BandW = CanvasSize.X * 0.85f;
			const float Travel = CanvasSize.X + BandW;
			for (int32 i = 0; i < 2; ++i)
			{
				float X = FMath::Fmod(Time * Speed + Phase + i * Travel * 0.5f, Travel);
				if (X < 0.0f)
				{
					X += Travel;
				}
				X -= BandW;
				const float Bob = FMath::Sin(Time * 0.11f + Phase + i * 2.1f) * Height * 0.16f;
				Box(FVector2D(X, Y + Bob), FVector2D(BandW, Height),
					FLinearColor(0.42f, 0.50f, 0.58f, Alpha), Height * 0.5f);
				Box(FVector2D(X + BandW * 0.18f, Y + Bob - Height * 0.22f),
					FVector2D(BandW * 0.64f, Height * 0.72f),
					FLinearColor(0.48f, 0.56f, 0.64f, Alpha * 0.7f), Height * 0.36f);
			}
		}
		// Rising dust motes catching candle/moon light: deterministic
		// per-mote seeds, slow rise with wrap, sideways sway, twinkle.
		void DustMotes(int32 Count) const
		{
			uint32 Seed = 987654321u;
			auto Rand = [&Seed]() { Seed = Seed * 1664525u + 1013904223u; return (Seed >> 8) / float(1 << 24); };
			for (int32 i = 0; i < Count; ++i)
			{
				const float BaseX = Rand();
				const float BaseY = Rand();
				const float Rise = 0.008f + Rand() * 0.020f; // screen-heights/sec
				const float SwayPhase = Rand() * 2.0f * PI;
				const float TwinklePhase = Rand() * 2.0f * PI;
				float YFrac = FMath::Fmod(BaseY - Time * Rise, 1.0f);
				if (YFrac < 0.0f)
				{
					YFrac += 1.0f;
				}
				const float X = BaseX * CanvasSize.X
					+ FMath::Sin(Time * 0.35f + SwayPhase) * 16.0f;
				const float Twinkle = 0.35f + 0.65f
					* (0.5f + 0.5f * FMath::Sin(Time * 1.7f + TwinklePhase));
				const float S = 1.4f + Twinkle * 1.8f;
				Box(FVector2D(X, YFrac * CanvasSize.Y), FVector2D(S, S),
					FLinearColor(0.92f, 0.80f, 0.55f, 0.30f * Twinkle), S * 0.5f);
			}
		}
		void ThornVine(float X, float Y0, float Y1, float Phase, float Dir) const
		{
			TArray<FVector2D> Pts;
			const int32 Seg = 42;
			for (int32 i = 0; i <= Seg; ++i)
			{
				const float T = i / float(Seg);
				Pts.Add(FVector2D(X + FMath::Sin(Phase + T * 9.0f) * 14.0f, FMath::Lerp(Y0, Y1, T)));
			}
			Lines(Pts, FLinearColor(0.16f, 0.20f, 0.13f, 0.9f), 2.2f);
			for (int32 i = 2; i < Seg; i += 3)
			{
				const FVector2D P = Pts[i];
				const float S = (i % 2 == 0 ? 1.0f : -1.0f) * Dir;
				Lines({P, P + FVector2D(16.0f * S, -10.0f), P + FVector2D(5.0f * S, 2.0f)},
					FLinearColor(0.30f, 0.34f, 0.20f, 0.9f), 1.4f); // thorn
				if (i % 6 == 2)
					Diamond(P + FVector2D(20.0f * S, 8.0f), 7.0f, BloodDim, 1.2f); // berry
			}
		}
		void Candle(FVector2D Base, float Scale, float Phase = 0.0f) const
		{
			// Layered-sine flicker (no RNG state to keep): each candle
			// gets its own Phase so the pair never pulses in sync.
			const float Flicker = FMath::Clamp(0.86f
				+ 0.10f * FMath::Sin(Time * 10.7f + Phase)
				+ 0.07f * FMath::Sin(Time * 23.3f + Phase * 1.7f)
				+ 0.05f * FMath::Sin(Time * 3.1f + Phase * 0.6f), 0.62f, 1.12f);
			const float Lean = FMath::Sin(Time * 6.3f + Phase) * 3.2f
				+ FMath::Sin(Time * 13.9f + Phase * 2.3f) * 1.4f;
			// Glow, wax body, drips, flame teardrop.
			Box(Base + FVector2D(-46, -118) * Scale * Flicker,
				FVector2D(92, 92) * Scale * Flicker,
				FLinearColor(0.85f, 0.55f, 0.18f, 0.10f * Flicker), 46.0f * Scale * Flicker);
			Box(Base + FVector2D(-30, -102) * Scale, FVector2D(60, 60) * Scale,
				FLinearColor(0.95f, 0.68f, 0.25f, 0.12f * Flicker), 30.0f * Scale);
			Box(Base + FVector2D(-7, -52) * Scale, FVector2D(14, 52) * Scale,
				FLinearColor(0.78f, 0.72f, 0.58f, 0.95f), 3.0f * Scale);
			Lines({Base + FVector2D(-16, 0) * Scale, Base + FVector2D(16, 0) * Scale}, Brass, 3.0f);
			Lines({Base + FVector2D(0, 0), Base + FVector2D(0, -8) * Scale}, Brass, 2.0f);
			TArray<FVector2D> Flame;
			for (int32 i = 0; i <= 20; ++i)
			{
				const float T = i / 20.0f;
				const float A = 2.0f * PI * T;
				const float R = FMath::Sin(PI * T) * 8.0f;
				Flame.Add(Base + FVector2D(FMath::Sin(A) * R + Lean * T,
					-52.0f - T * 34.0f * Flicker + FMath::Cos(A) * 4.0f) * Scale);
			}
			Lines(Flame, FLinearColor(1.0f, 0.72f, 0.28f, 0.95f), 2.0f);
			Diamond(Base + FVector2D(Lean * 0.55f, -66.0f * Flicker) * Scale,
				7.0f * Scale, FLinearColor(1.0f, 0.88f, 0.55f, 0.95f), 1.5f);
		}
		void BloodDrip(FVector2D Top, float Len) const
		{
			Lines({Top, Top + FVector2D(0, Len)}, Blood, 2.5f);
			Diamond(Top + FVector2D(0, Len + 6.0f), 6.0f, Blood, 2.0f);
			Circle(Top + FVector2D(0, Len + 6.0f), 3.0f, Blood, 2.0f, 16);
		}
		void RuneTick(FVector2D P, int32 Kind, const FLinearColor& C) const
		{
			switch (Kind % 4)
			{
			case 0: Diamond(P, 7.0f, C, 1.3f); break;
			case 1: Lines({P + FVector2D(0, -8), P + FVector2D(0, 8), P + FVector2D(6, 2)}, C, 1.3f); break;
			case 2: Lines({P + FVector2D(-6, 7), P + FVector2D(0, -8), P + FVector2D(6, 7),
					P + FVector2D(-4, 1), P + FVector2D(4, 1)}, C, 1.3f); break;
			default: Circle(P, 6.0f, C, 1.3f, 20);
				Lines({P + FVector2D(0, -6), P + FVector2D(0, 6)}, C, 1.3f); break;
			}
		}
		void Speckle(FVector2D Size, int32 Count, float Alpha) const
		{
			uint32 Seed = 1234567;
			auto Rand = [&Seed]() { Seed = Seed * 1664525u + 1013904223u; return (Seed >> 8) / float(1 << 24); };
			for (int32 i = 0; i < Count; ++i)
			{
				const float S = 1.0f + Rand() * 2.2f;
				Box(FVector2D(Rand() * Size.X, Rand() * Size.Y), FVector2D(S, S),
					FLinearColor(0.80f, 0.72f, 0.52f, Alpha * (0.4f + Rand() * 0.6f)));
			}
		}
	};
}

int32 UNightmareGothicOrnamentWidget::NativePaint(const FPaintArgs& Args,
	const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId,
	const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	FPainter P{AllottedGeometry, OutDrawElements, LayerId};
	P.CanvasSize = Size;
	if (Mode == ENightmareGothicOrnamentMode::MenuBackdrop)
	{
		P.Time = static_cast<float>(FMath::Fmod(FApp::GetCurrentTime(), 3600.0));
	}
	const float T = P.Time;
	const float W = Size.X, H = Size.Y;

	if (Mode == ENightmareGothicOrnamentMode::Divider)
	{
		const float CY = H * 0.5f;
		if (P.Sprite(TEXT("ThornVine"), FVector2D(W * 0.18f, CY - H * 0.5f),
				FVector2D(W * 0.64f, H)))
		{
			return LayerId + 1;
		}
		P.Lines({FVector2D(0, CY), FVector2D(W * 0.40f, CY)}, BrassDim, 1.5f);
		P.Lines({FVector2D(W * 0.60f, CY), FVector2D(W, CY)}, BrassDim, 1.5f);
		P.Diamond(FVector2D(W * 0.5f, CY), 9.0f, Blood, 2.0f);
		P.Diamond(FVector2D(W * 0.44f, CY), 5.0f, Brass, 1.3f);
		P.Diamond(FVector2D(W * 0.56f, CY), 5.0f, Brass, 1.3f);
		P.BloodDrip(FVector2D(W * 0.5f, CY + 8.0f), 6.0f);
		return LayerId + 1;
	}

	if (Mode == ENightmareGothicOrnamentMode::HudFrame)
	{
		// Pointed-arch frame around the top-left HUD cluster + rose medallion,
		// thorn corners, blood drips, centre crosshair diamond.
		const float FX = 16.0f, FY = 6.0f, FW = 292.0f, FH = 300.0f;
		const bool bReliefFrame = P.Sprite(TEXT("HudCornerFrame"),
			FVector2D(FX - 10.0f, FY - 4.0f), FVector2D(FW + 20.0f, FH + 16.0f));
		if (!bReliefFrame)
		{
		P.PointedArch(FX, FY, FW, FH, Brass, 2.2f);
		P.PointedArch(FX + 7, FY + 10, FW - 14, FH - 10, BrassDim, 1.1f);
		P.RoseWindow(FVector2D(FX + FW * 0.5f, FY + 32.0f), 24.0f);
		P.ThornVine(FX + 4, FY + 86, FY + FH - 8, 0.5f, 1.0f);
		P.ThornVine(FX + FW - 4, FY + 86, FY + FH - 8, 2.4f, -1.0f);
		for (int32 i = 0; i < 5; ++i)
			P.RuneTick(FVector2D(FX + 36 + i * 55.0f, FY + FH + 14.0f), i, BrassDim);
		P.BloodDrip(FVector2D(FX + 52, FY + FH), 16.0f);
		P.BloodDrip(FVector2D(FX + FW - 64, FY + FH), 24.0f);
		}
		// Crosshair: diamond + ticks (replaces plain '+').
		const FVector2D C(W * 0.5f, H * 0.5f);
		P.Diamond(C, 9.0f, FLinearColor(0.84f, 0.78f, 0.62f, 0.75f), 1.3f);
		P.Lines({C + FVector2D(-20, 0), C + FVector2D(-12, 0)}, Parchment, 1.5f);
		P.Lines({C + FVector2D(12, 0), C + FVector2D(20, 0)}, Parchment, 1.5f);
		P.Lines({C + FVector2D(0, -20), C + FVector2D(0, -12)}, Parchment, 1.5f);
		P.Lines({C + FVector2D(0, 12), C + FVector2D(0, 20)}, Parchment, 1.5f);
		return LayerId + 1;
	}

	// MenuBackdrop: full gothic chapel facade, animated procedurally:
	// moonlight halo breathing behind the rose window, fog banks
	// drifting at three depths, candle flicker, slow tracery rotation
	// and rising dust. All original line/box drawing; the relief
	// sprites underneath are the existing ZBrush-baked motifs.
	const float MoonBreath = 0.5f + 0.5f * FMath::Sin(T * 0.13f);
	P.Box(FVector2D::ZeroVector, Size, FLinearColor(0.008f, 0.012f, 0.016f, 1.0f));
	for (int32 i = 0; i < 24; ++i) // vertical gradient bands
	{
		const float Band = i / 23.0f;
		P.Box(FVector2D(0, H * Band), FVector2D(W, H / 24.0f + 1),
			FLinearColor(0.010f + 0.020f * Band, 0.016f + 0.022f * Band,
				0.020f + 0.018f * Band + 0.010f * MoonBreath * (1.0f - Band), 0.55f));
	}
	// Static grain kept sparse: the backdrop now repaints at 30 Hz,
	// so per-paint element count matters (was 420 speckles).
	P.Speckle(Size, 180, 0.10f);
	// Far fog bank behind the facade + moon disc drifting slowly
	// behind the rose window, its halo breathing with MoonBreath.
	P.FogBand(H * 0.30f, H * 0.16f, 9.0f, 120.0f, 0.045f);
	{
		const float RR = FMath::Min(W, H) * 0.105f;
		const FVector2D RoseCentre(W * 0.5f, H * 0.145f);
		const FVector2D MoonCentre = RoseCentre
			+ FVector2D(FMath::Sin(T * 0.021f) * W * 0.045f, FMath::Cos(T * 0.017f) * H * 0.012f);
		const float HaloR = RR * (1.85f + 0.18f * MoonBreath);
		P.Box(MoonCentre - FVector2D(HaloR, HaloR), FVector2D(HaloR, HaloR) * 2.0f,
			FLinearColor(0.55f, 0.65f, 0.85f, 0.05f + 0.045f * MoonBreath), HaloR);
		const float MoonR = RR * 1.28f;
		P.Box(MoonCentre - FVector2D(MoonR, MoonR), FVector2D(MoonR, MoonR) * 2.0f,
			FLinearColor(0.72f, 0.79f, 0.92f, 0.10f + 0.07f * MoonBreath), MoonR);
		// Cloud shadow creeping across the moon disc.
		P.FogBand(MoonCentre.Y - MoonR * 0.4f, MoonR * 0.55f, 14.0f, 700.0f, 0.05f);
	}
	// Central candle-glow halo behind title, gently unsteady.
	{
		const float HaloFlicker = 0.9f + 0.1f * FMath::Sin(T * 7.9f)
			+ 0.05f * FMath::Sin(T * 17.3f + 1.3f);
		P.Box(FVector2D(W * 0.5f - H * 0.46f, -H * 0.18f), FVector2D(H * 0.92f, H * 0.92f),
			FLinearColor(0.80f, 0.52f, 0.16f, 0.07f * HaloFlicker), H * 0.46f);
	}
	// Rose window high centre, behind/above title. The tracery creeps
	// at ~1.2 deg/sec; over the relief sprite a rotating ring carries
	// the motion, the procedural window rotates its own spokes.
	{
		const float RR = FMath::Min(W, H) * 0.105f;
		const FVector2D RoseCentre(W * 0.5f, H * 0.145f);
		const float Rotation = T * 0.021f;
		if (!P.Sprite(TEXT("RoseWindow"),
				FVector2D(W * 0.5f - RR, H * 0.145f - RR),
				FVector2D(RR * 2.0f, RR * 2.0f)))
		{
			P.RoseWindow(RoseCentre, RR, Rotation);
		}
		P.RotatingTraceryRing(RoseCentre, RR * 1.10f, Rotation);
	}
	// Flanking lancet windows with tracery + stained panes.
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float AW = W * 0.13f, AH = H * 0.78f;
		const float AX = Side == 0 ? W * 0.045f : W * 0.955f - AW;
		const float AY = H * 0.10f;
		if (P.Sprite(TEXT("PointedArch"), FVector2D(AX, AY),
				FVector2D(AW, AH), 0.92f))
		{
			P.Candle(FVector2D(AX + AW * 0.5f, H * 0.965f),
				FMath::Clamp(H / 720.0f, 0.7f, 1.4f), Side == 0 ? 0.0f : 2.7f);
			continue;
		}
		P.PointedArch(AX, AY, AW, AH, Brass, 2.6f);
		P.PointedArch(AX + 9, AY + 14, AW - 18, AH - 14, BrassDim, 1.2f);
		P.Lines({FVector2D(AX + AW * 0.5f, AY + AH * 0.06f), FVector2D(AX + AW * 0.5f, AY + AH)}, BrassDim, 1.4f);
		for (int32 r = 1; r <= 4; ++r)
		{
			const float Y = AY + AH * (0.22f + r * 0.16f);
			P.Lines({FVector2D(AX + 6, Y), FVector2D(AX + AW - 6, Y)}, BrassDim, 1.1f);
			P.Circle(FVector2D(AX + AW * 0.5f, Y - AH * 0.07f), AW * 0.16f,
				r % 2 ? TealGlass : BloodDim, 1.4f, 28);
		}
		P.Candle(FVector2D(AX + AW * 0.5f, H * 0.965f),
			FMath::Clamp(H / 720.0f, 0.7f, 1.4f), Side == 0 ? 0.0f : 2.7f);
	}
	// Central pointed arch framing the menu column.
	const float CW = FMath::Min(W * 0.56f, 760.0f);
	P.PointedArch(W * 0.5f - CW * 0.5f, H * 0.035f, CW, H * 0.93f, Brass, 2.4f);
	P.PointedArch(W * 0.5f - CW * 0.5f + 10, H * 0.035f + 14, CW - 20, H * 0.93f - 14, BrassDim, 1.1f);
	// Thorn vines inside central arch edges.
	P.ThornVine(W * 0.5f - CW * 0.5f + 16, H * 0.30f, H * 0.94f,
		1.1f + 0.16f * FMath::Sin(T * 0.35f), 1.0f);
	P.ThornVine(W * 0.5f + CW * 0.5f - 16, H * 0.30f, H * 0.94f,
		3.6f + 0.16f * FMath::Sin(T * 0.29f + 1.9f), -1.0f);
	// Rune ticks + blood drips along the top.
	for (int32 i = 0; i < 9; ++i)
		P.RuneTick(FVector2D(W * 0.5f + (i - 4) * CW * 0.10f, H * 0.055f), i, BrassDim);
	P.BloodDrip(FVector2D(W * 0.5f - CW * 0.30f, H * 0.10f),
		H * 0.045f * (0.92f + 0.08f * FMath::Sin(T * 0.45f)));
	P.BloodDrip(FVector2D(W * 0.5f + CW * 0.34f, H * 0.085f),
		H * 0.065f * (0.92f + 0.08f * FMath::Sin(T * 0.38f + 2.2f)));
	P.Sprite(TEXT("BloodDrop"),
		FVector2D(W * 0.5f - CW * 0.5f - 26.0f, H * 0.30f),
		FVector2D(52.0f, 74.0f), 0.95f);
	P.Sprite(TEXT("BloodDrop"),
		FVector2D(W * 0.5f + CW * 0.5f - 26.0f, H * 0.30f),
		FVector2D(52.0f, 74.0f), 0.95f);
	// Floor line + corner flourishes.
	P.Lines({FVector2D(W * 0.03f, H * 0.965f), FVector2D(W * 0.97f, H * 0.965f)}, BrassDim, 1.6f);
	for (int32 i = 0; i < 4; ++i)
	{
		const float X = (i % 2 == 0) ? 26.0f : W - 26.0f;
		const float Y = (i < 2) ? 26.0f : H - 26.0f;
		P.Diamond(FVector2D(X, Y), 11.0f, Brass, 1.6f);
		P.Diamond(FVector2D(X, Y), 5.0f, Blood, 1.4f);
	}
	// Foreground atmosphere over the facade (still behind the menu
	// column, which is a sibling widget): mid + floor fog banks
	// drifting opposite ways, and dust motes rising through it.
	P.FogBand(H * 0.62f, H * 0.13f, -16.0f, 300.0f, 0.040f);
	P.FogBand(H * 0.88f, H * 0.15f, 22.0f, 900.0f, 0.055f);
	P.DustMotes(64);
	return LayerId + 1;
}
