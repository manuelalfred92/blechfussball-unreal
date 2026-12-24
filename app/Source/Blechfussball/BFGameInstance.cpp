#include "BFGameInstance.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

FString G_BFScreenshotPath;
bool G_BFScreenshotRequested = false;
FString G_BFSelfTestPath;
bool G_BFSelfTestRequested = false;

namespace
{
	// Entfernt alle "--<flag> <file>" / "--<flag>=<file>" Vorkommen aus
	// Cmd und gibt den ersten Pfad in OutPath zurueck. Das Flag darf nicht in
	// der Kommandozeile bleiben: UGameInstance::GetMapOverrideName() nimmt das
	// erste Token ohne fuehrendes '-' als Startkarte, also waere der Pfad
	// als Karte geladen worden. Es wird nur entfernt, wenn danach ein Pfad
	// (kein weiteres Flag) folgt, bzw. bei der =-Form der Wert entfernt.
	bool StripDoubleDashFlag(FString& Cmd, const FString& Flag, FString& OutPath)
	{
		bool bChanged = false;
		int32 SearchFrom = 0;
		while (SearchFrom < Cmd.Len())
		{
			const int32 Pos = Cmd.Find(Flag, ESearchCase::IgnoreCase, ESearchDir::FromStart, SearchFrom);
			if (Pos == INDEX_NONE) break;
			const bool bPrefixOk = Pos == 0 || !FChar::IsAlnum(Cmd[Pos - 1]);
			const int32 After = Pos + Flag.Len();
			const bool bSuffixOk = After >= Cmd.Len() || Cmd[After] == TEXT(' ') || Cmd[After] == TEXT('\t') || Cmd[After] == TEXT('=');
			if (!bPrefixOk || !bSuffixOk)
			{
				SearchFrom = Pos + 1;
				continue;
			}

			int32 RemoveEnd = After;
			FString Value;
			if (After < Cmd.Len() && Cmd[After] == TEXT('='))
			{
				int32 Start = After + 1;
				if (Start < Cmd.Len() && Cmd[Start] == TEXT('"'))
				{
					int32 End = Start + 1;
					while (End < Cmd.Len() && Cmd[End] != TEXT('"')) ++End;
					Value = Cmd.Mid(Start + 1, End - (Start + 1));
					RemoveEnd = End < Cmd.Len() ? End + 1 : End;
				}
				else
				{
					int32 End = Start;
					while (End < Cmd.Len() && Cmd[End] != TEXT(' ') && Cmd[End] != TEXT('\t')) ++End;
					Value = Cmd.Mid(Start, End - Start);
					RemoveEnd = End;
				}
			}
			else
			{
				int32 Start = After;
				while (Start < Cmd.Len() && (Cmd[Start] == TEXT(' ') || Cmd[Start] == TEXT('\t'))) ++Start;
				if (Start >= Cmd.Len() || Cmd[Start] == TEXT('-'))
				{
					// Flag ohne Pfad: nur das Flag entfernen.
					RemoveEnd = After;
				}
				else if (Cmd[Start] == TEXT('"'))
				{
					int32 End = Start + 1;
					while (End < Cmd.Len() && Cmd[End] != TEXT('"')) ++End;
					Value = Cmd.Mid(Start + 1, End - (Start + 1));
					RemoveEnd = End < Cmd.Len() ? End + 1 : End;
				}
				else
				{
					int32 End = Start;
					while (End < Cmd.Len() && Cmd[End] != TEXT(' ') && Cmd[End] != TEXT('\t')) ++End;
					Value = Cmd.Mid(Start, End - Start);
					RemoveEnd = End;
				}
			}

			if (!Value.IsEmpty() && OutPath.IsEmpty()) OutPath = Value;
			// Flag (+ Wert) entfernen und einen ueberfluessigen folgenden
			// Trenn-Leerraum mitnehmen, damit keine doppelten Leerraeume
			// den restlichen Parse (z. B. Token-Scans) verwirren.
			if (RemoveEnd < Cmd.Len() && (Cmd[RemoveEnd] == TEXT(' ') || Cmd[RemoveEnd] == TEXT('\t'))) ++RemoveEnd;
			Cmd = Cmd.Left(Pos) + Cmd.Mid(RemoveEnd);
			bChanged = true;
			SearchFrom = 0;
		}
		return bChanged;
	}
}

void UBFGameInstance::Init()
{
	Super::Init();

	FString Cmd = FCommandLine::Get();
	FString ScreenshotPath;
	FString SelfTestPath;
	const bool bShot = StripDoubleDashFlag(Cmd, TEXT("--screenshot"), ScreenshotPath);
	const bool bTest = StripDoubleDashFlag(Cmd, TEXT("--self-test"), SelfTestPath);
	if (bShot || bTest)
	{
		if (!ScreenshotPath.IsEmpty())
		{
			G_BFScreenshotPath = ScreenshotPath;
			G_BFScreenshotRequested = true;
			UE_LOG(LogTemp, Log, TEXT("UBFGameInstance: --screenshot aus Kommandozeile entfernt, Pfad: %s"), *ScreenshotPath);
		}
		if (!SelfTestPath.IsEmpty())
		{
			G_BFSelfTestPath = SelfTestPath;
			G_BFSelfTestRequested = true;
			UE_LOG(LogTemp, Log, TEXT("UBFGameInstance: --self-test aus Kommandozeile entfernt, Pfad: %s"), *SelfTestPath);
		}
		// Auch ein Flag ohne Pfad muss entfernt werden, sonst koennte ein
		// nachfolgendes Token als Startkarte gelesen werden.
		FCommandLine::Set(*Cmd);
	}
}
