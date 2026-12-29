////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TEXT_REGEX_H_
#define _TEXT_REGEX_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Regex: finds text by a pattern, like the ones of Perl and C#.

        Regex Pattern;
        if(!Pattern.Compile("void \\w+::On\\w+\\("))
        {
            printf("%s\n", Pattern.ErrorText());
        }
        uint uStart, uEnd;
        if(Pattern.Find(sLine, strlen(sLine), &uStart, &uEnd)) ...

    The time that it takes only grows with the length of the text and of the pattern: there is none that hangs. It has no groups to get out, no "\1" and no
        "(?=". See Documentation/Libraries/Text.md for what a pattern can have.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Regex {
public:
	Regex(void);
	~Regex(void);

	bool Compile(const char *sPattern, bool bIgnoreCase = false);	//False if there is a mistake in it: ErrorText() says which.
	const char *ErrorText(void) const { return this->sError; }		//A whole sentence. "" if there is none.

	//The first place at uFrom or later. "^" and "$" are the start and the end of pText. Not from two threads at the same time.
	bool Find(const char *pText, uint uLength, uint *pStart = NULL, uint *pEnd = NULL, uint uFrom = 0);

private:
	Regex(const Regex &);
	Regex &operator=(const Regex &);

	typedef struct _tag_Regex_Step {
		byte uCode;			//STEP_*
		byte uChar;
		ushort uSet;		//Its place in pSets.
		int iFirst;			//For STEP_SPLIT and STEP_JUMP: steps from this one. The first one is tried first.
		int iSecond;
	} STEP;
	typedef struct _tag_Regex_Set {
		uint uBits[8];		//One for each byte.
	} SET;
	typedef struct _tag_Regex_State {
		uint uStep;
		uint uAt;
	} STATE;

	void Clear(void);
	bool Fail(const char *sWhy);
	bool AddStep(byte uCode, int iFirst = 0, int iSecond = 0, uint uChar = 0);
	bool AddSet(const SET &Set);
	bool AddChar(byte uChar);
	bool InsertStep(uint uPlace, byte uCode, int iFirst, int iSecond);
	bool CopySteps(uint uStart, uint uCount);
	bool ParseAll(uint uDepth);			//Parts with "|" between them.
	bool ParseRow(uint uDepth);			//One after the other.
	bool ParseOne(uint uDepth, bool *pRepeats);
	bool ParseRepeat(uint uStart);
	bool ParseSet(void);
	bool ReadClass(char cClass, SET *pSet) const;
	int ReadEscaped(void);				//The byte after the "\", -1 after Fail().
	void FindStarts(void);
	bool Push(uint uStep, uint uAt);
	bool Matches(uint uStep, const char *pText, uint uLength, uint uAt) const;
	bool Run(const char *pText, uint uLength, uint uFrom, uint *pEnd);

	STEP *pSteps;
	uint uSteps;
	uint uStepsSize;
	SET *pSets;
	uint uSets;
	uint uSetsSize;
	SET Starts;				//What it can start with.
	bool bAnyStart;			//It can also be empty.
	bool bIgnoreCase;
	const char *pPattern;	//While it is compiled: what comes next.
	char sError[128];
	uint *pTried;			//A bit for each step at each place of the text: what did not work once does not work later.
	uint uTriedSize;
	STATE *pStates;			//What is still to try.
	uint uStates;
	uint uStatesSize;

private:
	void *pReserved[2];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
