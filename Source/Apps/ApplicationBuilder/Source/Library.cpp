////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _LIBRARY_CPP_
#define _LIBRARY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Library.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"

#include "Common/BuildTools/Files.h"
#include "Common/CodeTools/Solution.h"
#include "Library.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

String FileSystemOf(const String &SourceDirectory, bool bDebug)
{
	return Files::Directory(SourceDirectory) + (bDebug ? "\\Obj\\Debug\\FileSystem" : "\\FileSystem");
}

//Where an output is on the disk of TediOS, like "Apps\Paint\Paint.bxe". Empty if it is not in the directory FileSystem of that build.
String BuildTarget::PlaceOnDisk(const String &Output, bool bDebug)
{
	const String FileSystem = FileSystemOf(this->SourceRoot(), bDebug) + "\\";
	const bool bInside = Output.Length() > FileSystem.Length() && Output.Start(FileSystem.Length()).IsSameName(FileSystem.Text());
	return bInside ? Output.From(FileSystem.Length()) : String();
}

//The project says for each configuration where it goes. When one of them is changed and the other one is forgotten, the images of the other would have the
//	application at the old place, or not at all.
void BuildTarget::CheckOutputs(void)
{
	Project Release(*this->pProject);
	Project Debug(*this->pProject);
	if(!Release.SelectConfiguration("Release") || !Debug.SelectConfiguration("Debug"))
	{
		return;
	}
	const String ReleasePlace = this->PlaceOnDisk(Release.OutputPath(), false);
	const String DebugPlace = this->PlaceOnDisk(Debug.OutputPath(), true);
	if(!ReleasePlace.IsSameName(DebugPlace.Text()))
	{
		FailBuild("%s: \"output\" has to be the same place for Release and Debug, in FileSystem and in Obj\\Debug\\FileSystem. It is:\n  Release  %s\n  Debug    %s",
			this->pProject->Path.Text(), Release.OutputPath().Text(), Debug.OutputPath().Text());
	}
}

//The projects of a file with their options: those of vdbuild, as far as they matter here.
void BuildTarget::ReadProjects(const String &Path, const char *sOptions, bool bDebug, List<BuildTarget *> *pOut)
{
	Solution From;
	String Why;
	if(!From.Load(Path.Text(), &Why, false))
	{
		FailBuild("%s", Why.Text());
	}
	String Configuration(bDebug ? "Debug" : "Release");
	String Options;
	List<String> Defines;
	const char *sOptimize = "";
	bool bRebuild = false;
	bool bInformation = false;
	char sWord[APPLICATION_MAX_PATH];
	char sValue[APPLICATION_MAX_PATH];
	while(NextArgument(&sOptions, sWord, sizeof(sWord)))
	{
		if(strcmpi(sWord, "/rebuild") == 0)
		{
			bRebuild = true;
			continue;
		}
		if(strcmpi(sWord, "debug") == 0 || strcmpi(sWord, "release") == 0)
		{
			Configuration = sWord;
			continue;
		}
		const bool bValue = NextArgument(&sOptions, sValue, sizeof(sValue));
		if(bValue && (strcmpi(sWord, "/configuration") == 0 || strcmpi(sWord, "/c") == 0))
		{
			Configuration = sValue;
		}
		else if(bValue && strcmpi(sWord, "/optimize") == 0 && (strcmpi(sValue, "none") == 0 || strcmpi(sValue, "speed") == 0 || strcmpi(sValue, "size") == 0))
		{
			sOptimize = (ToUpper(sValue[0]) == 'N') ? "none" : (ToUpper(sValue[1]) == 'P') ? "speed" : "size";
		}
		else if(bValue && strcmpi(sWord, "/debug") == 0 && strcmpi(sValue, "on") == 0)
		{
			bInformation = true;
		}
		else if(bValue && strcmpi(sWord, "/define") == 0)
		{
			Defines.Add(sValue);
		}
		else if(bValue && strcmpi(sWord, "/option") == 0)
		{
			Options += String(" ") + sValue;
		}
		else{
			FailBuild("%s is not possible here. These are: debug, release, /configuration <name>, /rebuild, /optimize <none | speed | size>, /debug on, /define <NAME=value> "
				"and /option <option>.", sWord);
		}
	}
	if(!From.SelectConfiguration(Configuration))
	{
		FailBuild("%s has no configuration %s.", Path.Text(), Configuration.Text());
	}
	for(uint uProject = 0; uProject < From.Count(); uProject++)
	{
		if(!From.IsAvailable(uProject))
		{
			FailBuild("%s", From.Reason(uProject).Text());
		}
		BuildTarget *pTarget = new BuildTarget();
		Project *pProject = new Project(*From.At(uProject));
		if(!pProject->bSystem || pProject->IsLibrary())
		{
			FailBuild("%s is not an application that is built like those of TediOS, with \"system\": true. vdbuild builds it, in TediOS.",
				pProject->Path.Text());
		}
		ProjectConfiguration *pHow = &pProject->Configurations[pProject->ConfigurationIndex()];
		pHow->eOptimize = !sOptimize[0] ? pHow->eOptimize : (sOptimize[0] == 'n') ? OPTIMIZE_NONE : (sOptimize[1] == 'p') ? OPTIMIZE_SPEED : OPTIMIZE_SIZE;
		pHow->bDebug = pHow->bDebug || bInformation;
		pHow->Defines.Add(Defines);
		pHow->CompilerOptions += Options;
		pTarget->pProject = pProject;
		pTarget->bRebuild = bRebuild;
		pTarget->Directory = pProject->Directory();
		pTarget->Output = pProject->OutputPath();
		pTarget->Name = Files::WithoutExtension(Files::Name(pTarget->Output));
		pTarget->bDebug = Configuration.IsSameName("Debug");
		pTarget->CheckOutputs();
		pTarget->Libraries = pProject->Libraries;
		pOut->Add(pTarget);
	}
}

