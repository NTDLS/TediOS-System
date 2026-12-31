////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CODETOOLS_PROJECT_CPP_
#define _CODETOOLS_PROJECT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Project, see Project.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Application/API.h"
#include "../Text/Text.h"

#include "../BuildTools/Files.h"
#include "../FormFiles/FormFile.h"
#include "../FormFiles/ResourceFile.h"
#include "Json.h"
#include "Project.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SOURCE_DIRECTORY	"Source"		//Of TightOS, and of applications that are built like those of TightOS.
#define SYSTEM_REPOSITORY	"TightOS-System"	//Next to the other repositories.
#define DEFAULT_OBJECTS		"Obj"
#define DEFAULT_STANDARD	"gnu++17"

static const char * const gOptimize[OPTIMIZE_COUNT] = { "none", "speed", "size" };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Project::Project(void)
{
	this->Clear();
}

void Project::Clear(void)
{
	this->Path = this->Name = this->CompilerOptions = this->LinkerOptions = this->Arguments = String();
	this->Intermediate = DEFAULT_OBJECTS;
	this->Standard = DEFAULT_STANDARD;
	this->bWarnings = true;
	this->bSystem = false;
	this->Headers.Clear();
	this->Defines.Clear();
	this->Libraries.Clear();
	this->LibraryDirectories.Clear();
	this->Ignored = UsuallyIgnored();
	this->Excluded.Clear();
	this->Links.Clear();
	this->Configurations.Clear();
	this->Configurations.Add(ProjectConfiguration());
	this->uConfiguration = 0;
	this->Found.Clear();
	this->FoundDirectories.Clear();
}

const List<String> &Project::UsuallyIgnored(void)
{
	static List<String> *pIgnored = NULL; //Nothing calls the constructor of a global object in a library.
	if(!pIgnored)
	{
		static const char * const gIgnored[] = { "Bin\\", "Obj\\", ".git\\", ".vs\\", "*.bak", "*" PROJECT_USER_EXTENSION };
		List<String> *pNew = new List<String>();
		for(uint uIgnored = 0; uIgnored < sizeof(gIgnored) / sizeof(gIgnored[0]); uIgnored++)
		{
			pNew->Add(gIgnored[uIgnored]);
		}
		pIgnored = pNew;
	}
	return *pIgnored;
}

List<String> Project::ConfigurationNames(void)
{
	List<String> Names;
	Names.Add("Debug");
	Names.Add("Release");
	return Names;
}

String Project::Directory(void) const
{
	return Files::Directory(this->Path);
}

String Project::FullPath(const String &Relative) const
{
	const char *sPath = Relative.Text();
	const String Joined = (sPath[0] && sPath[1] == ':') ? Relative : (sPath[0] == '\\') ? this->Path.Start(2) + Relative
		: this->Directory() + "\\" + Relative;
	char sFull[APPLICATION_MAX_PATH];
	return ::FullPath(Joined.Text(), sFull) ? String(sFull) : String();
}

