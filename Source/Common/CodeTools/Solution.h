////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CODETOOLS_SOLUTION_H_
#define _CODETOOLS_SOLUTION_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Solution: a .vdsln file, which is a list of projects that belong together. One of them is the startup project, the one that runs.

            Solution Work;
            String Why;
            if(!Work.Load("C:\\Projects\\Tools.vdsln", &Why)) ...
            (void)Work.SelectConfiguration("Release");
            const List<uint> Order = Work.BuildOrder();

    A .vdproj file works too: that is a solution with one project, which has no file of its own until it is saved. A project whose file can not be
        read stays in the list, with IsAvailable() false.
    A project that names a library of another project in Libraries depends on it: that one is built first.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Project.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SOLUTION_EXTENSION		".vdsln"

class Solution {
public:
	Solution(void);
	~Solution(void);

	bool Load(const char *sPath, String *pWhy, bool bFiles = true);	//A .vdsln or .vdproj file. False with the reason, and it is empty then.
	bool Save(String *pWhy) const;						//Only itself, not its projects.
	void Clear(void);

	bool IsOpen(void) const { return this->IsSaved() || this->Projects.Count() != 0; }
	bool IsSaved(void) const { return !this->Path.IsEmpty(); }		//It has a file, and is not only a project that was opened.
	String Name(void) const;
	String Directory(void) const;
	String MainPath(void) const;						//Of its file, or of the only project.
	String FullPath(const String &Relative) const;
	String RelativePath(const String &Full) const;

	uint Count(void) const { return this->Projects.Count(); }
	Project *At(uint uProject) { return this->Projects[uProject]; }
	const Project *At(uint uProject) const { return this->Projects[uProject]; }
	bool IsAvailable(uint uProject) const { return this->Reasons[uProject].IsEmpty(); }
	const String &Reason(uint uProject) const { return this->Reasons[uProject]; }	//Why it is not available.
	int IndexOf(const Project *pProject) const;			//-1 if it is not in it.
	int IndexOfPath(const String &Path) const;			//Of the .vdproj file.
	int Find(const String &Name) const;					//A project by its name.
	bool Add(const String &Path, String *pWhy, bool bFiles = true);	//A .vdproj file. The solution is not saved by that.
	bool Reload(uint uProject);							//Its file was changed, or is there now. False, with Reason(), if it can not be read.
	void Remove(uint uProject);
	void Sort(void);									//By name. Everything that has an index of a project has to look again.

	//The project that a file belongs to, NULL if it is in none.
	Project *ProjectOf(const String &Path);
	const Project *ProjectOf(const String &Path) const { return ((Solution *)this)->ProjectOf(Path); }

	uint StartupIndex(void) const { return this->uStartup; }
	Project *Startup(void) { return (this->uStartup < this->Projects.Count()) ? this->Projects[this->uStartup] : NULL; }
	void SetStartup(uint uProject) { this->uStartup = uProject; }

	List<String> ConfigurationNames(void) const;		//Of all projects, in the order of the first one that has them.
	const String &Configuration(void) const { return this->Selected; }
	bool SelectConfiguration(const String &Name);		//For all projects. False if none has it. One without it takes its first one.

	List<uint> Dependencies(uint uProject) const;		//The projects whose libraries it uses, also those that they use.
	List<uint> BuildOrder(void) const;					//All that are available, those that others need first.

	static bool IsSolutionFile(const String &Path);		//By the extension: a .vdsln or a .vdproj.

	String Path;			//Of the .vdsln file, empty when there is none.
	List<String> Ignored;	//For all projects, see Project::Ignored.

private:
	Solution(const Solution &);
	Solution &operator=(const Solution &);

	bool Uses(uint uProject, uint uOther) const;
	void AddInOrder(uint uProject, List<uint> *pOut, List<uint> *pBusy) const;

	List<Project *> Projects;
	List<String> Reasons;		//For each project, empty if it could be read.
	uint uStartup;
	String Selected;

private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
