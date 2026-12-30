// Copyright Epic Games, Inc. All Rights Reserved.
#include "NightmareGothicFonts.h"
#include "Fonts/CompositeFont.h"
#include "Misc/Paths.h"

// Runtime composite fonts loaded directly from the OFL TTFs in
// ThirdParty/Fonts. Importing FontFace assets headlessly crashes in
// SlateApplication (commandlet has no Slate app), and a half-imported
// face renders tofu boxes, so file-backed composite fonts are the
// reliable path. NOTE: packaged builds must stage ThirdParty/Fonts.
namespace
{
	FSlateFontInfo FileFont(const TCHAR* FileName, int32 Size)
	{
		static TMap<FString, TSharedPtr<FCompositeFont>> Cache;
		const FString Path = FPaths::ProjectDir() + TEXT("ThirdParty/Fonts/") + FileName;
		if (!FPaths::FileExists(Path))
		{
			FSlateFontInfo Fallback;
			Fallback.Size = Size;
			return Fallback;
		}
		TSharedPtr<FCompositeFont>& Composite = Cache.FindOrAdd(Path);
		if (!Composite.IsValid())
		{
			Composite = MakeShared<FCompositeFont>();
			FTypefaceEntry Entry;
			Entry.Name = TEXT("Regular");
			Entry.Font = FFontData(Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
			Composite->DefaultTypeface.Fonts.Add(Entry);
		}
		return FSlateFontInfo(Composite, Size, TEXT("Regular"));
	}
}

namespace NightmareGothicFonts
{
	FSlateFontInfo TitleFont(int32 Size) { return FileFont(TEXT("PirataOne-Regular.ttf"), Size); }
	FSlateFontInfo SerifFont(int32 Size) { return FileFont(TEXT("Cinzel-Bold.ttf"), Size); }
	FSlateFontInfo ChineseFont(int32 Size) { return FileFont(TEXT("NotoSerifTC-Subset.ttf"), Size); }
}