String Project::RelativePath(const String &Full) const
{
	return Files::Relative(this->Directory(), Full);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The configuration.

bool Project::SelectConfiguration(const String &Name)
{
	this->uConfiguration = 0;
	for(uint uOther = 0; uOther < this->Configurations.Count(); uOther++)
	{
		if(this->Configurations[uOther].Name.IsSameName(Name.Text()))
		{
			this->uConfiguration = uOther;
			return true;
		}
	}
	return false;
}

String Project::ObjectsPath(void) const
{
	return this->FullPath(this->Intermediate + "\\" + this->Configuration().Name);
}

bool Project::IsLibrary(void) const
{
	return Files::Extension(this->Configuration().Output).IsSameName(PROJECT_LIBRARY);
}

List<String> Project::AllDefines(void) const
{
	List<String> All = this->Defines;
	All.Add(this->Configuration().Defines);
	return All;
}

static String Both(const String &First, const String &Second)
{
	return First + ((First.IsEmpty() || Second.IsEmpty()) ? "" : " ") + Second;
}

String Project::AllCompilerOptions(void) const
{
	return Both(this->CompilerOptions, this->Configuration().CompilerOptions);
}

String Project::AllLinkerOptions(void) const
{
	return Both(this->LinkerOptions, this->Configuration().LinkerOptions);
}

static bool IsDirectory(const String &Path)
{
	SYSFILEINFO Info;
	return FileSystem::GetFileInfo(Path.Text(), &Info) && (Info.uAttributes & FILEATTRIB_DIRECTORY);
}

//The same places as for ApplicationBuilder: the Source that the project is in, and that of TightOS, which is where TIGHTOS_SYSTEM says or next to it.
static void AddSystemHeaders(const String &Directory, List<String> *pOut)
{
	String Source = Directory;
	while(Source.Length() > 3 && !Files::Name(Source).IsSameName(SOURCE_DIRECTORY))
	{
		Source = Files::Directory(Source);
	}
	const bool bRepository = Source.Length() > 3;
	if(bRepository)
	{
		pOut->Add(Source);
		if(IsDirectory(Source + "\\Common\\Application"))
		{
			return;
		}
	}
	char *sSystem = GetEnv("TIGHTOS_SYSTEM");
	if(!sSystem && !bRepository)
	{
		return;
	}
	String System = sSystem ? String(sSystem) : Files::Directory(Files::Directory(Source)) + "\\" SYSTEM_REPOSITORY;
	free(sSystem);
	char sFull[APPLICATION_MAX_PATH];
	System = ::FullPath((System + "\\" SOURCE_DIRECTORY).Text(), sFull) ? String(sFull) : String();
	if(!System.IsEmpty())
	{
		pOut->Add(System);
		pOut->Add(System + "\\Common\\Application"); //For "../Forms/Forms.h", as if it was next to it.
	}
}

List<String> Project::AllHeaders(void) const
{
	List<String> All = this->Headers;
	if(this->bSystem)
	{
		AddSystemHeaders(this->Directory(), &All);
	}
	return All;
}

CODEOPTIONS Project::CodeOptions(void) const
{
	CODEOPTIONS Options;
	Options.bSystem = this->bSystem;
	return Options;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The files.

FILEKIND Project::KindOf(const String &Path)
{
	static const struct {
		const char *sExtension;
		FILEKIND eKind;
	} gKinds[] = {
		{ ".cpp", FILEKIND_CPP }, { ".cc", FILEKIND_CPP }, { ".cxx", FILEKIND_CPP }, { ".c", FILEKIND_C }, { ".s", FILEKIND_GAS },
		{ ".asm", FILEKIND_NASM }, { ".h", FILEKIND_HEADER }, { ".hpp", FILEKIND_HEADER }, { ".hh", FILEKIND_HEADER }, { ".inl", FILEKIND_HEADER }
	};
	const String Extension = Files::Extension(Path);
	for(uint uKind = 0; uKind < sizeof(gKinds) / sizeof(gKinds[0]); uKind++)
	{
		if(Extension.IsSameName(gKinds[uKind].sExtension))
		{
			return gKinds[uKind].eKind;
		}
	}
	return FILEKIND_OTHER;
}

bool Project::Matches(const String &Relative, const List<String> &Patterns, bool bDirectory)
{
	const String Name = Files::Name(Relative);
	for(uint uPattern = 0; uPattern < Patterns.Count(); uPattern++)
	{
		String Pattern = Patterns[uPattern];
		if(Pattern.Last() == '\\')
		{
			if(!bDirectory)
			{
				continue;
			}
			Pattern = Pattern.Start(Pattern.Length() - 1);
		}
		const bool bPath = IndexOf(Pattern.Text(), '\\') >= 0;
		if(!Pattern.IsEmpty() && FileSystem::MatchesPattern(bPath ? Relative.Text() : Name.Text(), Pattern.Text()))
		{
			return true;
		}
	}
	return false;
}

bool Project::IsIgnored(const String &Relative, bool bDirectory) const
{
	return Matches(Relative, this->Ignored, bDirectory) || Matches(Relative, this->SolutionIgnored, bDirectory)
		|| (bDirectory && Relative.IsSameName(this->Intermediate.Text()));
}

static int ComparePaths(const String &First, const String &Second)
{
	return CompareNames(First.Text(), Second.Text());
}

//A directory with another project in it belongs to that one.
void Project::AddDirectory(const String &Relative, bool bRoot)
{
	List<String> Names;
	List<String> Inside;
	const String Full = bRoot ? this->Directory() + "\\" : this->FullPath(Relative);
	SYSFILEINFO *pInfo = new SYSFILEINFO[32];
	uint uPosition = 0;
	uint uCount;
	bool bOther = false;
	while((uCount = FileSystem::ReadDirectory(Full.Text(), &uPosition, pInfo, 32)) != 0 && uCount != FILE_ERROR)
	{
		for(uint uFile = 0; uFile < uCount; uFile++)
		{
			const String Name(pInfo[uFile].sName);
			if(Name.Is(".") || Name.Is(".."))
			{
				continue;
			}
			const bool bDirectory = (pInfo[uFile].uAttributes & FILEATTRIB_DIRECTORY) != 0;
			const String File = bRoot ? Name : Relative + "\\" + Name;
			bOther = bOther || (!bRoot && !bDirectory && Files::Extension(Name).IsSameName(PROJECT_EXTENSION));
			if(!this->IsIgnored(File, bDirectory))
			{
				(bDirectory ? Inside : Names).Add(File);
			}
		}
	}
	delete[] pInfo;
	if(bOther)
	{
		return;
	}
	if(!bRoot)
	{
		this->FoundDirectories.Add(Relative);
	}
	Inside.Sort(ComparePaths);
	for(uint uDirectory = 0; uDirectory < Inside.Count() && this->Found.Count() < PROJECT_MAX_FILES; uDirectory++)
	{
		if(this->Directory().Length() + Inside[uDirectory].Length() + 2 < APPLICATION_MAX_PATH)
		{
			this->AddDirectory(Inside[uDirectory], false);
		}
	}
	Names.Sort(ComparePaths);
	this->Found.Add(Names);
}

static bool IsSameList(const List<String> &First, const List<String> &Second)
{
	bool bSame = First.Count() == Second.Count();
	for(uint uItem = 0; uItem < First.Count() && bSame; uItem++)
	{
		bSame = First[uItem].Is(Second[uItem].Text());
	}
	return bSame;
}

bool Project::ReadFiles(void)
{
	const List<String> Before = this->Found;
	const List<String> DirectoriesBefore = this->FoundDirectories;
	this->Found.Clear();
	this->FoundDirectories.Clear();
	if(this->IsOpen())
	{
		this->AddDirectory(String(), true);
		this->Found.Add(this->Links);
	}
	return !IsSameList(Before, this->Found) || !IsSameList(DirectoriesBefore, this->FoundDirectories);
}

bool Project::FindFile(const String &Relative) const
{
	for(uint uFile = 0; uFile < this->Found.Count(); uFile++)
	{
		if(this->Found[uFile].IsSameName(Relative.Text()))
		{
			return true;
		}
	}
	return false;
}

//Also when a directory above it is excluded.
bool Project::IsExcluded(const String &Relative) const
{
	if(Matches(Relative, this->Excluded, false))
	{
		return true;
	}
	for(int iEnd = LastIndexOf(Relative.Text(), '\\'); iEnd > 0; iEnd = LastIndexOf(Relative.Start(iEnd).Text(), '\\'))
	{
		if(Matches(Relative.Start(iEnd), this->Excluded, true))
		{
			return true;
		}
	}
	return false;
}

bool Project::IsCompiled(const String &Relative) const
{
	return IsCompiled(KindOf(Relative)) && !this->IsExcluded(Relative);
}

void Project::SetExcluded(const String &Relative, bool bExcluded)
{
	for(uint uItem = this->Excluded.Count(); uItem > 0; uItem--)
	{
		if(this->Excluded[uItem - 1].IsSameName(Relative.Text()))
		{
			this->Excluded.Remove(uItem - 1);
		}
	}
	if(bExcluded)
	{
		this->Excluded.Add(Relative);
	}
}

static void MoveIn(List<String> *pList, const String &From, const String &To)
{
	for(uint uItem = pList->Count(); uItem > 0; uItem--)
	{
		String &Item = (*pList)[uItem - 1];
		const bool bSame = Item.IsSameName(From.Text());
		if(!bSame && !(Item.Length() > From.Length() && Item.Text()[From.Length()] == '\\' && Item.Start(From.Length()).IsSameName(From.Text())))
		{
			continue;
		}
		if(To.IsEmpty())
		{
			pList->Remove(uItem - 1);
		}
		else{
			Item = To + Item.From(From.Length());
		}
	}
}

void Project::HasMoved(const String &From, const String &To)
{
	MoveIn(&this->Excluded, From, To);
	MoveIn(&this->Links, From, To);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Forms and resources.

String Project::ResourcesPath(const String &For) const
{
	const String Beside = For.IsEmpty() ? String() : Files::Directory(this->RelativePath(this->FullPath(For)));
	String Path;
	for(uint uFile = 0; uFile < this->Found.Count(); uFile++)
	{
		if(ResourceFile::IsResourceFile(this->Found[uFile]))
		{
			const bool bBeside = !For.IsEmpty() && Files::Directory(this->Found[uFile]).IsSameName(Beside.Text());
			Path = (bBeside || Path.IsEmpty()) ? this->FullPath(this->Found[uFile]) : Path;
			if(bBeside)
			{
				return Path;
			}
		}
	}
	return Path;
}

List<String> Project::MadeFrom(const String &Relative)
{
	List<String> Made;
	if(ResourceFile::IsResourceFile(Relative))
	{
		ResourceFile Resources;
		Resources.Start(Relative);
		Made.Add(Resources.HeaderPath());
		Made.Add(Resources.SourcePath());
	}
	else if(FormFile::IsFormFile(Relative))
	{
		FormFile Form;
		Form.Start(Relative);
		Made.Add(Form.HeaderPath());
		Made.Add(Form.SourcePath());
	}
	return Made;
}

bool Project::IsMade(const String &Relative) const
{
	const FILEKIND eKind = KindOf(Relative);
	if(eKind != FILEKIND_CPP && eKind != FILEKIND_HEADER)
	{
		return false;
	}
	//From its name: MainFormDesign.h is made if there is a MainForm.form.
	const String Base = Files::WithoutExtension(Relative);
	const uint uEnd = strlen(FORM_DESIGN);
	if(Files::Name(Base).IsSameName(RESOURCES_NAME) && this->FindFile(Base + Files::Extension(RESOURCES_FILE)))
	{
		return true;
	}
	return Base.Length() > uEnd && Base.From(Base.Length() - uEnd).Is(FORM_DESIGN) && this->FindFile(Base.Start(Base.Length() - uEnd) + FORM_EXTENSION);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Reading.

static OPTIMIZE ReadOptimize(const char *sText, OPTIMIZE eDefault)
{
	for(int iOptimize = 0; iOptimize < OPTIMIZE_COUNT; iOptimize++)
	{
		if(strcmp(sText, gOptimize[iOptimize]) == 0)
		{
			return (OPTIMIZE)iOptimize;
		}
	}
	return eDefault;
}

static const char *TextOf(const DataNode *pIn, const char *sName, const char *sDefault)
{
	const DataNode *pNode = pIn->Child(sName);
	return (pNode && pNode->Text()) ? pNode->Text() : sDefault;
}

static String UsualOutput(const String &Name, const String &Configuration)
{
	return String("Bin\\") + Configuration + "\\" + Name + APPLICATION_EXTENSION;
}

static ProjectConfiguration ReadConfiguration(const DataNode *pNode, const String &Project)
{
	ProjectConfiguration New;
	New.Name = TextOf(pNode, "name", "");
	const bool bRelease = New.Name.IsSameName("Release");
	New.Output = Json::ToPath(TextOf(pNode, "output", UsualOutput(Project, New.Name).Text()));
	New.eOptimize = ReadOptimize(TextOf(pNode, "optimize", ""), bRelease ? OPTIMIZE_SPEED : OPTIMIZE_NONE);
	New.bDebug = strcmp(TextOf(pNode, "debug", bRelease ? "false" : "true"), "true") == 0;
	Json::ReadList(pNode->Child("defines"), false, &New.Defines);
	New.CompilerOptions = TextOf(pNode, "compilerOptions", "");
	New.LinkerOptions = TextOf(pNode, "linkerOptions", "");
	return New;
}

bool Project::Load(const char *sPath, String *pWhy, bool bFiles)
{
	this->Clear();
	DataDocument Document;
	String Full;
	if(!Json::Load(sPath, "project", &Document, &Full, pWhy))
	{
		return false;
	}
	this->Path = Full;
	this->Name = Document.GetText("name", Files::WithoutExtension(Files::Name(this->Path)).Text());
	this->Intermediate = Json::ToPath(Document.GetText("intermediate", DEFAULT_OBJECTS));
	this->Arguments = Document.GetText("arguments", "");
	this->bSystem = Document.GetBool("system", false);
	Json::ReadList(Document.Find("headers"), true, &this->Headers);
	this->Standard = Document.GetText("compiler.standard", DEFAULT_STANDARD);
	this->bWarnings = Document.GetBool("compiler.warnings", true);
	Json::ReadList(Document.Find("compiler.defines"), false, &this->Defines);
	this->CompilerOptions = Document.GetText("compiler.options", "");
	Json::ReadList(Document.Find("linker.libraries"), false, &this->Libraries);
	Json::ReadList(Document.Find("linker.directories"), true, &this->LibraryDirectories);
	this->LinkerOptions = Document.GetText("linker.options", "");
	Json::ReadList(Document.Find("exclude"), true, &this->Excluded);
	Json::ReadList(Document.Find("links"), true, &this->Links);
	if(Document.Find("ignore"))
	{
		this->Ignored.Clear();
		Json::ReadList(Document.Find("ignore"), true, &this->Ignored);
	}

	this->Configurations.Clear();
	const DataNode *pList = Document.Find("configurations");
	for(const DataNode *pItem = pList ? pList->First() : NULL; pItem; pItem = pItem->Next())
	{
		this->Configurations.Add(ReadConfiguration(pItem, this->Name));
	}
	if(!this->Configurations.Count())
	{
		const List<String> Names = ConfigurationNames();
		for(uint uName = 0; uName < Names.Count(); uName++)
		{
			ProjectConfiguration New;
			New.Name = Names[uName];
			New.Output = UsualOutput(this->Name, New.Name);
			New.eOptimize = uName ? OPTIMIZE_SPEED : OPTIMIZE_NONE;
			New.bDebug = uName == 0;
			this->Configurations.Add(New);
		}
	}
	bool bValid = !this->Name.IsEmpty() && !this->Intermediate.IsEmpty();
	for(uint uConfiguration = 0; uConfiguration < this->Configurations.Count(); uConfiguration++)
	{
		bValid = bValid && !this->Configurations[uConfiguration].Name.IsEmpty() && !this->Configurations[uConfiguration].Output.IsEmpty();
	}
	if(!bValid)
	{
		*pWhy = this->Path + " needs a name, a directory for the objects, and a name and an output for each configuration.";
		this->Clear();
		return false;
	}
	if(bFiles)
	{
		(void)this->ReadFiles();
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Writing. What is not different from the usual is left out, so that the file only has what matters.

//The lines of an object, with a "," between them.
class Lines {
public:
	Lines(const char *sIndent) : Indent(sIndent) { }

	void Add(const char *sName, const String &Value)
	{
		this->Text += this->Text.IsEmpty() ? "" : ",\r\n";
		this->Text += this->Indent + "\"" + sName + "\": " + Value;
	}
	void AddText(const char *sName, const String &Value, const char *sUsual = "")
	{
		if(!Value.Is(sUsual))
		{
			this->Add(sName, Json::Quote(Value));
		}
	}
	void AddList(const char *sName, const List<String> &Values, bool bPaths)
	{
		if(Values.Count())
		{
			this->Add(sName, Json::QuoteList(Values, bPaths));
		}
	}
	void AddObject(const char *sName, const Lines &Inside, const char *sEnd)
	{
		if(!Inside.Text.IsEmpty())
		{
			this->Add(sName, String("{\r\n") + Inside.Text + "\r\n" + sEnd + "}");
		}
	}

	String Text;

private:
	String Indent;
};

bool Project::Save(String *pWhy) const
{
	Lines Compiler("    ");
	Compiler.AddText("standard", this->Standard, DEFAULT_STANDARD);
	if(!this->bWarnings)
	{
		Compiler.Add("warnings", "false");
	}
	Compiler.AddList("defines", this->Defines, false);
	Compiler.AddText("options", this->CompilerOptions);
	Lines Linker("    ");
	Linker.AddList("libraries", this->Libraries, false);
	Linker.AddList("directories", this->LibraryDirectories, true);
	Linker.AddText("options", this->LinkerOptions);

	Lines All("  ");
	All.Add("name", Json::Quote(this->Name));
	if(this->bSystem)
	{
		All.Add("system", "true");
	}
	if(!this->Intermediate.Is(DEFAULT_OBJECTS))
	{
		All.Add("intermediate", Json::Quote(this->Intermediate, true));
	}
	All.AddText("arguments", this->Arguments);
	All.AddList("headers", this->Headers, true);
	All.AddObject("compiler", Compiler, "  ");
	All.AddObject("linker", Linker, "  ");
	if(!IsSameList(this->Ignored, UsuallyIgnored()))
	{
		All.Add("ignore", Json::QuoteList(this->Ignored, true));
	}
	All.AddList("exclude", this->Excluded, true);
	All.AddList("links", this->Links, true);

	String Configurations("[");
	for(uint uConfiguration = 0; uConfiguration < this->Configurations.Count(); uConfiguration++)
	{
		const ProjectConfiguration &From = this->Configurations[uConfiguration];
		Lines One("      ");
		One.Add("name", Json::Quote(From.Name));
		One.Add("output", Json::Quote(From.Output, true));
		One.Add("optimize", Json::Quote(gOptimize[From.eOptimize]));
		One.Add("debug", From.bDebug ? "true" : "false");
		One.AddList("defines", From.Defines, false);
		One.AddText("compilerOptions", From.CompilerOptions);
		One.AddText("linkerOptions", From.LinkerOptions);
		Configurations += String(uConfiguration ? "," : "") + "\r\n    {\r\n" + One.Text + "\r\n    }";
	}
	All.Add("configurations", Configurations + "\r\n  ]");
	return Json::Save(this->Path, String("{\r\n") + All.Text + "\r\n}\r\n", pWhy);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
