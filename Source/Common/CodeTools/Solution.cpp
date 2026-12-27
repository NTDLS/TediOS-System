////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CODETOOLS_SOLUTION_CPP_
#define _CODETOOLS_SOLUTION_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Solution, see Solution.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../Application/API.h"
#include "../Text/Text.h"

#include "../BuildTools/Files.h"
#include "Json.h"
#include "Solution.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Solution::Solution(void)
{
	this->uStartup = 0;
}

Solution::~Solution(void)
{
	this->Clear();
}

void Solution::Clear(void)
{
	for(uint uProject = 0; uProject < this->Projects.Count(); uProject++)
	{
		delete this->Projects[uProject];
	}
	this->Projects.Clear();
	this->Reasons.Clear();
	this->Ignored.Clear();
	this->Path = this->Selected = String();
	this->uStartup = 0;
}

bool Solution::IsSolutionFile(const String &Path)
{
	const String Extension = Files::Extension(Path);
	return Extension.IsSameName(SOLUTION_EXTENSION) || Extension.IsSameName(PROJECT_EXTENSION);
}

String Solution::MainPath(void) const
{
	return this->IsSaved() ? this->Path : this->Projects.Count() ? this->Projects[0]->Path : String();
}

String Solution::Name(void) const
{
	return (this->IsSaved() || !this->Projects.Count()) ? Files::WithoutExtension(Files::Name(this->Path)) : this->Projects[0]->Name;
}

String Solution::Directory(void) const
{
	return Files::Directory(this->MainPath());
}

String Solution::FullPath(const String &Relative) const
{
	const char *sPath = Relative.Text();
	char sFull[APPLICATION_MAX_PATH];
	const String Joined = (sPath[0] && sPath[1] == ':') ? Relative : this->Directory() + "\\" + Relative;
	return ::FullPath(Joined.Text(), sFull) ? String(sFull) : String();
}

