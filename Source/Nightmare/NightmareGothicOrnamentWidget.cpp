// Copyright Epic Games, Inc. All Rights Reserved.
#include "NightmareGothicOrnamentWidget.h"
#include "Rendering/DrawElements.h"
#include "Styling/SlateBrush.h"
#include "Widgets/SNullWidget.h"

TSharedRef<SWidget> UNightmareGothicOrnamentWidget::RebuildWidget()
{
	return SNullWidget::NullWidget;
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

	struct FPainter
	{
		const FGeometry& Geo;
		FSlateWindowElementList& Out;
		int32 Layer;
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
		void RoseWindow(FVector2D Center, float R) const
		{
			Circle(Center, R, Brass, 2.5f, 64);
			Circle(Center, R * 0.82f, BrassDim, 1.2f, 64);
			Circle(Center, R * 0.30f, Blood, 2.0f, 40);
			Diamond(Center, R * 0.20f, Parchment, 1.5f);
			for (int32 i = 0; i < 12; ++i)
			{
				const float A = 2.0f * PI * i / 12.0f;
				const FVector2D Dir(FMath::Cos(A), FMath::Sin(A));
				Lines({Center + Dir * R * 0.30f, Center + Dir * R * 0.82f}, BrassDim, 1.2f);
				const FVector2D Petal = Center + Dir * R * 0.58f;
				Circle(Petal, R * 0.20f, i % 3 == 0 ? BloodDim : (i % 3 == 1 ? TealGlass : AmberGlass), 1.4f, 28);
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
		void Candle(FVector2D Base, float Scale) const
		{
			// Glow, wax body, drips, flame teardrop.
			Box(Base + FVector2D(-46, -118) * Scale, FVector2D(92, 92) * Scale,
				FLinearColor(0.85f, 0.55f, 0.18f, 0.10f), 46.0f * Scale);
			Box(Base + FVector2D(-30, -102) * Scale, FVector2D(60, 60) * Scale,
				FLinearColor(0.95f, 0.68f, 0.25f, 0.12f), 30.0f * Scale);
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
				Flame.Add(Base + FVector2D(FMath::Sin(A) * R, -52.0f - T * 34.0f + FMath::Cos(A) * 4.0f) * Scale);
			}
			Lines(Flame, FLinearColor(1.0f, 0.72f, 0.28f, 0.95f), 2.0f);
			Diamond(Base + FVector2D(0, -66) * Scale, 7.0f * Scale, FLinearColor(1.0f, 0.88f, 0.55f, 0.95f), 1.5f);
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
	const float W = Size.X, H = Size.Y;

	if (Mode == ENightmareGothicOrnamentMode::Divider)
	{
		const float CY = H * 0.5f;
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
		P.PointedArch(FX, FY, FW, FH, Brass, 2.2f);
		P.PointedArch(FX + 7, FY + 10, FW - 14, FH - 10, BrassDim, 1.1f);
		P.RoseWindow(FVector2D(FX + FW * 0.5f, FY + 32.0f), 24.0f);
		P.ThornVine(FX + 4, FY + 86, FY + FH - 8, 0.5f, 1.0f);
		P.ThornVine(FX + FW - 4, FY + 86, FY + FH - 8, 2.4f, -1.0f);
		for (int32 i = 0; i < 5; ++i)
			P.RuneTick(FVector2D(FX + 36 + i * 55.0f, FY + FH + 14.0f), i, BrassDim);
		P.BloodDrip(FVector2D(FX + 52, FY + FH), 16.0f);
		P.BloodDrip(FVector2D(FX + FW - 64, FY + FH), 24.0f);
		// Crosshair: diamond + ticks (replaces plain '+').
		const FVector2D C(W * 0.5f, H * 0.5f);
		P.Diamond(C, 9.0f, FLinearColor(0.84f, 0.78f, 0.62f, 0.75f), 1.3f);
		P.Lines({C + FVector2D(-20, 0), C + FVector2D(-12, 0)}, Parchment, 1.5f);
		P.Lines({C + FVector2D(12, 0), C + FVector2D(20, 0)}, Parchment, 1.5f);
		P.Lines({C + FVector2D(0, -20), C + FVector2D(0, -12)}, Parchment, 1.5f);
		P.Lines({C + FVector2D(0, 12), C + FVector2D(0, 20)}, Parchment, 1.5f);
		return LayerId + 1;
	}

	// MenuBackdrop: full gothic chapel facade.
	P.Box(FVector2D::ZeroVector, Size, FLinearColor(0.008f, 0.012f, 0.016f, 1.0f));
	for (int32 i = 0; i < 24; ++i) // vertical gradient bands
	{
		const float T = i / 23.0f;
		P.Box(FVector2D(0, H * T), FVector2D(W, H / 24.0f + 1),
			FLinearColor(0.010f + 0.020f * T, 0.016f + 0.022f * T, 0.020f + 0.018f * T, 0.55f));
	}
	P.Speckle(Size, 420, 0.10f);
	// Central candle-glow halo behind title.
	P.Box(FVector2D(W * 0.5f - H * 0.46f, -H * 0.18f), FVector2D(H * 0.92f, H * 0.92f),
		FLinearColor(0.80f, 0.52f, 0.16f, 0.07f), H * 0.46f);
	// Rose window high centre, behind/above title.
	P.RoseWindow(FVector2D(W * 0.5f, H * 0.145f), FMath::Min(W, H) * 0.105f);
	// Flanking lancet windows with tracery + stained panes.
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float AW = W * 0.13f, AH = H * 0.78f;
		const float AX = Side == 0 ? W * 0.045f : W * 0.955f - AW;
		const float AY = H * 0.10f;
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
		P.Candle(FVector2D(AX + AW * 0.5f, H * 0.965f), FMath::Clamp(H / 720.0f, 0.7f, 1.4f));
	}
	// Central pointed arch framing the menu column.
	const float CW = FMath::Min(W * 0.56f, 760.0f);
	P.PointedArch(W * 0.5f - CW * 0.5f, H * 0.035f, CW, H * 0.93f, Brass, 2.4f);
	P.PointedArch(W * 0.5f - CW * 0.5f + 10, H * 0.035f + 14, CW - 20, H * 0.93f - 14, BrassDim, 1.1f);
	// Thorn vines inside central arch edges.
	P.ThornVine(W * 0.5f - CW * 0.5f + 16, H * 0.30f, H * 0.94f, 1.1f, 1.0f);
	P.ThornVine(W * 0.5f + CW * 0.5f - 16, H * 0.30f, H * 0.94f, 3.6f, -1.0f);
	// Rune ticks + blood drips along the top.
	for (int32 i = 0; i < 9; ++i)
		P.RuneTick(FVector2D(W * 0.5f + (i - 4) * CW * 0.10f, H * 0.055f), i, BrassDim);
	P.BloodDrip(FVector2D(W * 0.5f - CW * 0.30f, H * 0.10f), H * 0.045f);
	P.BloodDrip(FVector2D(W * 0.5f + CW * 0.34f, H * 0.085f), H * 0.065f);
	// Floor line + corner flourishes.
	P.Lines({FVector2D(W * 0.03f, H * 0.965f), FVector2D(W * 0.97f, H * 0.965f)}, BrassDim, 1.6f);
	for (int32 i = 0; i < 4; ++i)
	{
		const float X = (i % 2 == 0) ? 26.0f : W - 26.0f;
		const float Y = (i < 2) ? 26.0f : H - 26.0f;
		P.Diamond(FVector2D(X, Y), 11.0f, Brass, 1.6f);
		P.Diamond(FVector2D(X, Y), 5.0f, Blood, 1.4f);
	}
	return LayerId + 1;
}
