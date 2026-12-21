// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "Styling/SlateTypes.h"

// OFL fonts imported by Scripts/import_fonts.py into /Game/Art/Fonts.
// Falls back to the engine default font when assets are absent.
namespace NightmareGothicFonts
{
	FSlateFontInfo TitleFont(int32 Size);   // Pirata One (blackletter)
	FSlateFontInfo SerifFont(int32 Size);   // Cinzel (Latin serif)
	FSlateFontInfo ChineseFont(int32 Size); // Noto Serif TC subset
}
