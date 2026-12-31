////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MCPSERV_CODESESSION_H_
#define _MCPSERV_CODESESSION_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    CodeSession: clangd for the tools, which knows the source code like a compiler (see Common/CodeTools/CodeClient.h). There is one for the server, it starts
        with the first question, and ends when nobody has asked for a while. The files are always as they are on the disk.

        CodeSession *pCode = CodeSession::Lock(pCall);
        if(pCode && pCode->Use(pCall, sPath)) ...
        CodeSession::Unlock();

    The settings are those of the .vdproj file in the directory of a file or above it, or of a compile_flags.txt: that is how the source of TightOS has it.
    clangd only knows what it has read. So before a question about a name, Index() lets it read all files that contain it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/CodeTools/CodeClient.h"

#include "TextFile.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Something that has a name.
class CodeSymbol {
public:
	CodeSymbol(void) : iKind(0) { }
	String FullName(void) const { return this->Container.IsEmpty() ? this->Name : this->Container + "::" + this->Name; }

	String Name;
	String Container;		//The class or the namespace that it is in.
	int iKind;				//A SymbolKind of the Language Server Protocol, 0 if it is not known.
	CodePlace Place;		//Of the definition if that is known, otherwise of a declaration.
	CodePlace Declared;		//Without a path if it is not known.
};

class CodeSession : private CodeClient {
public:
	static CodeSession *Lock(ToolCall *pCall);	//NULL after Fail(). Unlock() is needed in any case.
	static void Unlock(void);

	//Takes the settings for a file or a directory, and finds the files that belong to it. False after Fail().
	bool Use(ToolCall *pCall, const char *sPath);
	const List<String> &AllFiles(void) const { return this->Sources; }
	bool IsOwn(const String &Path) const;		//It is one of them.

	//Reads the files that contain the text, if clangd does not know them yet. Returns how many are left when the time was up.
	uint Index(const String &Text, bool bWord);
	//In what was read: names with the letters of the query. bWait: a header can be so new that its names are not there yet.
	bool Symbols(const String &Query, List<CodeSymbol> *pOut, bool bWait = true);
	void WordsWith(const String &Text, uint uMax, List<String> *pOut) const;	//All that contain it, in the files.
	bool SymbolAt(const CodePlace &Place, CodeSymbol *pOut);			//False if there is none.
	bool References(const CodePlace &Place, List<CodePlace> *pOut);		//Adds them.

	//Compiles the files again. pOut gets one for each of them.
	class Checked {
	public:
		Checked(void) : bDone(false) { }
		bool bDone;					//False if the time was up.
		List<CodeProblem> Problems;
	};
	void Check(const List<String> &Paths, List<Checked> *pOut);

	String LineOf(const CodePlace &Place);			//Its text, without the spaces before it.
	static int FindWord(const char *pText, uint uLength, const String &Word, uint uFrom);	//-1 if it is not there.

protected:
	virtual void OnAnswer(uint uQuestion, const DataDocument &Message);
	virtual void OnProblems(const String &Path, uint uVersion, const List<CodeProblem> &Problems);

private:
	class KnownFile {
	public:
		KnownFile(void) : uCrc(0), uVersion(0), uDone(0), bOpen(false) { }
		String Path;
		uint uCrc;				//Of its text on the disk.
		uint uVersion;			//0 if it was never told.
		uint uDone;				//The version that clangd has finished.
		bool bOpen;
		List<CodeProblem> Problems;
	};

	CodeSession(void);
	virtual ~CodeSession(void);
	static int IdleThread(void *pArgument);

	void ForgetAll(void);
	KnownFile *Known(const String &Path, bool bAdd);
	KnownFile *Open(const String &Path, bool bAgain);	//NULL if it can not be read, or clangd does not run.
	void Close(KnownFile *pFile);
	void CloseOthers(const KnownFile *pFile);
	bool WaitFor(const KnownFile *pFile, uint uStart, uint uTime);
	bool WaitForAnswer(uint uQuestion);
	void AddFiles(const String &Directory, bool bRecursive);

	Project Settings;
	String SettingsPath;
	uint uSettingsCrc;
	List<String> Sources;
	List<KnownFile *> Files;

	uint uAsked;				//The question that waits for its answer.
	bool bAnswered;
	List<CodePlace> Places;		//What was in it.
	List<CodeSymbol> Found;

	String LinePath;			//LineOf() often needs the same file again.
	TextFile *pLines;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
