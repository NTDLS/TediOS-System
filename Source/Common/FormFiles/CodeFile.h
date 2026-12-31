////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMFILES_CODEFILE_H_
#define _FORMFILES_CODEFILE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    CodeFile: what the files have in common from which Visual Dev makes C++, like Resources.yaml and MainForm.form.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../BuildTools/Strings.h"

#define CODEFILE_LINE	"////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////\r\n"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//For whom code is made.
struct CODEOPTIONS {
	CODEOPTIONS(void) { this->bSystem = false; this->bLibrary = false; }

	bool bSystem;		//For the build of TightOS itself, which finds the headers in Source: "Common/Forms/Forms.h" instead of <TightOS/Forms/Forms.h>.
	bool bLibrary;		//A library of it: its headers are also in the SDK, so they find the others as "../Forms/Forms.h".
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace CodeFile {
	bool Read(const String &Path, String *pOut);
	bool Write(const String &Path, const String &Text, String *pWhy);	//Not when it has this text already: then nothing that uses it is compiled again.
	String CommentsOf(const String &Text);						//The lines at the start of yaml that are a comment: they stay when it is saved.

	//In quotes, as C++ and yaml both read it. What is not ASCII stays as it is. bCode: only for C++, where "??" can start a trigraph.
	String Quote(const String &Text, bool bCode = false);
	String Replaced(const String &Text, char cFrom, char cTo);

	//The parts of what is made:
	String Include(const char *sHeader, const CODEOPTIONS &Options);	//The line for "Forms/Forms.h".
	String EmbedPragmas(void);									//Before the first Embedded().
	//An array with the bytes of a file, and a 0 after them. From is its path from the source, like "Pictures\Cards.png".
	String Embedded(const String &Name, const String &From);
	String EmbedLine(const String &From);						//Only the #embed, without what comes after the file name.
	String ResourceValue(const String &Data);					//What a Resource with that array is.

	bool IsLetter(char cChar);									//Also "_".
	bool IsDigit(char cChar);
	bool IsName(const char *sText);								//One that C++ can have.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