String Solution::RelativePath(const String &Full) const
{
	return Files::Relative(this->Directory(), Full);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The projects.

int Solution::IndexOf(const Project *pProject) const
{
	for(uint uProject = 0; uProject < this->Projects.Count(); uProject++)
	{
		if(this->Projects[uProject] == pProject)
		{
			return uProject;
		}
	}
	return -1;
}

int Solution::IndexOfPath(const String &Path) const
{
	for(uint uProject = 0; uProject < this->Projects.Count(); uProject++)
	{
		if(this->Projects[uProject]->Path.IsSameName(Path.Text()))
		{
			return uProject;
		}
	}
	return -1;
}

int Solution::Find(const String &Name) const
{
	for(uint uProject = 0; uProject < this->Projects.Count(); uProject++)
	{
		if(this->Projects[uProject]->Name.IsSameName(Name.Text()))
		{
			return uProject;
		}
	}
	return -1;
}

bool Solution::Add(const String &Path, String *pWhy, bool bFiles)
{
	Project *pNew = new Project();
	String Why;
	pNew->SolutionIgnored = this->Ignored;
	const bool bOK = pNew->Load(Path.Text(), &Why, bFiles);
	if(!bOK)
	{
		pNew->Path = Path;
		pNew->Name = Files::WithoutExtension(Files::Name(Path));
		*pWhy = Why;
	}
	(void)pNew->SelectConfiguration(this->Selected);
	this->Projects.Add(pNew);
	this->Reasons.Add(Why);
	return bOK;
}

bool Solution::Reload(uint uProject)
{
	Project *pProject = this->Projects[uProject];
	const String Path = pProject->Path;
	String Why;
	pProject->SolutionIgnored = this->Ignored;
	const bool bOK = pProject->Load(Path.Text(), &Why);
	if(!bOK)
	{
		pProject->Path = Path;
		pProject->Name = Files::WithoutExtension(Files::Name(Path));
	}
	(void)pProject->SelectConfiguration(this->Selected);
	this->Reasons[uProject] = Why;
	return bOK;
}

void Solution::Remove(uint uProject)
{
	delete this->Projects[uProject];
	this->Projects.Remove(uProject);
	this->Reasons.Remove(uProject);
	this->uStartup = (this->uStartup == uProject) ? 0 : (this->uStartup > uProject) ? this->uStartup - 1 : this->uStartup;
}

void Solution::Sort(void)
{
	Project *pStartup = this->Startup();
	//Few projects, and two lists that belong together.
	for(uint uFirst = 0; uFirst < this->Projects.Count(); uFirst++)
	{
		for(uint uSecond = uFirst + 1; uSecond < this->Projects.Count(); uSecond++)
		{
			if(CompareNames(this->Projects[uSecond]->Name.Text(), this->Projects[uFirst]->Name.Text()) < 0)
			{
				Project *pOther = this->Projects[uFirst];
				const String Reason = this->Reasons[uFirst];
				this->Projects[uFirst] = this->Projects[uSecond];
				this->Reasons[uFirst] = this->Reasons[uSecond];
				this->Projects[uSecond] = pOther;
				this->Reasons[uSecond] = Reason;
			}
		}
	}
	const int iStartup = this->IndexOf(pStartup);
	this->uStartup = (iStartup >= 0) ? iStartup : 0;
}

//The one with the longest directory: a project can be in the directory of another one.
Project *Solution::ProjectOf(const String &Path)
{
	Project *pBest = NULL;
	uint uBest = 0;
	for(uint uProject = 0; uProject < this->Projects.Count(); uProject++)
	{
		Project *pProject = this->Projects[uProject];
		const String Start = pProject->Directory() + "\\";
		if(Start.Length() > uBest && Path.Length() > Start.Length() && strnicmp(Path.Text(), Start.Text(), Start.Length()) == 0)
		{
			pBest = pProject;
			uBest = Start.Length();
		}
	}
	for(uint uProject = 0; uProject < this->Projects.Count() && !pBest; uProject++)
	{
		const List<String> &Links = this->Projects[uProject]->Links;
		for(uint uLink = 0; uLink < Links.Count() && !pBest; uLink++)
		{
			pBest = this->Projects[uProject]->FullPath(Links[uLink]).IsSameName(Path.Text()) ? this->Projects[uProject] : NULL;
		}
	}
	return pBest;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The configurations.

List<String> Solution::ConfigurationNames(void) const
{
	List<String> Names;
	StringSet Known(true);
	for(uint uProject = 0; uProject < this->Projects.Count(); uProject++)
	{
		const List<ProjectConfiguration> &From = this->Projects[uProject]->Configurations;
		for(uint uName = 0; uName < From.Count() && this->IsAvailable(uProject); uName++)
		{
			if(Known.Add(From[uName].Name.Text()))
			{
				Names.Add(From[uName].Name);
			}
		}
	}
	return Names;
}

bool Solution::SelectConfiguration(const String &Name)
{
	const List<String> Names = this->ConfigurationNames();
	bool bFound = false;
	this->Selected = Names.Count() ? Names[0] : String();
	for(uint uName = 0; uName < Names.Count() && !bFound; uName++)
	{
		if(Names[uName].IsSameName(Name.Text()))
		{
			this->Selected = Names[uName];
			bFound = true;
		}
	}
	for(uint uProject = 0; uProject < this->Projects.Count(); uProject++)
	{
		(void)this->Projects[uProject]->SelectConfiguration(this->Selected);
	}
	return bFound;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The order.

//"MYLIB" is what makes MYLIB.BXL.
bool Solution::Uses(uint uProject, uint uOther) const
{
	const Project *pOther = this->Projects[uOther];
	if(uProject == uOther || !this->IsAvailable(uOther) || !pOther->IsLibrary())
	{
		return false;
	}
	const String Library = Files::WithoutExtension(Files::Name(pOther->Configuration().Output));
	const List<String> &Libraries = this->Projects[uProject]->Libraries;
	for(uint uLibrary = 0; uLibrary < Libraries.Count(); uLibrary++)
	{
		if(Libraries[uLibrary].IsSameName(Library.Text()))
		{
			return true;
		}
	}
	return false;
}

static bool Has(const List<uint> &List, uint uFind)
{
	for(uint uItem = 0; uItem < List.Count(); uItem++)
	{
		if(List[uItem] == uFind)
		{
			return true;
		}
	}
	return false;
}

//pBusy: those that are being added. Two that use each other can not go on forever: the linker says what is missing then.
void Solution::AddInOrder(uint uProject, List<uint> *pOut, List<uint> *pBusy) const
{
	if(Has(*pOut, uProject) || Has(*pBusy, uProject))
	{
		return;
	}
	pBusy->Add(uProject);
	for(uint uOther = 0; uOther < this->Projects.Count(); uOther++)
	{
		if(this->Uses(uProject, uOther))
		{
			this->AddInOrder(uOther, pOut, pBusy);
		}
	}
	pOut->Add(uProject);
}

List<uint> Solution::Dependencies(uint uProject) const
{
	List<uint> Order;
	List<uint> Busy;
	this->AddInOrder(uProject, &Order, &Busy);
	Order.Remove(Order.Count() - 1); //Itself.
	return Order;
}

List<uint> Solution::BuildOrder(void) const
{
	List<uint> Order;
	List<uint> Busy;
	for(uint uProject = 0; uProject < this->Projects.Count(); uProject++)
	{
		if(this->IsAvailable(uProject))
		{
			this->AddInOrder(uProject, &Order, &Busy);
		}
	}
	return Order;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The file.

bool Solution::Load(const char *sPath, String *pWhy, bool bFiles)
{
	this->Clear();
	char sFull[APPLICATION_MAX_PATH];
	if(::FullPath(sPath, sFull) && Files::Extension(sFull).IsSameName(PROJECT_EXTENSION))
	{
		if(!this->Add(sFull, pWhy, bFiles))
		{
			this->Clear();
			return false;
		}
		(void)this->SelectConfiguration(String());
		return true;
	}
	DataDocument Document;
	String Full;
	if(!Json::Load(sPath, "solution", &Document, &Full, pWhy))
	{
		return false;
	}
	this->Path = Full;
	Json::ReadList(Document.Find("ignore"), true, &this->Ignored);
	List<String> Paths;
	Json::ReadList(Document.Find("projects"), true, &Paths);
	for(uint uPath = 0; uPath < Paths.Count(); uPath++)
	{
		String Why;
		const String Project = this->FullPath(Paths[uPath]);
		if(!Project.IsEmpty() && this->IndexOfPath(Project) < 0)
		{
			(void)this->Add(Project, &Why, bFiles); //One that is missing says it itself.
		}
	}
	(void)this->SelectConfiguration(String());
	return true;
}

bool Solution::Save(String *pWhy) const
{
	String Text("{\r\n  \"projects\": [");
	for(uint uProject = 0; uProject < this->Projects.Count(); uProject++)
	{
		Text += uProject ? ",\r\n    " : "\r\n    ";
		Text += Json::Quote(this->RelativePath(this->Projects[uProject]->Path), true);
	}
	Text += this->Projects.Count() ? "\r\n  ]" : "]";
	Text += this->Ignored.Count() ? String(",\r\n  \"ignore\": ") + Json::QuoteList(this->Ignored, true) : String();
	return Json::Save(this->Path, Text + "\r\n}\r\n", pWhy);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