BuildTarget::~BuildTarget(void)
{
	delete this->pProject;
}

void BuildTarget::Read(const String &Line, bool bDebug, List<BuildTarget *> *pOut)
{
	const int iQuote = (Line.Text()[0] == '"') ? IndexOf(Line.Text() + 1, '"') + 1 : 0;
	const String Path = (iQuote >= 2) ? String(Line.Text() + 1, iQuote - 1) : String();
	if(Solution::IsSolutionFile(Path))
	{
		ReadProjects(Files::Full(Path.Text()), Line.Text() + iQuote + 1, bDebug, pOut);
		return;
	}
	BuildTarget *pTarget = new BuildTarget();
	pTarget->bDebug = bDebug;
	if(!Path.IsEmpty())
	{
		pTarget->Directory = Files::Full(Path.Text());
		String Word;
		for(const char *sChar = Line.Text() + iQuote + 1; ; sChar++)
		{
			if(*sChar && *sChar != ' ')
			{
				Word += *sChar;
				continue;
			}
			if(!Word.IsEmpty())
			{
				if(pTarget->Name.IsEmpty())
				{
					pTarget->Name = Word;
				}
				else if(Word.IsSameName("debug") || Word.IsSameName("release"))
				{
					pTarget->bDebug = Word.IsSameName("debug");
				}
				else{
					pTarget->Libraries.Add(Word);
				}
				Word = String();
			}
			if(!*sChar)
			{
				break;
			}
		}
	}
	if(pTarget->Name.IsEmpty())
	{
		FailBuild("This is not an application: %s", Line.Text());
	}
	pTarget->OutputDirectory = UTILITY_DIRECTORY;
	pOut->Add(pTarget);
}

String BuildTarget::SourceRoot(void) const
{
	//Upwards: Source\Apps\Notepad, Source\TestApps\DataTest, Source\Kernel.
	const char *sText = this->Directory.Text();
	for(uint uEnd = this->Directory.Length(); uEnd > 0; uEnd--)
	{
		if(sText[uEnd - 1] == '\\' && Files::Name(this->Directory.Start(uEnd - 1)).IsSameName("Source"))
		{
			return this->Directory.Start(uEnd - 1);
		}
	}
	FailBuild("%s is not in a directory Source, like Source\\Apps.", sText);
	return String();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
