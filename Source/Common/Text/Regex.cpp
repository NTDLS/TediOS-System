////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TEXT_REGEX_CPP_
#define _TEXT_REGEX_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Regex, see Regex.h.

    A pattern becomes steps, like those of a small processor: STEP_CHAR takes a character, STEP_SPLIT tries two ways. A part of them can be copied to another
        place, because a split and a jump only say how far. Run() goes through them with a list of what is still to try, and never tries a step at the same place
        of the text twice. What STEP_OPEN and STEP_CLOSE write into the slots of the groups is in that list too, to take it back.
    With "\1" or a lookahead, whether a step works also depends on the groups or on a run of its own: then every way is tried, up to a number of steps.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Application/API.h"

#include "Regex.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define STEP_FOUND			0
#define STEP_CHAR			1
#define STEP_ANY			2		//All but a line end.
#define STEP_SET			3
#define STEP_SPLIT			4
#define STEP_JUMP			5
#define STEP_START			6		//^
#define STEP_END			7		//$
#define STEP_WORD			8		//\b
#define STEP_NO_WORD		9		//\B
#define STEP_LOOP			10		//A STEP_SPLIT that is passed again after each time that a part was repeated.
#define STEP_OPEN			11		//(
#define STEP_CLOSE			12		//)
#define STEP_AGAIN			13		//\1
#define STEP_LOOK			14		//(?= and (?! : iFirst is past them.
#define STEP_PUT_BACK		15		//Only in the list: a slot gets its value back.

#define MAX_STEPS			8000	//"(a{1000}){1000}" would be a million.
#define MAX_REPEAT			1000
#define MAX_DEPTH			100
#define MAX_TRIED			(64u * 1024 * 1024 / 4)	//Numbers of 32 bits. A longer text is cut off.
#define NO_LIMIT			-1
#define MAX_GROUPS			99
#define MAX_STATES			(2u * 1024 * 1024)
#define BUDGET				(4u * 1024 * 1024)	//Steps of one Find() with "\1" or a lookahead, and 16 more for each byte of the text.
#define NOT_SET				0xFFFFFFFFu

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool HasBit(const uint *pBits, byte uChar)
{
	return (pBits[uChar >> 5] >> (uChar & 31)) & 1;
}

static void SetBit(uint *pBits, byte uChar)
{
	pBits[uChar >> 5] |= 1u << (uChar & 31);
}

static bool IsWordChar(char cChar)
{
	return (cChar >= 'a' && cChar <= 'z') || (cChar >= 'A' && cChar <= 'Z') || (cChar >= '0' && cChar <= '9') || cChar == '_';
}

