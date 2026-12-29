////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CODETOOLS_CODECLIENT_H_
#define _CODETOOLS_CODECLIENT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    CodeClient: clangd, which knows C and C++ like a compiler, for any application. It starts clangd when it is needed, tells it the files with the settings of
        their project, and sends questions of the Language Server Protocol. What inherits from it gets the answers:

        class Finder : public CodeClient {
        protected:
            virtual void OnAnswer(uint uQuestion, const DataDocument &Message);
            virtual void OnProblems(const String &Path, uint uVersion, const List<CodeProblem> &Problems);
        };

        if(Find.Tell(Path, eKind, uVersion, pText, uLength))
        {
            uQuestion = Find.Ask("textDocument/definition", Path, iLine, iColumn);
            while(!Find.bDone && Find.Read(1000)) ...
        }

    Nothing is received without Read(). A line and a column are from 0, and the column is a byte of the text that it was told.
    See Documentation/Libraries/CodeTools.md, and Documentation/Libraries/Clangd.md for clangd itself.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"
#include "../Text/Text.h"
#include "../Text/TextBuffer.h"

#include "Solution.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Something that is wrong in a file.
class CodeProblem {
public:
	CodeProblem(void) : bError(false), iLine(0), iColumn(0), iEndLine(0), iEndColumn(0) { }

	bool bError;		//A warning otherwise.
	String Text;
	String Note;		//More about it, like where something else with this name is. It can have several lines, or be empty.
	int iLine;
	int iColumn;
	int iEndLine;		//The place after it. It can be the same as the start.
	int iEndColumn;
};

//Where something is.
class CodePlace {
public:
	CodePlace(void) : iLine(0), iColumn(0) { }

	String Path;		//Complete.
	int iLine;
	int iColumn;
};

class CodeClient {
public:
	CodeClient(void);
	virtual ~CodeClient(void);

	static bool IsInstalled(void);
	//The settings of a project are for the files in it. It can change until Tell(). NULL for none.
	void SetProject(const Project *pProject) { this->pProject = pProject; this->pSolution = NULL; }
	void SetSolution(const Solution *pSolution) { this->pSolution = pSolution; this->pProject = NULL; }	//The same: a file gets the settings of its project.
	bool IsRunning(void) const { return this->pProcess != NULL; }
	const String &WhyNot(void) const { return this->Reason; }	//After Tell() was false: a sentence for the user.
	virtual void Stop(void);	//Forgets everything. The next Tell() starts it again.

	//The text of a file, which does not have to be on the disk. Nothing happens if it has this uVersion already. False if clangd is not there.
	bool Tell(const String &Path, FILEKIND eKind, uint uVersion, const char *pText, uint uLength);
	void Forget(const String &Path);	//It was closed. What clangd found in it stays, also for other files.
	void Recheck(const String &Path);	//Other files have changed: looks for problems again, in all files that need it.

	//Handles what has come, and waits up to uTimeout milliseconds if there is nothing. False if clangd has ended: everything is forgotten then.
	bool Read(uint uTimeout);

protected:
	//Sends a question. pMore: more parameters as JSON, each with a "," before it. Returns its number, which OnAnswer() has.
	uint Ask(const char *sMethod, const String &Path, int iLine, int iColumn, const char *sMore = NULL);
	uint AskSymbols(const String &Query);	//The names in all files that it was told, also those that were closed, and in their headers.
	void CancelQuestion(uint *puAsked);		//The answer does not matter any more. Nothing if it is 0, and it is 0 afterwards.

	virtual void OnStarted(void) { }
	virtual void OnAnswer(uint uQuestion, const DataDocument &Message) = 0;	//"result" has it. After an error there is none.
	//What is wrong in a file, some time after each Tell(). It comes without a question, and also when nothing is wrong any more.
	virtual void OnProblems(const String &Path, uint uVersion, const List<CodeProblem> &Problems) = 0;

	static const char *TextOf(const DataNode *pNode);		//"" if there is none.
	static String FromUTF8(const char *sText);
	static uint FindText(const char *pText, uint uLength, uint uFrom, const char *sFind);	//uLength if it is not there.
	static String PathOf(const char *sAddress);				//Of "file:///C:/A.cpp". Empty if it is not a file.
	static bool ReadPlace(const DataNode *pPlace, CodePlace *pOut);		//A Location. False if it is not in a file.

private:
	CodeClient(const CodeClient &);
	CodeClient &operator=(const CodeClient &);

	class OpenFile {
	public:
		OpenFile(void) : uVersion(0) { }
		String Path;
		uint uVersion;
	};

	bool Start(void);
	void HasEnded(void);
	void Send(const TextBuffer &Message);
	static void AddCommand(TextBuffer *pOut, const Project *pFrom, const String &Development, const String &Path, FILEKIND eKind);
	const Project *ProjectOf(const String &Path) const;		//NULL if it is in none.
	int IndexOfFile(const String &Path) const;	//-1 if it was not told.
	bool ReadMessage(void);						//False if there is no complete one.
	void Handle(const char *pText, uint uLength);
	void ReadProblems(const DataNode *pProblems, List<CodeProblem> *pOut);

	const Project *pProject;
	const Solution *pSolution;
	String Development;				//The directory with the SDK.
	PipedProcess *pProcess;			//NULL if it does not run.
	ProcessInput *pInput;
	bool bReady;					//It has answered the first message. Before that it gets no other.
	TextBuffer Waiting;				//What it gets then.
	TextBuffer Received;
	List<OpenFile> Files;
	uint uQuestion;					//The last number that was used.
	uint uCrashes;					//Since the last answer.
	String Reason;					//See WhyNot().

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedCodeClient1(void);
	virtual void ReservedCodeClient2(void);
	virtual void ReservedCodeClient3(void);
	virtual void ReservedCodeClient4(void);

private:
	void *pReserved[8];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
