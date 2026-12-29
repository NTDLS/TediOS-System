////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSH_TERMINALKEYS_CPP_
#define _SSH_TERMINALKEYS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of TerminalKeys.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Utf8.H"
#include "../STDLib.H"
#include "TerminalKeys.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ESCAPE			27
#define DELETE_CODE		127		//What most terminals send for Backspace.

//The keys of a US keyboard by their characters: a row starts at a key, the second text is with Shift.
static const struct {
	uint uFirstKey;
	const char *sPlain;
	const char *sShift;
} gRows[] = {
	{ 2, "1234567890-=", "!@#$%^&*()_+" },
	{ 16, "qwertyuiop[]", "QWERTYUIOP{}" },
	{ 30, "asdfghjkl;'`", "ASDFGHJKL:\"~" },
	{ 43, "\\zxcvbnm,./", "|ZXCVBNM<>?" }
};

//ESC [ number ~
static const struct {
	uint uNumber;
	ushort uKey;
} gNumbers[] = {
	{ 1, KEY_HOME }, { 2, KEY_INSERT }, { 3, KEY_DELETE }, { 4, KEY_END }, { 5, KEY_PAGEUP }, { 6, KEY_PAGEDOWN },
	{ 7, KEY_HOME }, { 8, KEY_END }, { 11, KEY_F1 }, { 12, KEY_F2 }, { 13, KEY_F3 }, { 14, KEY_F4 }, { 15, KEY_F5 },
	{ 17, KEY_F6 }, { 18, KEY_F7 }, { 19, KEY_F8 }, { 20, KEY_F9 }, { 21, KEY_F10 }, { 23, KEY_F11 }, { 24, KEY_F12 }
};

