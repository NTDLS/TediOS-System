////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MCPSERV_KEYS_CPP_
#define _MCPSERV_KEYS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Keys.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"

#include "Keys.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The rows of the keyboard: the key numbers follow each other.
static const struct {
	uint uFirstKey;
	const char *sPlain;
	const char *sShift;
} gRows[] = {
	{ 2, "1234567890-=", "!@#$%^&*()_+" },
	{ 16, "qwertyuiop[]", "QWERTYUIOP{}" },
	{ 30, "asdfghjkl;'`", "ASDFGHJKL:\"~" },
	{ 43, "\\zxcvbnm,./", "|ZXCVBNM<>?" },
	{ KEY_SPACE, " ", " " }
};

static const struct {
	const char *sName;
	uint uKey;
	byte uCharacter;
} gNames[] = {
	{ "Enter", KEY_RETURN, '\r' }, { "Return", KEY_RETURN, '\r' }, { "Tab", KEY_TAB, '\t' }, { "Escape", KEY_ESCAPE, 27 }, { "Esc", KEY_ESCAPE, 27 },
	{ "Space", KEY_SPACE, ' ' }, { "Backspace", KEY_BACKSPACE, '\b' }, { "Delete", KEY_DELETE, 0 }, { "Del", KEY_DELETE, 0 }, { "Insert", KEY_INSERT, 0 },
	{ "Home", KEY_HOME, 0 }, { "End", KEY_END, 0 }, { "PageUp", KEY_PAGEUP, 0 }, { "PageDown", KEY_PAGEDOWN, 0 }, { "Up", KEY_ARROWUP, 0 },
	{ "Down", KEY_ARROWDOWN, 0 }, { "Left", KEY_ARROWLEFT, 0 }, { "Right", KEY_ARROWRIGHT, 0 }, { "ArrowUp", KEY_ARROWUP, 0 },
	{ "ArrowDown", KEY_ARROWDOWN, 0 }, { "ArrowLeft", KEY_ARROWLEFT, 0 }, { "ArrowRight", KEY_ARROWRIGHT, 0 }, { "PrintScreen", KEY_PRINTSCREEN, 0 },
	{ "F11", KEY_F11, 0 }, { "F12", KEY_F12, 0 }, { "Win", KEY_LWIN, 0 }, { "Ctrl", KEY_CTRL, 0 }, { "Shift", KEY_LSHIFT, 0 }, { "Alt", KEY_ALT, 0 }
};

static const struct {
	const char *sName;
	uint uModifier;
	uint uKey;
} gModifiers[] = {
	{ "Ctrl+", KEYMOD_CTRL, KEY_CTRL }, { "Shift+", KEYMOD_SHIFT, KEY_LSHIFT }, { "Alt+", KEYMOD_ALT, KEY_ALT }, { "Win+", KEYMOD_WIN, KEY_LWIN }
};
#define MODIFIER_COUNT	(sizeof(gModifiers) / sizeof(gModifiers[0]))

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Keys::OfModifier(uint uIndex, uint *pKey)
{
	*pKey = (uIndex < MODIFIER_COUNT) ? gModifiers[uIndex].uKey : 0;
	return (uIndex < MODIFIER_COUNT) ? gModifiers[uIndex].uModifier : 0;
}

bool Keys::OfCharacter(uint uCharacter, KEYPRESS *pOut)
{
	pOut->uKey = 0;
	pOut->uModifiers = 0;
	pOut->uCharacter = uCharacter;
	const char cCharacter = (uCharacter < 128) ? (char)uCharacter : '\0';
	for(uint uRow = 0; cCharacter && uRow < sizeof(gRows) / sizeof(gRows[0]); uRow++)
	{
		const int iPlain = IndexOf(gRows[uRow].sPlain, cCharacter);
		const int iShift = IndexOf(gRows[uRow].sShift, cCharacter);
		if(iPlain >= 0 || iShift >= 0)
		{
			pOut->uKey = (ushort)(gRows[uRow].uFirstKey + ((iPlain >= 0) ? iPlain : iShift));
			pOut->uModifiers = (iPlain >= 0) ? 0 : KEYMOD_SHIFT;
			return true;
		}
	}
	return uCharacter >= ' ';
}

bool Keys::Parse(const char *sKeys, KEYPRESS *pOut)
{
	uint uModifiers = 0;
	for(uint uModifier = 0; uModifier < MODIFIER_COUNT; uModifier++)
	{
		const uint uLength = strlen(gModifiers[uModifier].sName);
		if(sKeys[uLength - 1] && strnicmp(sKeys, gModifiers[uModifier].sName, uLength) == 0 && sKeys[uLength])
		{
			uModifiers |= gModifiers[uModifier].uModifier;
			sKeys += uLength;
			uModifier = (uint)-1;	//In any order.
		}
	}
	pOut->uKey = 0;
	pOut->uModifiers = 0;
	pOut->uCharacter = 0;
	if(sKeys[0] && !sKeys[1])
	{
		if(!OfCharacter((byte)((uModifiers & KEYMOD_SHIFT) ? sKeys[0] : (uModifiers ? ToLower(sKeys[0]) : sKeys[0])), pOut))
		{
			return false;
		}
	}
	else if(ToUpper(sKeys[0]) == 'F' && isdigit(sKeys[1]) && (!sKeys[2] || strcmp(sKeys + 1, "10") == 0))
	{
		pOut->uKey = (ushort)(KEY_F1 + atoi(sKeys + 1) - 1);
	}
	else{
		for(uint uName = 0; uName < sizeof(gNames) / sizeof(gNames[0]); uName++)
		{
			if(strcmpi(gNames[uName].sName, sKeys) == 0)
			{
				pOut->uKey = (ushort)gNames[uName].uKey;
				pOut->uCharacter = gNames[uName].uCharacter;
			}
		}
	}
	pOut->uModifiers = (ushort)(uModifiers | (uModifiers ? 0 : pOut->uModifiers));
	if(uModifiers & (KEYMOD_CTRL | KEYMOD_ALT | KEYMOD_WIN))
	{
		pOut->uCharacter = 0;
	}
	return pOut->uKey != 0 || pOut->uCharacter != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
