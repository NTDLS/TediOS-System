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
        if(Pattern.Find(sLine, strlen(sLine), &uStart, &uEnd))
        {
            Pattern.Group(1, &uStart, &uEnd);		//What the first "( )" of the pattern took.
        }

        TextBuffer Out;
        Pattern.Compile("(\\w+)=(\\w+)");
        Pattern.Replace("a=b", 3, "$2=$1", &Out);		//"b=a"

    The time that it takes only grows with the length of the text and of the pattern. Not with "\1", "(?=" or "(?!" in the pattern: those can take very
        much longer, and Find() gives up after a while, see GaveUp(). See Documentation/Libraries/Text.md for what a pattern can have.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Types.H"
#include "TextBuffer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Regex {
public:
	Regex(void);
	~Regex(void);

	bool Compile(const char *sPattern, bool bIgnoreCase = false);	//False if there is a mistake in it: ErrorText() says which.
	const char *ErrorText(void) const { return this->sError; }		//A whole sentence. "" if there is none.

	//The first place at uFrom or later. "^" and "$" are the start and the end of pText. Not from two threads at the same time.
	bool Find(const char *pText, uint uLength, uint *pStart = NULL, uint *pEnd = NULL, uint uFrom = 0);
	bool GaveUp(void) const { return this->bGaveUp; }	//The last Find() or Replace() stopped before it knew whether there is something.

	//Groups are the parts in "( )", numbered from 1 in the order of their "(". 0 is all that was found.
	uint Groups(void) const { return this->uGroups; }
	//What a group took in the last Find() that found something. False if it took no part, like the "(b)" of "a(b)?" in "a".
	bool Group(uint uGroup, uint *pStart, uint *pEnd) const;

	//Adds the text to pOut, with sWith where the pattern is found: "$1" or "${1}" is what group 1 took, "$0" all that was found, "$$" a "$".
	//	At most uMost times, 0 for all. Returns how often.
	uint Replace(const char *pText, uint uLength, const char *sWith, TextBuffer *pOut, uint uMost = 0);

private:
	Regex(const Regex &);
	Regex &operator=(const Regex &);

	typedef struct _tag_Regex_Step {
		byte uCode;			//STEP_*
		byte uChar;
		ushort uSet;		//Its place in pSets, the number of a group, or whether a lookahead is one with "!".
		int iFirst;			//For STEP_SPLIT and STEP_JUMP: steps from this one. The first one is tried first.
		int iSecond;
	} STEP;
	typedef struct _tag_Regex_Set {
		uint uBits[8];		//One for each byte.
	} SET;
	typedef struct _tag_Regex_State {
		uint uStep;
		uint uAt;			//With uSlot: what it gets back.
		uint uSlot;			//The number of a slot and 1, or 0.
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
	bool ParseGroup(uint uDepth, bool *pRepeats);
	bool ParseAgain(void);
	void AddWith(const char *pText, const char *sWith, TextBuffer *pOut) const;
	bool ParseSet(void);
	bool ReadClass(char cClass, SET *pSet) const;
	int ReadEscaped(void);				//The byte after the "\", -1 after Fail().
	void FindStarts(void);
	bool Push(uint uStep, uint uAt);
	bool Matches(uint uStep, const char *pText, uint uLength, uint uAt) const;
	bool Run(const char *pText, uint uLength, uint uStep, uint uFrom, uint *pEnd, uint uDepth);
	bool Keep(uint uSlot, uint uValue);	//Sets a slot, and puts back what it had when this way does not work out.
	void Unwind(uint uBase);
	bool SameAgain(uint uGroup, const char *pText, uint uLength, uint *puAt) const;	//"\1"
	bool PrepareSlots(void);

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
	uint uTriedDirty;		//How many numbers of pTried are not 0.
	uint uGroups;
	uint *pSlots;			//Start and end of each group, then where each open one started, then where each loop was last.
	uint uSlotsSize;
	uint uFound[2];			//All that the last Find() found.
	uint uBudget;			//Steps that are left, when it is a pattern that can take very long.
	bool bBacktrack;		//It has "\1" or a lookahead: what did not work once can work later.
	bool bGaveUp;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