//ESC [ letter, or ESC O letter
static const struct {
	char cLetter;
	ushort uKey;
} gLetters[] = {
	{ 'A', KEY_ARROWUP }, { 'B', KEY_ARROWDOWN }, { 'C', KEY_ARROWRIGHT }, { 'D', KEY_ARROWLEFT }, { 'H', KEY_HOME },
	{ 'F', KEY_END }, { 'P', KEY_F1 }, { 'Q', KEY_F2 }, { 'R', KEY_F3 }, { 'S', KEY_F4 }, { 'M', KEY_RETURN }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void SetKey(KEYPRESS *pOut, uint uKey, uint uModifiers, uint uCharacter)
{
	pOut->uKey = uKey;
	pOut->uModifiers = uModifiers;
	pOut->uCharacter = uCharacter;
}

//A character as Unicode: the key that types it. Those that no key has, like most of the world, only have their character.
bool TerminalKeys::Character(uint uCode, KEYPRESS *pOut)
{
	if(uCode == ' ')
	{
		SetKey(pOut, KEY_SPACE, 0, ' ');
		return true;
	}
	if(uCode < 0x80)
	{
		for(uint uRow = 0; uRow < sizeof(gRows) / sizeof(gRows[0]); uRow++)
		{
			for(uint uAt = 0; gRows[uRow].sPlain[uAt]; uAt++)
			{
				const bool bShift = gRows[uRow].sShift[uAt] == (char)uCode;
				if(bShift || gRows[uRow].sPlain[uAt] == (char)uCode)
				{
					SetKey(pOut, gRows[uRow].uFirstKey + uAt, bShift ? KEYMOD_SHIFT : 0, uCode);
					return true;
				}
			}
		}
		return false;
	}
	if(uCode < 0xA0)
	{
		return false; //A control character.
	}
	SetKey(pOut, 0, 0, uCode);
	return true;
}

//The bytes below the space: keys with their own, and the letters with Ctrl.
bool TerminalKeys::Control(byte uByte, KEYPRESS *pOut)
{
	switch(uByte)
	{
		case '\r':
		case '\n':
			SetKey(pOut, KEY_RETURN, 0, '\r');
			return true;
		case '\t':
			SetKey(pOut, KEY_TAB, 0, '\t');
			return true;
		case '\b':
		case DELETE_CODE:
			SetKey(pOut, KEY_BACKSPACE, 0, '\b');
			return true;
		case 0:
			SetKey(pOut, KEY_SPACE, KEYMOD_CTRL, 0);
			return true;
		default:
			if(uByte <= 26 && this->Character('a' + uByte - 1, pOut))
			{
				SetKey(pOut, pOut->uKey, KEYMOD_CTRL, 0);
				return true;
			}
			return false;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//A complete sequence of Text: ESC [ numbers letter, ESC O letter, or ESC and the character of a key with Alt.
bool TerminalKeys::Sequence(KEYPRESS *pOut)
{
	const char cLast = (char)this->Text[this->uLength - 1];
	if(this->Text[1] != '[' && this->Text[1] != 'O')
	{
		const byte uByte = this->Text[1];
		if(!((uByte < ' ' || uByte == DELETE_CODE) ? this->Control(uByte, pOut) : this->Character(uByte, pOut)))
		{
			return false;
		}
		SetKey(pOut, pOut->uKey, pOut->uModifiers | KEYMOD_ALT, 0);
		return true;
	}

	uint uNumbers[2] = { 0, 0 };
	uint uNumber = 0;
	for(uint uAt = 2; uAt < this->uLength - 1; uAt++)
	{
		const byte uByte = this->Text[uAt];
		if(uByte == ';')
		{
			uNumber++;
		}
		else if(uByte >= '0' && uByte <= '9' && uNumber < 2 && uNumbers[uNumber] < 1000)
		{
			uNumbers[uNumber] = uNumbers[uNumber] * 10 + uByte - '0';
		}
	}
	uint uModifiers = 0;
	if(uNumbers[1] > 1) //1 and then a bit for each.
	{
		uModifiers |= ((uNumbers[1] - 1) & 1) ? KEYMOD_SHIFT : 0;
		uModifiers |= ((uNumbers[1] - 1) & 2) ? KEYMOD_ALT : 0;
		uModifiers |= ((uNumbers[1] - 1) & 4) ? KEYMOD_CTRL : 0;
	}

	if(cLast == 'Z')
	{
		SetKey(pOut, KEY_TAB, KEYMOD_SHIFT, '\t');
		return true;
	}
	if(cLast == '~')
	{
		for(uint uAt = 0; uAt < sizeof(gNumbers) / sizeof(gNumbers[0]); uAt++)
		{
			if(gNumbers[uAt].uNumber == uNumbers[0])
			{
				SetKey(pOut, gNumbers[uAt].uKey, uModifiers, 0);
				return true;
			}
		}
		return false;
	}
	for(uint uAt = 0; uAt < sizeof(gLetters) / sizeof(gLetters[0]); uAt++)
	{
		if(gLetters[uAt].cLetter == cLast)
		{
			SetKey(pOut, gLetters[uAt].uKey, uModifiers, (gLetters[uAt].uKey == KEY_RETURN) ? '\r' : 0);
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TerminalKeys::Add(byte uByte, KEYPRESS *pOut)
{
	if(this->uLength == 0)
	{
		if(uByte >= ' ' && uByte < DELETE_CODE)
		{
			return this->Character(uByte, pOut);
		}
		if(uByte != ESCAPE && (uByte < ' ' || uByte == DELETE_CODE))
		{
			return this->Control(uByte, pOut);
		}
		if(uByte != ESCAPE && (uByte < 0xC2 || uByte > 0xEF))
		{
			return false; //Not the start of a character, or of one that the screen does not have.
		}
		this->Text[this->uLength++] = uByte;
		return false;
	}

	if(this->Text[0] != ESCAPE)
	{
		if((uByte & 0xC0) != 0x80)
		{
			this->uLength = 0; //The character before it was cut off.
			return this->Add(uByte, pOut);
		}
		this->Text[this->uLength++] = uByte;
		if(this->uLength < ((this->Text[0] >= 0xE0) ? 3u : 2u))
		{
			return false;
		}
		const uint uCode = (this->uLength == 2) ? ((this->Text[0] & 0x1F) << 6) | (uByte & 0x3F)
			: ((this->Text[0] & 0x0F) << 12) | ((this->Text[1] & 0x3F) << 6) | (uByte & 0x3F);
		this->uLength = 0;
		return this->Character(uCode, pOut);
	}

	if(this->uLength == 1 && uByte == ESCAPE)
	{
		SetKey(pOut, KEY_ESCAPE, 0, ESCAPE); //The first one was the key. The second can be the start of another.
		return true;
	}
	this->Text[this->uLength++] = uByte;
	const bool bLong = this->Text[1] == '[' || this->Text[1] == 'O';
	const bool bComplete = !bLong || (this->uLength > 2 && uByte >= '@' && uByte <= '~');
	if(!bComplete)
	{
		this->uLength = (this->uLength == KEYS_SEQUENCE) ? 0 : this->uLength; //No key is that long.
		return false;
	}
	const bool bKey = this->Sequence(pOut);
	this->uLength = 0;
	return bKey;
}

bool TerminalKeys::End(KEYPRESS *pOut)
{
	if(this->uLength != 1 || this->Text[0] != ESCAPE)
	{
		return false;
	}
	this->uLength = 0;
	SetKey(pOut, KEY_ESCAPE, 0, ESCAPE);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//ESC [ number ; modifiers letter, where 1 is no modifier. sprintf.H is not needed for that.
static uint WriteSequence(char *sOut, char cKind, uint uNumber, uint uModifiers, char cLetter)
{
	uint uLength = 0;
	sOut[uLength++] = ESCAPE;
	sOut[uLength++] = (uModifiers > 1) ? '[' : cKind;
	if(uModifiers > 1 && uNumber == 0)
	{
		uNumber = 1;
	}
	if(uNumber >= 10)
	{
		sOut[uLength++] = (char)('0' + uNumber / 10);
	}
	if(uNumber)
	{
		sOut[uLength++] = (char)('0' + uNumber % 10);
	}
	if(uModifiers > 1)
	{
		sOut[uLength++] = ';';
		sOut[uLength++] = (char)('0' + uModifiers);
	}
	sOut[uLength++] = cLetter;
	return uLength;
}

uint KeyToTerminal(const KEYPRESS *pKey, bool bApplication, char *sOut)
{
	const bool bShift = (pKey->uModifiers & KEYMOD_SHIFT) != 0;
	const bool bAlt = (pKey->uModifiers & KEYMOD_ALT) != 0;
	const bool bCtrl = (pKey->uModifiers & KEYMOD_CTRL) != 0;
	const uint uModifiers = 1 + (bShift ? 1 : 0) + (bAlt ? 2 : 0) + (bCtrl ? 4 : 0);
	uint uLength = 0;
	if(bAlt)
	{
		sOut[uLength++] = ESCAPE; //For all that has a character. The others have it in their sequence.
	}
	switch(pKey->uKey)
	{
		case KEY_BACKSPACE:
			sOut[uLength++] = bCtrl ? '\b' : DELETE_CODE;
			return uLength;
		case KEY_TAB:
			if(bShift)
			{
				return WriteSequence(sOut, '[', 0, 1, 'Z');
			}
			sOut[uLength++] = '\t';
			return uLength;
		case KEY_ESCAPE:
			sOut[uLength++] = ESCAPE;
			return uLength;
		case KEY_RETURN:
			sOut[uLength++] = '\r';
			return uLength;
		case KEY_SPACE:
			sOut[uLength++] = bCtrl ? '\0' : ' ';
			return uLength;
	}
	for(uint uAt = 0; uAt < sizeof(gLetters) / sizeof(gLetters[0]); uAt++)
	{
		if(gLetters[uAt].uKey == pKey->uKey)
		{
			const bool bFunction = gLetters[uAt].cLetter >= 'P' && gLetters[uAt].cLetter <= 'S';
			return WriteSequence(sOut, (bFunction || bApplication) ? 'O' : '[', 0, uModifiers, gLetters[uAt].cLetter);
		}
	}
	for(uint uAt = 0; uAt < sizeof(gNumbers) / sizeof(gNumbers[0]); uAt++)
	{
		if(gNumbers[uAt].uKey == pKey->uKey)
		{
			return WriteSequence(sOut, '[', gNumbers[uAt].uNumber, uModifiers, '~');
		}
	}

	uint cCharacter = pKey->uCharacter;
	if(!cCharacter || bCtrl || bAlt)
	{
		for(uint uRow = 0; uRow < sizeof(gRows) / sizeof(gRows[0]); uRow++) //Ctrl and Alt can leave the character out.
		{
			const uint uAt = pKey->uKey - gRows[uRow].uFirstKey;
			if(pKey->uKey >= gRows[uRow].uFirstKey && uAt < strlen(gRows[uRow].sPlain))
			{
				cCharacter = (byte)(bShift ? gRows[uRow].sShift : gRows[uRow].sPlain)[uAt];
				break;
			}
		}
		if(bCtrl && cCharacter && !(pKey->uCharacter && bAlt)) //With both and a character it is AltGr, which types one.
		{
			const uint cUpper = (cCharacter >= 'a' && cCharacter <= 'z') ? cCharacter - 32 : cCharacter;
			if((cUpper >= '@' && cUpper <= '_') || cUpper == '/' || cUpper == '-')
			{
				sOut[uLength++] = (cUpper == '/' || cUpper == '-') ? 31 : (char)(cUpper & 31); //Ctrl+/ is Undo in many applications.
				return uLength;
			}
			return 0;
		}
		if(bCtrl && pKey->uCharacter && bAlt)
		{
			cCharacter = pKey->uCharacter;
			uLength = 0;
		}
	}
	if(cCharacter < ' ')
	{
		sOut[uLength] = cCharacter; //Like the Enter of the numeric keypad.
		return cCharacter ? uLength + 1 : 0;
	}
	return uLength + Utf8Encode(cCharacter, sOut + uLength);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