//Room for one more. False without memory.
template <class T> static bool Grow(T **ppItems, uint uCount, uint *pSize)
{
	if(uCount < *pSize)
	{
		return true;
	}
	const uint uNew = *pSize ? *pSize * 2 : 32;
	T *pNew = (T *)realloc(*ppItems, uNew * sizeof(T));
	if(!pNew)
	{
		return false;
	}
	*ppItems = pNew;
	*pSize = uNew;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Regex::Regex(void)
{
	this->pSteps = NULL;
	this->uStepsSize = 0;
	this->pSets = NULL;
	this->uSetsSize = 0;
	this->pTried = NULL;
	this->uTriedSize = 0;
	this->pStates = NULL;
	this->uStates = 0;
	this->uStatesSize = 0;
	this->uTriedDirty = 0;
	this->pSlots = NULL;
	this->uSlotsSize = 0;
	this->uBudget = 0;
	this->pPattern = NULL;
	this->bIgnoreCase = false;
	this->Clear();
}

Regex::~Regex(void)
{
	free(this->pSteps);
	free(this->pSets);
	free(this->pTried);
	free(this->pStates);
	free(this->pSlots);
}

void Regex::Clear(void)
{
	this->uSteps = 0;
	this->uSets = 0;
	this->bAnyStart = false;
	this->uGroups = 0;
	this->bBacktrack = false;
	this->bGaveUp = false;
	this->uFound[0] = NOT_SET;
	this->uFound[1] = NOT_SET;
	this->sError[0] = '\0';
	memset(&this->Starts, 0, sizeof(this->Starts));
}

bool Regex::Fail(const char *sWhy)
{
	if(!this->sError[0])
	{
		snprintf(this->sError, sizeof(this->sError), "%s", sWhy);
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Making the steps.

bool Regex::AddStep(byte uCode, int iFirst, int iSecond, uint uChar)
{
	if(this->uSteps >= MAX_STEPS)
	{
		return this->Fail("The pattern is too large.");
	}
	if(!Grow(&this->pSteps, this->uSteps, &this->uStepsSize))
	{
		return this->Fail("There is not enough memory.");
	}
	STEP *pStep = &this->pSteps[this->uSteps++];
	pStep->uCode = uCode;
	pStep->uChar = (byte)uChar;
	pStep->uSet = 0;
	pStep->iFirst = iFirst;
	pStep->iSecond = iSecond;
	return true;
}

bool Regex::AddSet(const SET &Set)
{
	if(!Grow(&this->pSets, this->uSets, &this->uSetsSize))
	{
		return this->Fail("There is not enough memory.");
	}
	if(!this->AddStep(STEP_SET))
	{
		return false;
	}
	this->pSteps[this->uSteps - 1].uSet = (ushort)this->uSets;
	this->pSets[this->uSets++] = Set;
	return true;
}

bool Regex::AddChar(byte uChar)
{
	const byte uLower = (byte)ToLower((char)uChar), uUpper = (byte)ToUpper((char)uChar);
	if(!this->bIgnoreCase || uLower == uUpper || uChar >= 128)
	{
		return this->AddStep(STEP_CHAR, 0, 0, uChar);
	}
	SET Both;
	memset(&Both, 0, sizeof(Both));
	SetBit(Both.uBits, uLower);
	SetBit(Both.uBits, uUpper);
	return this->AddSet(Both);
}

//All after it move, and none of them can go to before uPlace.
bool Regex::InsertStep(uint uPlace, byte uCode, int iFirst, int iSecond)
{
	if(!this->AddStep(uCode, iFirst, iSecond))
	{
		return false;
	}
	const STEP New = this->pSteps[this->uSteps - 1];
	memmove(this->pSteps + uPlace + 1, this->pSteps + uPlace, (this->uSteps - 1 - uPlace) * sizeof(STEP));
	this->pSteps[uPlace] = New;
	return true;
}

bool Regex::CopySteps(uint uStart, uint uCount)
{
	for(uint uStep = 0; uStep < uCount; uStep++)
	{
		if(!this->AddStep(STEP_FOUND))
		{
			return false;
		}
		this->pSteps[this->uSteps - 1] = this->pSteps[uStart + uStep];
	}
	return true;
}

bool Regex::ParseAll(uint uDepth)
{
	if(uDepth > MAX_DEPTH)
	{
		return this->Fail("The pattern has too many ( in each other.");
	}
	const uint uStart = this->uSteps;
	if(!this->ParseRow(uDepth))
	{
		return false;
	}
	if(*this->pPattern != '|')
	{
		return true;
	}
	this->pPattern++;
	const uint uCount = this->uSteps - uStart;
	if(!this->InsertStep(uStart, STEP_SPLIT, 1, uCount + 2) || !this->AddStep(STEP_JUMP))
	{
		return false;
	}
	const uint uJump = this->uSteps - 1;
	if(!this->ParseAll(uDepth + 1))
	{
		return false;
	}
	this->pSteps[uJump].iFirst = this->uSteps - uJump;
	return true;
}

bool Regex::ParseRow(uint uDepth)
{
	while(*this->pPattern && *this->pPattern != '|' && *this->pPattern != ')')
	{
		const uint uStart = this->uSteps;
		bool bRepeats = true;
		if(!this->ParseOne(uDepth, &bRepeats))
		{
			return false;
		}
		while(*this->pPattern && IndexOf("*+?{", *this->pPattern) >= 0)
		{
			const char *pBefore = this->pPattern;
			if(!bRepeats)
			{
				return this->Fail("There is nothing that a *, + or ? could repeat.");
			}
			if(!this->ParseRepeat(uStart))
			{
				return false;
			}
			if(this->pPattern == pBefore)
			{
				break;	//A "{" that is only a character.
			}
		}
	}
	return true;
}

//*pRepeats: a "*" can follow.
bool Regex::ParseOne(uint uDepth, bool *pRepeats)
{
	const char cChar = *this->pPattern++;
	SET Set;
	switch(cChar)
	{
		case '.':
			return this->AddStep(STEP_ANY);
		case '^':
		case '$':
			*pRepeats = false;
			return this->AddStep((cChar == '^') ? STEP_START : STEP_END);
		case '[':
			return this->ParseSet();
		case '*':
		case '+':
		case '?':
			return this->Fail("There is nothing that a *, + or ? could repeat. Write \\*, \\+ or \\? for the character.");
		case '(':
			return this->ParseGroup(uDepth, pRepeats);
		case '\\':
			if(*this->pPattern == 'b' || *this->pPattern == 'B')
			{
				*pRepeats = false;
				return this->AddStep((*this->pPattern++ == 'b') ? STEP_WORD : STEP_NO_WORD);
			}
			if(*this->pPattern >= '1' && *this->pPattern <= '9')
			{
				return this->ParseAgain();
			}
			memset(&Set, 0, sizeof(Set));
			if(this->ReadClass(*this->pPattern, &Set))
			{
				this->pPattern++;
				return this->AddSet(Set);
			}
			else{
				const int iChar = this->ReadEscaped();
				return iChar >= 0 && this->AddChar((byte)iChar);
			}
		default:
			if(!this->AddChar((byte)cChar))
			{
				return false;
			}
			//All bytes of a character of UTF-8 are repeated together.
			while((byte)cChar >= 0xC0 && ((byte)*this->pPattern & 0xC0) == 0x80)
			{
				if(!this->AddChar((byte)*this->pPattern++))
				{
					return false;
				}
			}
			return true;
	}
}

//After the "(".
bool Regex::ParseGroup(uint uDepth, bool *pRepeats)
{
	uint uGroup = 0, uLook = 0;
	if(*this->pPattern == '?')
	{
		const char cKind = this->pPattern[1];
		if(cKind != ':' && cKind != '=' && cKind != '!')
		{
			return this->Fail("Of what starts with \"(?\", there is only \"(?:\", \"(?=\" and \"(?!\".");
		}
		this->pPattern += 2;
		if(cKind != ':')
		{
			*pRepeats = false;
			this->bBacktrack = true;
			uLook = this->uSteps + 1;
			if(!this->AddStep(STEP_LOOK))
			{
				return false;
			}
			this->pSteps[uLook - 1].uSet = (cKind == '!') ? 1 : 0;
		}
	}
	else{
		if(this->uGroups >= MAX_GROUPS)
		{
			return this->Fail("The pattern has more than 99 groups. (?: ) is not one.");
		}
		uGroup = ++this->uGroups;
		if(!this->AddStep(STEP_OPEN))
		{
			return false;
		}
		this->pSteps[this->uSteps - 1].uSet = (ushort)uGroup;
	}
	if(!this->ParseAll(uDepth + 1))
	{
		return false;
	}
	if(*this->pPattern != ')')
	{
		return this->Fail("A ) is missing. Write \\( for the character.");
	}
	this->pPattern++;
	if(uGroup)
	{
		if(!this->AddStep(STEP_CLOSE))
		{
			return false;
		}
		this->pSteps[this->uSteps - 1].uSet = (ushort)uGroup;
	}
	if(uLook)
	{
		//What is looked for ends with a STEP_FOUND of its own.
		if(!this->AddStep(STEP_FOUND))
		{
			return false;
		}
		this->pSteps[uLook - 1].iFirst = this->uSteps - (uLook - 1);
	}
	return true;
}

//"\1", after the "\".
bool Regex::ParseAgain(void)
{
	uint uGroup = *this->pPattern++ - '0';
	//Two digits only if there are that many groups.
	if(*this->pPattern >= '0' && *this->pPattern <= '9' && uGroup * 10 + *this->pPattern - '0' <= this->uGroups)
	{
		uGroup = uGroup * 10 + *this->pPattern++ - '0';
	}
	if(uGroup > this->uGroups)
	{
		return this->Fail("A \\ and a number is what a group before it took, and there is no group of that number.");
	}
	this->bBacktrack = true;
	if(!this->AddStep(STEP_AGAIN))
	{
		return false;
	}
	this->pSteps[this->uSteps - 1].uSet = (ushort)uGroup;
	return true;
}

//The numbers of "{2}", "{2,}" and "{2,5}". False if it is something else: then the "{" is a character, as in "main() {".
static bool ReadCounts(const char **ppPattern, int *pLeast, int *pMost)
{
	const char *pChar = *ppPattern + 1;
	int iNumbers[2] = { 0, 0 };
	int iNumber = 0;
	bool bDigits[2] = { false, false };
	for(; *pChar && *pChar != '}'; pChar++)
	{
		if(*pChar == ',' && iNumber == 0)
		{
			iNumber++;
			continue;
		}
		if(*pChar < '0' || *pChar > '9')
		{
			return false;
		}
		bDigits[iNumber] = true;
		iNumbers[iNumber] = (iNumbers[iNumber] > MAX_REPEAT) ? iNumbers[iNumber] : iNumbers[iNumber] * 10 + *pChar - '0';
	}
	if(!*pChar || !bDigits[0])
	{
		return false;
	}
	*pLeast = iNumbers[0];
	*pMost = (iNumber == 0) ? iNumbers[0] : bDigits[1] ? iNumbers[1] : NO_LIMIT;
	*ppPattern = pChar + 1;
	return true;
}

//What is from uStart on is repeated.
bool Regex::ParseRepeat(uint uStart)
{
	int iLeast = 0, iMost = NO_LIMIT;
	const char cChar = *this->pPattern;
	if(cChar == '{')
	{
		if(!ReadCounts(&this->pPattern, &iLeast, &iMost))
		{
			return this->AddChar((byte)*this->pPattern++);
		}
		if(iLeast > MAX_REPEAT || iMost > MAX_REPEAT || (iMost != NO_LIMIT && iMost < iLeast))
		{
			return this->Fail("The numbers in {} can be up to 1000, the smaller one first.");
		}
	}
	else{
		iLeast = (cChar == '+') ? 1 : 0;
		iMost = (cChar == '?') ? 1 : NO_LIMIT;
		this->pPattern++;
	}
	const bool bShort = *this->pPattern == '?';		//As few as possible.
	this->pPattern += bShort ? 1 : 0;
	const uint uCount = this->uSteps - uStart;
	//The first copy is at the end first, and goes there again when all others are made: so uStart always has one that is not changed.
	for(int iCopy = 0; iCopy < iLeast; iCopy++)
	{
		if(!this->CopySteps(uStart, uCount))
		{
			return false;
		}
	}
	if(iMost == NO_LIMIT)
	{
		if(!this->AddStep(STEP_LOOP, bShort ? uCount + 2 : 1, bShort ? 1 : uCount + 2) || !this->CopySteps(uStart, uCount)
			|| !this->AddStep(STEP_JUMP, -(int)(uCount + 1)))
		{
			return false;
		}
	}
	for(int iLeft = iMost - iLeast; iMost != NO_LIMIT && iLeft > 0; iLeft--)
	{
		const int iPast = iLeft * (uCount + 1);
		if(!this->AddStep(STEP_SPLIT, bShort ? iPast : 1, bShort ? 1 : iPast) || !this->CopySteps(uStart, uCount))
		{
			return false;
		}
	}
	memmove(this->pSteps + uStart, this->pSteps + uStart + uCount, (this->uSteps - uStart - uCount) * sizeof(STEP));
	this->uSteps -= uCount;
	return true;
}

//\d, \w and \s, and with a capital all others.
bool Regex::ReadClass(char cClass, SET *pSet) const
{
	const char cLower = ToLower(cClass);
	if(cLower != 'd' && cLower != 'w' && cLower != 's')
	{
		return false;
	}
	for(uint uChar = 0; uChar < 256; uChar++)
	{
		const char cChar = (char)uChar;
		const bool bIn = (cLower == 'd') ? cChar >= '0' && cChar <= '9' : (cLower == 'w') ? IsWordChar(cChar) : uChar && IndexOf(" \t\r\n\f\v", cChar) >= 0;
		if(bIn == (cLower == cClass))
		{
			SetBit(pSet->uBits, (byte)uChar);
		}
	}
	return true;
}

int Regex::ReadEscaped(void)
{
	static const char gLetters[] = "tnrfv", gChars[] = "\t\n\r\f\v";
	const char cChar = *this->pPattern;
	if(!cChar)
	{
		(void)this->Fail("The pattern ends with a \\. Write \\\\ for the character.");
		return -1;
	}
	this->pPattern++;
	const int iLetter = IndexOf(gLetters, cChar);
	if(iLetter >= 0)
	{
		return gChars[iLetter];
	}
	if(cChar == 'x')
	{
		int iValue = 0;
		for(int iDigit = 0; iDigit < 2; iDigit++)
		{
			const char cDigit = ToLower(*this->pPattern);
			const int iDigitValue = (cDigit >= '0' && cDigit <= '9') ? cDigit - '0' : (cDigit >= 'a' && cDigit <= 'f') ? cDigit - 'a' + 10 : -1;
			if(iDigitValue < 0)
			{
				(void)this->Fail("After \\x there must be two digits, like \\x41.");
				return -1;
			}
			iValue = iValue * 16 + iDigitValue;
			this->pPattern++;
		}
		return iValue;
	}
	if(cChar != '_' && IsWordChar(cChar))
	{
		char sWhy[64];
		snprintf(sWhy, sizeof(sWhy), "\\%c has no meaning here.", cChar);
		(void)this->Fail(sWhy);
		return -1;
	}
	return (byte)cChar;
}

//After the "[".
bool Regex::ParseSet(void)
{
	SET Set;
	memset(&Set, 0, sizeof(Set));
	const bool bNot = *this->pPattern == '^';
	this->pPattern += bNot ? 1 : 0;
	for(bool bFirst = true; *this->pPattern && (bFirst || *this->pPattern != ']'); bFirst = false)
	{
		int iFrom = (byte)*this->pPattern++;
		if(iFrom == '\\')
		{
			if(this->ReadClass(*this->pPattern, &Set))
			{
				this->pPattern++;
				continue;
			}
			iFrom = this->ReadEscaped();
		}
		int iTo = iFrom;
		if(iFrom >= 0 && this->pPattern[0] == '-' && this->pPattern[1] && this->pPattern[1] != ']')
		{
			this->pPattern++;
			iTo = (byte)*this->pPattern++;
			iTo = (iTo == '\\') ? this->ReadEscaped() : iTo;
		}
		if(iFrom < 0 || iTo < 0)
		{
			return false;
		}
		if(iTo < iFrom)
		{
			return this->Fail("In [], the first character of a range must be the smaller one, like a-z.");
		}
		for(int iChar = iFrom; iChar <= iTo; iChar++)
		{
			SetBit(Set.uBits, (byte)iChar);
			if(this->bIgnoreCase && iChar < 128)
			{
				SetBit(Set.uBits, (byte)ToLower((char)iChar));
				SetBit(Set.uBits, (byte)ToUpper((char)iChar));
			}
		}
	}
	if(!*this->pPattern)
	{
		return this->Fail("A ] is missing. Write \\[ for the character.");
	}
	this->pPattern++;
	for(uint uPart = 0; uPart < 8 && bNot; uPart++)
	{
		Set.uBits[uPart] = ~Set.uBits[uPart];
	}
	return this->AddSet(Set);
}

bool Regex::Compile(const char *sPattern, bool bIgnoreCase)
{
	this->Clear();
	this->bIgnoreCase = bIgnoreCase;
	this->pPattern = sPattern;
	bool bOK = this->ParseAll(0);
	if(bOK && *this->pPattern)
	{
		bOK = this->Fail("There is a ) without a (. Write \\) for the character.");
	}
	bOK = bOK && this->AddStep(STEP_FOUND);
	this->pPattern = NULL;
	if(!bOK)
	{
		this->uSteps = 0;
		return false;
	}
	this->FindStarts();
	return true;
}

//Most places of a text can be left out at once with this.
void Regex::FindStarts(void)
{
	byte *pSeen = (byte *)calloc(this->uSteps, 1);
	this->uStates = 0;
	this->bAnyStart = !pSeen || !this->Push(0, 0);
	while(!this->bAnyStart && this->uStates)
	{
		const uint uStep = this->pStates[--this->uStates].uStep;
		const STEP &Step = this->pSteps[uStep];
		if(pSeen[uStep])
		{
			continue;
		}
		pSeen[uStep] = 1;
		switch(Step.uCode)
		{
			case STEP_FOUND:
				this->bAnyStart = true;
				break;
			case STEP_CHAR:
				SetBit(this->Starts.uBits, Step.uChar);
				break;
			case STEP_ANY:
				memset(&this->Starts, 0xFF, sizeof(this->Starts));
				break;
			case STEP_SET:
				for(uint uPart = 0; uPart < 8; uPart++)
				{
					this->Starts.uBits[uPart] |= this->pSets[Step.uSet].uBits[uPart];
				}
				break;
			case STEP_SPLIT:
			case STEP_LOOP:
				this->bAnyStart = !this->Push(uStep + Step.iSecond, 0) || !this->Push(uStep + Step.iFirst, 0);
				break;
			case STEP_JUMP:
			case STEP_LOOK:		//What follows it says what it can start with.
				this->bAnyStart = !this->Push(uStep + Step.iFirst, 0);
				break;
			case STEP_AGAIN:
				this->bAnyStart = true;
				break;
			default:
				this->bAnyStart = !this->Push(uStep + 1, 0);
				break;
		}
	}
	free(pSeen);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Finding.

bool Regex::Push(uint uStep, uint uAt)
{
	if(this->uStates >= MAX_STATES || !Grow(&this->pStates, this->uStates, &this->uStatesSize))
	{
		return false;
	}
	this->pStates[this->uStates].uSlot = 0;
	this->pStates[this->uStates].uStep = uStep;
	this->pStates[this->uStates].uAt = uAt;
	this->uStates++;
	return true;
}

//For the steps that take a character, or only look at the place.
bool Regex::Matches(uint uStep, const char *pText, uint uLength, uint uAt) const
{
	const STEP &Step = this->pSteps[uStep];
	switch(Step.uCode)
	{
		case STEP_CHAR:		return uAt < uLength && (byte)pText[uAt] == Step.uChar;
		case STEP_ANY:		return uAt < uLength && pText[uAt] != '\n';
		case STEP_SET:		return uAt < uLength && HasBit(this->pSets[Step.uSet].uBits, (byte)pText[uAt]);
		case STEP_START:	return uAt == 0;
		case STEP_END:		return uAt == uLength;
		default:			break;
	}
	const bool bBefore = uAt > 0 && IsWordChar(pText[uAt - 1]), bAfter = uAt < uLength && IsWordChar(pText[uAt]);
	return (bBefore != bAfter) == (Step.uCode == STEP_WORD);
}

bool Regex::Keep(uint uSlot, uint uValue)
{
	if(!this->Push(STEP_PUT_BACK, this->pSlots[uSlot]))
	{
		return false;
	}
	this->pStates[this->uStates - 1].uSlot = uSlot + 1;
	this->pSlots[uSlot] = uValue;
	return true;
}

//Drops what is in the list above uBase, and takes back what it wrote into the slots.
void Regex::Unwind(uint uBase)
{
	while(this->uStates > uBase)
	{
		const STATE &State = this->pStates[--this->uStates];
		if(State.uSlot)
		{
			this->pSlots[State.uSlot - 1] = State.uAt;
		}
	}
}

//"\1": the text that the group took, again. A group that took nothing is empty.
bool Regex::SameAgain(uint uGroup, const char *pText, uint uLength, uint *puAt) const
{
	const uint uStart = this->pSlots[2 * uGroup], uEnd = this->pSlots[2 * uGroup + 1];
	if(uStart == NOT_SET)
	{
		return true;
	}
	const uint uCount = uEnd - uStart;
	if(uCount > uLength - *puAt)
	{
		return false;
	}
	for(uint uChar = 0; uChar < uCount; uChar++)
	{
		const char cFirst = pText[uStart + uChar], cAgain = pText[*puAt + uChar];
		if(cFirst != cAgain && !(this->bIgnoreCase && ToLower(cFirst) == ToLower(cAgain)))
		{
			return false;
		}
	}
	*puAt += uCount;
	return true;
}

//Whether the steps from uStep on work from uFrom on. The list is used above what it has, and is left so after false.
bool Regex::Run(const char *pText, uint uLength, uint uStep, uint uFrom, uint *pEnd, uint uDepth)
{
	const uint uBase = this->uStates;
	const uint uLoops = 3 * (this->uGroups + 1);	//The first slot of the loops.
	bool bOK = this->Push(uStep, uFrom);
	while(bOK && this->uStates > uBase)
	{
		STATE State = this->pStates[--this->uStates];
		if(State.uSlot)
		{
			this->pSlots[State.uSlot - 1] = State.uAt;
			continue;
		}
		//Goes on with one way as long as it can, without the list.
		for(;;)
		{
			if(this->bBacktrack)
			{
				if(!this->uBudget)
				{
					bOK = false;
					break;
				}
				this->uBudget--;
			}
			else{
				const ui64 uBit = (ui64)State.uAt * this->uSteps + State.uStep;
				const uint uPart = (uint)(uBit >> 5);
				if((this->pTried[uPart] >> (uBit & 31)) & 1)
				{
					break;
				}
				this->pTried[uPart] |= 1u << (uBit & 31);
				this->uTriedDirty = (uPart >= this->uTriedDirty) ? uPart + 1 : this->uTriedDirty;
			}
			const STEP &Step = this->pSteps[State.uStep];
			if(Step.uCode == STEP_FOUND)
			{
				*pEnd = State.uAt;
				return true;
			}
			if(Step.uCode == STEP_SPLIT || Step.uCode == STEP_LOOP)
			{
				//Without pTried, a part that takes nothing would be repeated forever.
				if(Step.uCode == STEP_LOOP && this->bBacktrack)
				{
					if(this->pSlots[uLoops + State.uStep] == State.uAt)
					{
						break;
					}
					bOK = this->Keep(uLoops + State.uStep, State.uAt);
				}
				bOK = bOK && this->Push(State.uStep + Step.iSecond, State.uAt);
				State.uStep += Step.iFirst;
				if(!bOK)
				{
					break;
				}
				continue;
			}
			if(Step.uCode == STEP_JUMP)
			{
				State.uStep += Step.iFirst;
				continue;
			}
			if(Step.uCode == STEP_OPEN || Step.uCode == STEP_CLOSE)
			{
				const uint uOpen = 2 * (this->uGroups + 1) + Step.uSet;
				bOK = (Step.uCode == STEP_OPEN) ? this->Keep(uOpen, State.uAt)
					: this->Keep(2 * Step.uSet, this->pSlots[uOpen]) && this->Keep(2 * Step.uSet + 1, State.uAt);
				if(!bOK)
				{
					break;
				}
				State.uStep++;
				continue;
			}
			if(Step.uCode == STEP_AGAIN)
			{
				if(!this->SameAgain(Step.uSet, pText, uLength, &State.uAt))
				{
					break;
				}
				State.uStep++;
				continue;
			}
			if(Step.uCode == STEP_LOOK)
			{
				const uint uMark = this->uStates;
				uint uEnd;
				const bool bThere = this->Run(pText, uLength, State.uStep + 1, State.uAt, &uEnd, uDepth + 1);
				if(!this->uBudget || this->bGaveUp)
				{
					bOK = false;
					break;
				}
				if(bThere && !Step.uSet)
				{
					//No other way through it is tried. What its groups took stays, until this way does not work out.
					uint uKept = uMark;
					for(uint uState = uMark; uState < this->uStates; uState++)
					{
						if(this->pStates[uState].uSlot)
						{
							this->pStates[uKept++] = this->pStates[uState];
						}
					}
					this->uStates = uKept;
				}
				else{
					this->Unwind(uMark);
				}
				if(bThere == (Step.uSet != 0))
				{
					break;
				}
				State.uStep += Step.iFirst;
				continue;
			}
			if(!this->Matches(State.uStep, pText, uLength, State.uAt))
			{
				break;
			}
			State.uAt += (Step.uCode <= STEP_SET) ? 1 : 0;
			State.uStep++;
		}
	}
	if(!bOK)
	{
		this->bGaveUp = true;
	}
	return false;
}

bool Regex::PrepareSlots(void)
{
	const uint uNeeded = 3 * (this->uGroups + 1) + (this->bBacktrack ? this->uSteps : 0);
	if(uNeeded > this->uSlotsSize)
	{
		free(this->pSlots);
		this->pSlots = (uint *)malloc(uNeeded * sizeof(uint));
		this->uSlotsSize = this->pSlots ? uNeeded : 0;
	}
	if(!this->pSlots)
	{
		return false;
	}
	memset(this->pSlots, 0xFF, uNeeded * sizeof(uint));	//NOT_SET
	return true;
}

bool Regex::Find(const char *pText, uint uLength, uint *pStart, uint *pEnd, uint uFrom)
{
	this->bGaveUp = false;
	this->uFound[0] = NOT_SET;
	this->uFound[1] = NOT_SET;
	if(!this->uSteps || !this->PrepareSlots())
	{
		return false;
	}
	if(!this->bBacktrack)
	{
		const uint uMost = (uint)((ui64)MAX_TRIED * 32 / this->uSteps) - 1;
		uLength = (uLength < uMost) ? uLength : uMost;
	}
	const ui64 uAllowed = BUDGET + (ui64)uLength * 16;
	this->uBudget = (uAllowed < NOT_SET) ? (uint)uAllowed : NOT_SET;
	bool bReady = false;
	for(uint uAt = uFrom; uAt <= uLength; uAt++)
	{
		if(!this->bAnyStart && (uAt == uLength || !HasBit(this->Starts.uBits, (byte)pText[uAt])))
		{
			continue;
		}
		if(!bReady && !this->bBacktrack)
		{
			const uint uNeeded = (uint)(((ui64)(uLength + 1) * this->uSteps + 31) >> 5);
			if(uNeeded > this->uTriedSize)
			{
				free(this->pTried);
				this->pTried = (uint *)calloc(uNeeded, sizeof(uint));
				this->uTriedSize = this->pTried ? uNeeded : 0;
				this->uTriedDirty = 0;
			}
			if(!this->pTried)
			{
				return false;
			}
			//Only what the last time has written: many calls for one long text would take very long otherwise.
			memset(this->pTried, 0, this->uTriedDirty * sizeof(uint));
			this->uTriedDirty = 0;
			bReady = true;
		}
		this->uStates = 0;
		uint uEnd;
		if(this->Run(pText, uLength, 0, uAt, &uEnd, 0))
		{
			this->uFound[0] = uAt;
			this->uFound[1] = uEnd;
			if(pStart)
			{
				*pStart = uAt;
			}
			if(pEnd)
			{
				*pEnd = uEnd;
			}
			return true;
		}
		if(this->bGaveUp)
		{
			return false;
		}
	}
	return false;
}

bool Regex::Group(uint uGroup, uint *pStart, uint *pEnd) const
{
	if(this->uFound[0] == NOT_SET || uGroup > this->uGroups)
	{
		return false;
	}
	const uint *pPlace = uGroup ? this->pSlots + 2 * uGroup : this->uFound;
	if(pPlace[0] == NOT_SET)
	{
		return false;
	}
	*pStart = pPlace[0];
	*pEnd = pPlace[1];
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Replacing.

void Regex::AddWith(const char *pText, const char *sWith, TextBuffer *pOut) const
{
	while(*sWith)
	{
		if(*sWith != '$')
		{
			pOut->Add(*sWith++);
			continue;
		}
		const char *pAfter = sWith + 1;
		if(*pAfter == '$')
		{
			pOut->Add('$');
			sWith += 2;
			continue;
		}
		const bool bBraces = *pAfter == '{';
		pAfter += bBraces ? 1 : 0;
		uint uGroup = 0, uDigits = 0;
		//As many digits as make the number of a group.
		while(*pAfter >= '0' && *pAfter <= '9' && uGroup * 10 + *pAfter - '0' <= this->uGroups)
		{
			uGroup = uGroup * 10 + *pAfter++ - '0';
			uDigits++;
		}
		if(!uDigits || (bBraces && *pAfter != '}'))
		{
			pOut->Add(*sWith++);	//Not one: it stays as it is written.
			continue;
		}
		sWith = pAfter + (bBraces ? 1 : 0);
		uint uStart, uEnd;
		if(this->Group(uGroup, &uStart, &uEnd))
		{
			pOut->Add(pText + uStart, uEnd - uStart);
		}
	}
}

uint Regex::Replace(const char *pText, uint uLength, const char *sWith, TextBuffer *pOut, uint uMost)
{
	uint uCount = 0, uCopied = 0, uFrom = 0, uStart, uEnd;
	this->bGaveUp = false;
	while(uFrom <= uLength && (!uMost || uCount < uMost) && this->Find(pText, uLength, &uStart, &uEnd, uFrom))
	{
		pOut->Add(pText + uCopied, uStart - uCopied);
		this->AddWith(pText, sWith, pOut);
		uCopied = uEnd;
		uFrom = uEnd;
		uCount++;
		//After an empty place, the next one is behind the next character.
		if(uStart == uEnd)
		{
			uFrom++;
			while(uFrom < uLength && ((byte)pText[uFrom] & 0xC0) == 0x80)
			{
				uFrom++;
			}
		}
	}
	pOut->Add(pText + uCopied, uLength - uCopied);
	return uCount;
}

////////
#endif
