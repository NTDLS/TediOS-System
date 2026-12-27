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

//The projects of a file with their options: those of vdbuild, as far as they matter here.
void BuildTarget::ReadProjects(const String &Path, const char *sOptions, List<BuildTarget *> *pOut)
{
	Solution From;
	String Why;
	if(!From.Load(Path.Text(), &Why, false))
	{
		FailBuild("%s", Why.Text());
	}
	String Configuration("Release");	//That is what goes on the disks of TediOS.
	String Options;
	List<String> Defines;
	const char *sOptimize = "";
	bool bRebuild = false;
	bool bDebug = false;
	char sWord[APPLICATION_MAX_PATH];
	char sValue[APPLICATION_MAX_PATH];
	while(NextArgument(&sOptions, sWord, sizeof(sWord)))
	{
		if(strcmpi(sWord, "/rebuild") == 0)
		{
			bRebuild = true;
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
			bDebug = true;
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
			FailBuild("%s is not possible here. These are: /configuration <name>, /rebuild, /optimize <none | speed | size>, /debug on, /define <NAME=value> "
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
		pHow->bDebug = pHow->bDebug || bDebug;
		pHow->Defines.Add(Defines);
		pHow->CompilerOptions += Options;
		pTarget->pProject = pProject;
		pTarget->bRebuild = bRebuild;
		pTarget->Directory = pProject->Directory();
		pTarget->Output = pProject->OutputPath();
		pTarget->Name = Files::WithoutExtension(Files::Name(pTarget->Output));
		pTarget->Libraries = pProject->Libraries;
		pOut->Add(pTarget);
	}
}

BuildTarget::~BuildTarget(void)
{
	delete this->pProject;
}

void BuildTarget::Read(const String &Line, List<BuildTarget *> *pOut)
{
	const int iQuote = (Line.Text()[0] == '"') ? IndexOf(Line.Text() + 1, '"') + 1 : 0;
	const String Path = (iQuote >= 2) ? String(Line.Text() + 1, iQuote - 1) : String();
	if(Solution::IsSolutionFile(Path))
	{
		ReadProjects(Files::Full(Path.Text()), Line.Text() + iQuote + 1, pOut);
		return;
	}
	BuildTarget *pTarget = new BuildTarget();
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
