////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MCPSERV_FORMTOOLS_CPP_
#define _MCPSERV_FORMTOOLS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Tools for the screen: forms, pictures, the mouse, the keyboard and the clipboard. The input goes the way of a Remote Desktop, so it works in text mode too,
        and while somebody is connected with one.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/Utf8.H"
#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Common/ImageWriter/ImageWriter.h"

#include "Keys.h"
#include "Symbols.h"
#include "ToolCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_FORMS			256
#define DESCRIBE_BYTES		(512u * 1024)
#define DESCRIBE_TIME		3000		//Milliseconds that an application has to answer.
#define MAX_PICTURE			1568		//Models make larger pictures smaller themselves, and then the positions are wrong.
#define INPUT_TIME			1000		//Until the application has taken the keys before.
#define CLICK_TIME			30
#define SETTLE_TIME			200			//For what a click opens.
#define DRAG_STEPS			12
#define MAX_TYPED			100000
#define TYPED_AT_ONCE		64		//Characters. Then a pause, or the queue of a busy application is full and it loses some.
#define TYPE_PAUSE			20		//Milliseconds.
#define WAIT_STEP			100

static Mutex gInputLock;		//The keys of two calls do not mix.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Forms.

class FormList {
public:
	FormList(void)
	{
		this->pForms = new SYSFORMINFO[MAX_FORMS];
		const uint uAll = Desktop::List(this->pForms, MAX_FORMS);
		this->uCount = (uAll < MAX_FORMS) ? uAll : MAX_FORMS;
	}
	~FormList(void) { delete[] this->pForms; }

	uint Count(void) const { return this->uCount; }
	const SYSFORMINFO &operator[](uint uIndex) const { return this->pForms[uIndex]; }
	const SYSFORMINFO *Find(uint uForm) const
	{
		for(uint uIndex = 0; uIndex < this->uCount; uIndex++)
		{
			if(this->pForms[uIndex].uForm == uForm)
			{
				return &this->pForms[uIndex];
			}
		}
		return NULL;
	}

private:
	FormList(const FormList &);
	FormList &operator=(const FormList &);

	SYSFORMINFO *pForms;
	uint uCount;
};

static bool NoForm(ToolCall *pCall, uint uForm)
{
	return Desktop::IsRunning() ? pCall->Fail("There is no form %u. list_forms has them.", uForm)
		: pCall->Fail("There is no desktop, so no forms. start_application with explore and the argument /desktop starts it.");
}

static void PrintForm(ToolCall *pCall, const SYSFORMINFO &Form)
{
	static const char * const gStates[] = { "hidden", "", "minimized", "maximized" };
	char sPath[PROCESSINFO_PATH] = "?";
	(void)Symbols::FindProcessPath(Form.uProcessId, sPath);
	pCall->Print("form %u \"%s\" at %d,%d size %ux%u %s%s process %u %s\n", Form.uForm, Form.sTitle, Form.iX, Form.iY, Form.uWidth, Form.uHeight,
		(Form.uState <= FORMSTATE_MAXIMIZED) ? gStates[Form.uState] : "snapped", Form.bActive ? " active" : "", Form.uProcessId, sPath + LastIndexOf(sPath, '\\') + 1);
}

static bool ListForms(ToolCall *pCall)
{
	const FormList Forms;
	if(!Forms.Count())
	{
		return pCall->Fail(Desktop::IsRunning() ? "There are no forms." : "There is no desktop. start_application with explore and the argument /desktop starts it.");
	}
	for(uint uForm = 0; uForm < Forms.Count(); uForm++)
	{
		if(Forms[uForm].uState != FORMSTATE_HIDDEN)
		{
			PrintForm(pCall, Forms[uForm]);
		}
	}
	return true;
}

//What is on it, for free(). NULL after Fail().
static char *Describe(ToolCall *pCall, uint uForm)
{
	char *pText = (char *)malloc(DESCRIBE_BYTES);
	const uint uLength = pText ? Desktop::Describe(uForm, pText, DESCRIBE_BYTES - 1, DESCRIBE_TIME) : 0;
	if(uLength)
	{
		pText[(uLength < DESCRIBE_BYTES) ? uLength : DESCRIBE_BYTES - 1] = '\0';
		return pText;
	}
	free(pText);
	const FormList Forms;
	const SYSFORMINFO *pForm = Forms.Find(uForm);
	if(pForm)
	{
		(void)pCall->Fail("Form %u \"%s\" did not answer within %u seconds, its application is busy or hangs. list_threads with process=%u and stacks shows where.", uForm,
			pForm->sTitle, DESCRIBE_TIME / 1000, pForm->uProcessId);
	}
	else{
		(void)NoForm(pCall, uForm);
	}
	return NULL;
}

//The form of the argument, or else the active one. 0 after Fail().
static uint FormOf(ToolCall *pCall)
{
	if(pCall->Has("form"))
	{
		return (uint)pCall->Number("form", 0);
	}
	const FormList Forms;
	for(uint uForm = 0; uForm < Forms.Count(); uForm++)
	{
		if(Forms[uForm].bActive)
		{
			return Forms[uForm].uForm;
		}
	}
	(void)pCall->Fail("There is no active form: give one from list_forms.");
	return 0;
}

static bool ReadForm(ToolCall *pCall)
{
	const uint uForm = FormOf(pCall);
	char *pText = uForm ? Describe(pCall, uForm) : NULL;
	if(!pText)
	{
		return false;
	}
	pCall->Print("form %u\n", uForm);
	pCall->AddText(pText);
	free(pText);
	return true;
}

//Somebody may have switched to the shell or to a game. The lowest form is the desktop itself.
static void DisplayDesktop(const FormList &Forms)
{
	if(Forms.Count())
	{
		(void)ShowProcess(Forms[Forms.Count() - 1].uProcessId);
	}
}

//A form that is covered or minimized can not be clicked. The one on top is not touched: that would close a menu.
static void BringToFront(uint uForm)
{
	const FormList Forms;
	const SYSFORMINFO *pForm = Forms.Find(uForm);
	DisplayDesktop(Forms);
	if(pForm && !pForm->bActive)
	{
		(void)Desktop::Activate(uForm);
		(void)Sleep(CLICK_TIME * 2);
	}
}

static bool FormAction(ToolCall *pCall)
{
	const uint uForm = (uint)pCall->Number("form", 0);
	const bool bClose = strcmp(pCall->Text("action"), "close") == 0;
	DisplayDesktop(FormList());
	if(!(bClose ? Desktop::RequestClose(uForm) : Desktop::Activate(uForm)))
	{
		return NoForm(pCall, uForm);
	}
	(void)Sleep(SETTLE_TIME);
	const FormList Forms;
	if(!bClose)
	{
		pCall->Print("It is in front now.");
		return true;
	}
	pCall->Print(Forms.Find(uForm) ? "It was asked to close, and is still there. It may have a question, these are the forms now:\n" : "It is closed.");
	for(uint uIndex = 0; Forms.Find(uForm) && uIndex < Forms.Count(); uIndex++)
	{
		if(Forms[uIndex].uState != FORMSTATE_HIDDEN)
		{
			PrintForm(pCall, Forms[uIndex]);
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Places on a form by their text.

typedef struct _tag_Form_Place {
	int iX;
	int iY;
	int iWidth;
	int iHeight;
	String Text;
	String Type;
} FORMPLACE;

static bool TakeNumber(const char **psText, char cEnd, int *pOut)
{
	const char *sText = *psText;
	const bool bMinus = *sText == '-';
	sText += bMinus ? 1 : 0;
	if(!isdigit(*sText))
	{
		return false;
	}
	*pOut = 0;
	while(isdigit(*sText))
	{
		*pOut = *pOut * 10 + (*sText++ - '0');
	}
	*pOut = bMinus ? -*pOut : *pOut;
	*psText = sText + 1;
	return *sText == cEnd;
}

//One line of a FormDescription. False if it has no text.
static bool ParsePlace(const char *sLine, FORMPLACE *pOut)
{
	while(*sLine == '\t')
	{
		sLine++;
	}
	const int iSpace = IndexOf(sLine, ' ');
	if(iSpace <= 0)
	{
		return false;
	}
	pOut->Type = String(sLine, (uint)iSpace);
	sLine += iSpace + 1;
	if(!TakeNumber(&sLine, ',', &pOut->iX) || !TakeNumber(&sLine, ' ', &pOut->iY) || !TakeNumber(&sLine, 'x', &pOut->iWidth))
	{
		return false;
	}
	pOut->iHeight = 0;
	while(isdigit(*sLine))
	{
		pOut->iHeight = pOut->iHeight * 10 + (*sLine++ - '0');
	}
	const int iStart = IndexOf(sLine, '"'), iEnd = LastIndexOf(sLine, '"');
	if(iStart < 0 || iEnd <= iStart)
	{
		return false;
	}
	pOut->Text = "";
	for(const char *pChar = sLine + iStart + 1; pChar < sLine + iEnd; pChar++)
	{
		if(*pChar == '\\' && pChar + 1 < sLine + iEnd)
		{
			pChar++;
			pOut->Text += (*pChar == 'n') ? '\n' : (*pChar == 't') ? '\t' : *pChar;
		}
		else if(*pChar == '&' && pChar[1] != ' ' && pOut->Type.IsSameName("text") == false)
		{
			//The next letter is underlined.
			pOut->Text += (pChar[1] == '&') ? "&" : "";
			pChar += (pChar[1] == '&') ? 1 : 0;
		}
		else{
			pOut->Text += *pChar;
		}
	}
	return true;
}

//Those with exactly this text, or else those that contain it. The form itself does not count.
static List<FORMPLACE> FindPlaces(char *pDescription, const char *sText)
{
	List<FORMPLACE> Exact, Part;
	bool bFirst = true;
	for(char *pLine = pDescription; *pLine; bFirst = false)
	{
		const int iEnd = IndexOf(pLine, '\n');
		char *pEnd = (iEnd < 0) ? pLine + strlen(pLine) : pLine + iEnd;
		const char cEnd = *pEnd;
		*pEnd = '\0';
		FORMPLACE Place;
		if(!bFirst && ParsePlace(pLine, &Place))
		{
			if(strcmpi(Place.Text.Text(), sText) == 0)
			{
				Exact.Add(Place);
			}
			else if(ContainsText(Place.Text.Text(), sText))
			{
				Part.Add(Place);
			}
		}
		*pEnd = cEnd;
		pLine = pEnd + (cEnd ? 1 : 0);
	}
	return Exact.Count() ? Exact : Part;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Input.

static bool SendInput(const SCREENINPUT &Input)
{
	const uint uStart = GetTickCount();
	while(!RemoteScreen::Send(&Input))
	{
		if(GetTickCount() - uStart > INPUT_TIME)
		{
			return RemoteScreen::Send(&Input, true);
		}
		(void)Sleep(5);
	}
	return true;
}

static void SendKey(uint uKey, bool bDown)
{
	SCREENINPUT Input;
	memset(&Input, 0, sizeof(Input));
	Input.uType = SCREENINPUT_KEY;
	Input.uKey = uKey;
	Input.bDown = bDown;
	(void)SendInput(Input);
}

static void SendModifiers(uint uModifiers, bool bDown)
{
	uint uKey, uModifier;
	for(uint uIndex = 0; (uModifier = Keys::OfModifier(uIndex, &uKey)) != 0; uIndex++)
	{
		if(uModifiers & uModifier)
		{
			SendKey(uKey, bDown);
		}
	}
}

static void SendMouse(int iX, int iY, uint uButtons, int iWheel = 0)
{
	SCREENINPUT Input;
	memset(&Input, 0, sizeof(Input));
	Input.uType = SCREENINPUT_MOUSE;
	Input.iX = iX;
	Input.iY = iY;
	Input.uButtons = uButtons;
	Input.iWheel = iWheel;
	(void)SendInput(Input);
}

//What a click or a key has done to the forms: that is what one wants to know next.
class FormChanges {
public:
	void Print(ToolCall *pCall)
	{
		(void)Sleep(SETTLE_TIME);
		const FormList After;
		for(uint uForm = 0; uForm < After.Count(); uForm++)
		{
			const SYSFORMINFO *pOld = this->Before.Find(After[uForm].uForm);
			const bool bWasThere = pOld && pOld->uState != FORMSTATE_HIDDEN;
			if(!bWasThere && After[uForm].uState != FORMSTATE_HIDDEN)
			{
				pCall->Print("\nOpened: ");
				PrintForm(pCall, After[uForm]);
			}
			else if(After[uForm].bActive && !(pOld && pOld->bActive))
			{
				pCall->Print("\nActive now: form %u \"%s\"", After[uForm].uForm, After[uForm].sTitle);
			}
		}
		for(uint uForm = 0; uForm < this->Before.Count(); uForm++)
		{
			if(this->Before[uForm].uState != FORMSTATE_HIDDEN && !After.Find(this->Before[uForm].uForm))
			{
				pCall->Print("\nClosed: form %u \"%s\"", this->Before[uForm].uForm, this->Before[uForm].sTitle);
			}
		}
	}

private:
	FormList Before;
};

//sX and sY are the names of the arguments. With a form, they count from its corner, and it comes to the front. False after Fail().
static bool ScreenPosition(ToolCall *pCall, const char *sX, const char *sY, int *pX, int *pY)
{
	*pX = pCall->Number(sX, -1);
	*pY = pCall->Number(sY, -1);
	if(!pCall->Has(sX) || !pCall->Has(sY))
	{
		return pCall->Fail("Give %s and %s.", sX, sY);
	}
	if(!pCall->Has("form"))
	{
		return true;
	}
	const uint uForm = (uint)pCall->Number("form", 0);
	const FormList Forms;
	const SYSFORMINFO *pForm = Forms.Find(uForm);
	if(!pForm)
	{
		return NoForm(pCall, uForm);
	}
	*pX += pForm->iX;
	*pY += pForm->iY;
	return true;
}

//Fail() if another form is on top there: a click would be for that one.
static bool IsCovered(ToolCall *pCall, uint uForm, int iX, int iY)
{
	const FormList Forms;
	for(uint uIndex = 0; uIndex < Forms.Count(); uIndex++)
	{
		const SYSFORMINFO &Form = Forms[uIndex];
		if(Form.uState == FORMSTATE_HIDDEN || Form.uState == FORMSTATE_MINIMIZED || iX < Form.iX || iY < Form.iY || iX >= Form.iX + (int)Form.uWidth
			|| iY >= Form.iY + (int)Form.uHeight)
		{
			continue;
		}
		if(Form.uForm != uForm)
		{
			(void)pCall->Fail("Form %u \"%s\" is on top at %d,%d of the screen. Close it or drag it away first.", Form.uForm, Form.sTitle, iX, iY);
		}
		return Form.uForm != uForm;
	}
	(void)pCall->Fail("%d,%d of the screen is not on form %u.", iX, iY, uForm);
	return true;
}

static bool Click(ToolCall *pCall)
{
	const char *sButton = pCall->Text("button", "left");
	const uint uButton = (strcmp(sButton, "right") == 0) ? MOUSEBUTTON_RIGHT : (strcmp(sButton, "middle") == 0) ? MOUSEBUTTON_MIDDLE : MOUSEBUTTON_LEFT;
	const int iCount = pCall->Bool("double") ? 2 : 1;
	int iX, iY;
	KEYPRESS Held;
	Held.uModifiers = 0;
	const char *sHold = pCall->Text("hold");
	if(*sHold && !Keys::Parse((String(sHold) + "+a").Text(), &Held))
	{
		return pCall->Fail("hold is keys like Ctrl or Ctrl+Shift.");
	}
	MutexGuard Guard(&gInputLock);
	const uint uForm = (pCall->Has("form") || pCall->Has("text")) ? FormOf(pCall) : 0;
	if(uForm)
	{
		BringToFront(uForm);
	}
	String What;
	if(pCall->Has("text"))
	{
		char *pDescription = uForm ? Describe(pCall, uForm) : NULL;
		if(!pDescription)
		{
			return false;
		}
		const char *sText = pCall->CleanText("text");
		const List<FORMPLACE> Places = FindPlaces(pDescription, sText);
		free(pDescription);
		const uint uWhich = (uint)pCall->Number("which", 0);
		if(!Places.Count())
		{
			return pCall->Fail("Form %u has no text \"%s\". read_form shows what it has.", uForm, sText);
		}
		if((Places.Count() > 1 && !uWhich) || uWhich > Places.Count())
		{
			(void)pCall->Fail("%u places have this text. Give the number of one as which:", Places.Count());
			for(uint uPlace = 0; uPlace < Places.Count() && uPlace < 20; uPlace++)
			{
				pCall->Print("\n%u: %s %d,%d %dx%d \"%s\"", uPlace + 1, Places[uPlace].Type.Text(), Places[uPlace].iX, Places[uPlace].iY, Places[uPlace].iWidth,
					Places[uPlace].iHeight, Places[uPlace].Text.Text());
			}
			return false;
		}
		const FORMPLACE &Place = Places[uWhich ? uWhich - 1 : 0];
		const FormList Forms;
		const SYSFORMINFO *pForm = Forms.Find(uForm);
		if(!pForm)
		{
			return NoForm(pCall, uForm);
		}
		iX = pForm->iX + Place.iX + Place.iWidth / 2;
		iY = pForm->iY + Place.iY + Place.iHeight / 2;
		What = Place.Text;
	}
	else if(!ScreenPosition(pCall, "x", "y", &iX, &iY))
	{
		return false;
	}
	if(uForm && IsCovered(pCall, uForm, iX, iY))
	{
		return false;
	}
	FormChanges Changes;
	SendMouse(iX, iY, 0);
	(void)Sleep(CLICK_TIME);
	SendModifiers(Held.uModifiers, true);
	for(int iClick = 0; iClick < iCount; iClick++)
	{
		SendMouse(iX, iY, uButton);
		(void)Sleep(CLICK_TIME);
		SendMouse(iX, iY, 0);
		(void)Sleep(CLICK_TIME);
	}
	SendModifiers(Held.uModifiers, false);
	pCall->Print("Clicked at %d,%d of the screen%s%s%s.", iX, iY, What.IsEmpty() ? "" : ", on \"", What.Text(), What.IsEmpty() ? "" : "\"");
	Changes.Print(pCall);
	return true;
}

static bool Drag(ToolCall *pCall)
{
	int iX, iY, iToX, iToY;
	const uint uButton = (strcmp(pCall->Text("button", "left"), "right") == 0) ? MOUSEBUTTON_RIGHT : MOUSEBUTTON_LEFT;
	MutexGuard Guard(&gInputLock);
	if(pCall->Has("form"))
	{
		BringToFront((uint)pCall->Number("form", 0));
	}
	if(!ScreenPosition(pCall, "x", "y", &iX, &iY) || !ScreenPosition(pCall, "to_x", "to_y", &iToX, &iToY))
	{
		return false;
	}
	FormChanges Changes;
	SendMouse(iX, iY, 0);
	(void)Sleep(CLICK_TIME);
	SendMouse(iX, iY, uButton);
	(void)Sleep(CLICK_TIME * 2);
	for(int iStep = 1; iStep <= DRAG_STEPS; iStep++)
	{
		SendMouse(iX + (iToX - iX) * iStep / DRAG_STEPS, iY + (iToY - iY) * iStep / DRAG_STEPS, uButton);
		(void)Sleep(CLICK_TIME / 2);
	}
	(void)Sleep(CLICK_TIME * 2);
	SendMouse(iToX, iToY, 0);
	pCall->Print("Dragged from %d,%d to %d,%d of the screen.", iX, iY, iToX, iToY);
	Changes.Print(pCall);
	return true;
}

static bool MoveMouse(ToolCall *pCall)
{
	int iX, iY;
	const int iWheel = pCall->Number("scroll", 0);
	MutexGuard Guard(&gInputLock);
	if(!ScreenPosition(pCall, "x", "y", &iX, &iY))
	{
		return false;
	}
	SendMouse(iX, iY, 0);
	for(int iStep = 0; iStep < iWheel || iStep < -iWheel; iStep++)
	{
		(void)Sleep(CLICK_TIME / 2);
		SendMouse(iX, iY, 0, (iWheel > 0) ? 1 : -1);
	}
	(void)Sleep(CLICK_TIME * 2);
	pCall->Print("The mouse is at %d,%d of the screen.", iX, iY);
	return true;
}

static bool TypeText(ToolCall *pCall)
{
	const char *sText = pCall->CleanText("text");
	if(strlen(sText) > MAX_TYPED)
	{
		return pCall->Fail("That is too much to type: use the clipboard and Ctrl+V.");
	}
	MutexGuard Guard(&gInputLock);
	if(pCall->Has("form"))
	{
		BringToFront((uint)pCall->Number("form", 0));
	}
	FormChanges Changes;
	for(const char *pChar = sText; *pChar; pChar++)
	{
		if(pChar > sText && (pChar - sText) % TYPED_AT_ONCE == 0)
		{
			Sleep(TYPE_PAUSE);
		}
		if(*pChar == '\n' || *pChar == '\t')
		{
			SendKey((*pChar == '\n') ? KEY_RETURN : KEY_TAB, true);
			SendKey((*pChar == '\n') ? KEY_RETURN : KEY_TAB, false);
		}
		else if((uchar)*pChar >= ' ')
		{
			SCREENINPUT Input;
			memset(&Input, 0, sizeof(Input));
			Input.uType = SCREENINPUT_CHARACTER;
			Input.uKey = (uchar)*pChar;
			(void)SendInput(Input);
		}
	}
	pCall->Print("Typed %u characters.", strlen(sText));
	Changes.Print(pCall);
	return true;
}

static bool PressKeys(ToolCall *pCall)
{
	const int iHold = pCall->Number("hold_ms", 0);
	const uint uHold = (iHold < 0) ? 0 : (iHold > 10000) ? 10000 : (uint)iHold;
	const DataNode *pKeys = pCall->List("keys");
	KEYPRESS Key;
	for(const DataNode *pKey = pKeys->First(); pKey; pKey = pKey->Next())
	{
		if(!Keys::Parse(pKey->Text() ? pKey->Text() : "", &Key) || !Key.uKey)
		{
			return pCall->Fail("There is no key \"%s\". Keys are " KEY_NAMES ".", pKey->Text() ? pKey->Text() : "");
		}
	}
	MutexGuard Guard(&gInputLock);
	if(pCall->Has("form"))
	{
		BringToFront((uint)pCall->Number("form", 0));
	}
	FormChanges Changes;
	for(const DataNode *pKey = pKeys->First(); pKey; pKey = pKey->Next())
	{
		(void)Keys::Parse(pKey->Text(), &Key);
		SendModifiers(Key.uModifiers, true);
		SendKey(Key.uKey, true);
		(void)Sleep(uHold ? uHold : CLICK_TIME / 2);
		SendKey(Key.uKey, false);
		SendModifiers(Key.uModifiers, false);
		(void)Sleep(CLICK_TIME / 2);
	}
	pCall->Print("Pressed.");
	Changes.Print(pCall);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Pictures.

//A picture of 0x00RRGGBB, smaller if it is too large for a model.
static bool SetPicture(ToolCall *pCall, const uint *pPixels, int iFullWidth, int iX, int iY, int iWidth, int iHeight)
{
	const int iLargest = (iWidth > iHeight) ? iWidth : iHeight;
	const int iNewWidth = (iLargest > MAX_PICTURE) ? iWidth * MAX_PICTURE / iLargest : iWidth;
	const int iNewHeight = (iLargest > MAX_PICTURE) ? iHeight * MAX_PICTURE / iLargest : iHeight;
	Image Picture;
	if(!Picture.Create((iNewWidth < 1) ? 1 : iNewWidth, (iNewHeight < 1) ? 1 : iNewHeight))
	{
		return pCall->Fail("There is not enough memory for the picture.");
	}
	for(int iRow = 0; iRow < Picture.Height(); iRow++)
	{
		//The average of the pixels that become this one.
		const int iTop = iRow * iHeight / Picture.Height();
		const int iBottom = (iRow + 1) * iHeight / Picture.Height();
		for(int iColumn = 0; iColumn < Picture.Width(); iColumn++)
		{
			const int iLeft = iColumn * iWidth / Picture.Width();
			const int iRight = (iColumn + 1) * iWidth / Picture.Width();
			uint uRed = 0, uGreen = 0, uBlue = 0, uCount = 0;
			for(int iFromY = iTop; iFromY < iBottom || iFromY == iTop; iFromY++)
			{
				const uint *pRow = pPixels + (iY + iFromY) * iFullWidth + iX;
				for(int iFromX = iLeft; iFromX < iRight || iFromX == iLeft; iFromX++, uCount++)
				{
					uRed += (pRow[iFromX] >> 16) & 255;
					uGreen += (pRow[iFromX] >> 8) & 255;
					uBlue += pRow[iFromX] & 255;
				}
			}
			Picture.Pixels()[iRow * Picture.Width() + iColumn] = ARGB(255, uRed / uCount, uGreen / uCount, uBlue / uCount);
		}
	}
	uint uBytes;
	const char *sError;
	byte *pPNG = ImageWriter::MakePNG(&Picture, &uBytes, &sError);
	if(!pPNG)
	{
		return pCall->Fail("%s", sError);
	}
	pCall->SetPicture(pPNG, uBytes);
	if(Picture.Width() != iWidth)
	{
		pCall->Print("The picture is smaller than what it shows: multiply its positions with %d.%02d. An area with at most %d pixels on each side is exact.\n", iWidth / Picture.Width(),
			(iWidth % Picture.Width()) * 100 / Picture.Width(), MAX_PICTURE);
	}
	return true;
}

static void PrintTextScreen(ToolCall *pCall, const SYSSCREENSTATE &State, const SCREENCELL *pText)
{
	char *sLine = new char[State.uWidth * UTF8_MAX_BYTES + 1];
	for(uint uLine = 0; uLine < State.uHeight; uLine++)
	{
		uint uLength = 0;	//In bytes, without the spaces at the end.
		uint uBytes = 0;
		for(uint uColumn = 0; uColumn < State.uWidth; uColumn++)
		{
			const uint c = SCREENCELL_CHARACTER(pText[uLine * State.uWidth + uColumn]);
			uBytes += Utf8Encode(c ? c : ' ', sLine + uBytes);
			uLength = (c && c != ' ') ? uBytes : uLength;
		}
		sLine[uLength] = '\0';
		pCall->AddText(sLine);
		pCall->AddText("\n");
	}
	delete[] sLine;
}

static bool Screenshot(ToolCall *pCall)
{
	SYSSCREENSTATE State;
	memset(&State, 0, sizeof(State));
	uint *pPixels = NULL;
	int iWidth = 0, iHeight = 0;
	const uint uForm = (uint)pCall->Number("form", 0);
	bool bOK = false;
	if(pCall->Has("form"))
	{
		const FormList Forms;
		const SYSFORMINFO *pForm = Forms.Find(uForm);
		if(!pForm)
		{
			return NoForm(pCall, uForm);
		}
		iWidth = (int)pForm->uWidth;
		iHeight = (int)pForm->uHeight;
		pPixels = (uint *)calloc(iWidth * iHeight, sizeof(uint));
		bOK = pPixels && Desktop::Capture(uForm, pPixels, pForm->uWidth, pForm->uHeight);
		pCall->Print("form %u \"%s\", %d x %d, positions count from its corner, which is at %d,%d of the screen\n", uForm, pForm->sTitle, iWidth, iHeight, pForm->iX, pForm->iY);
	}
	else{
		SCREENCELL *pText = (SCREENCELL *)calloc(1, SCREEN_TEXT_BYTES);
		//It can get another size between the two.
		for(uint uTry = 0; uTry < 3 && pText && !bOK; uTry++)
		{
			if(!RemoteScreen::Capture(&State, NULL, 0, 0, pText) || State.bText)
			{
				break;
			}
			free(pPixels);
			iWidth = (int)State.uWidth;
			iHeight = (int)State.uHeight;
			pPixels = (uint *)calloc(iWidth * iHeight, sizeof(uint));
			bOK = pPixels && RemoteScreen::Capture(&State, pPixels, iWidth, iHeight, pText) && !State.bText && (int)State.uWidth == iWidth && (int)State.uHeight == iHeight;
		}
		if(State.bText && pText)
		{
			pCall->Print("The screen is in text mode, %u x %u characters:\n", State.uWidth, State.uHeight);
			PrintTextScreen(pCall, State, pText);
			free(pText);
			free(pPixels);
			return true;
		}
		free(pText);
		pCall->Print("Screen %d x %d\n", iWidth, iHeight);
	}
	if(!bOK)
	{
		free(pPixels);
		return pCall->Fail("The picture could not be made. Try it again.");
	}
	int iX = pCall->Number("x", 0), iY = pCall->Number("y", 0);
	int iAreaWidth = pCall->Number("width", iWidth - iX), iAreaHeight = pCall->Number("height", iHeight - iY);
	iX = (iX < 0) ? 0 : iX;
	iY = (iY < 0) ? 0 : iY;
	iAreaWidth = (iAreaWidth > iWidth - iX) ? iWidth - iX : iAreaWidth;
	iAreaHeight = (iAreaHeight > iHeight - iY) ? iHeight - iY : iAreaHeight;
	if(iAreaWidth < 1 || iAreaHeight < 1)
	{
		free(pPixels);
		return pCall->Fail("There is nothing in this area.");
	}
	if(iX || iY || iAreaWidth != iWidth || iAreaHeight != iHeight)
	{
		pCall->Print("Only the area from %d,%d with %d x %d\n", iX, iY, iAreaWidth, iAreaHeight);
	}
	const bool bMade = SetPicture(pCall, pPixels, iWidth, iX, iY, iAreaWidth, iAreaHeight);
	free(pPixels);
	return bMade;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Waiting.

static bool LogHasText(ui64 uFrom, const char *sText)
{
	KERNELLOGINFO Info;
	static const uint uSize = 300u * 1024;
	char *pLog = (char *)malloc(uSize + 1);
	const uint uBytes = pLog ? Diagnostics::ReadLog(KERNELLOG_CURRENT, uFrom, pLog, uSize, &Info) : 0;
	bool bFound = false;
	if(pLog)
	{
		pLog[uBytes] = '\0';
		bFound = ContainsText(pLog, sText);
	}
	free(pLog);
	return bFound;
}

static bool WaitFor(ToolCall *pCall)
{
	const int iTimeout = pCall->Number("timeout_seconds", 10);
	const uint uTimeout = (uint)((iTimeout < 0) ? 0 : (iTimeout > 600) ? 600 : iTimeout) * 1000;
	const bool bGone = pCall->Bool("gone");
	const char *sTitle = pCall->Has("form_title") ? pCall->CleanText("form_title") : NULL;
	const char *sText = pCall->Has("text") ? pCall->CleanText("text") : NULL;
	const char *sLog = pCall->Has("log_text") ? pCall->CleanText("log_text") : NULL;
	const uint uProcess = (uint)pCall->Number("process_exit", 0);
	if((sTitle ? 1 : 0) + (sText ? 1 : 0) + (sLog ? 1 : 0) + (uProcess ? 1 : 0) != 1)
	{
		return pCall->Fail("Give one of form_title, text, process_exit and log_text.");
	}
	KERNELLOGINFO Log;
	(void)Diagnostics::ReadLog(KERNELLOG_CURRENT, 0, NULL, 0, &Log);
	const uint uForm = sText ? FormOf(pCall) : 0;
	if(sText && !uForm)
	{
		return false;
	}
	const uint uStart = GetTickCount();
	for(;;)
	{
		bool bThere = false;
		char sPath[PROCESSINFO_PATH];
		if(uProcess)
		{
			bThere = !Symbols::FindProcessPath(uProcess, sPath);
		}
		else if(sLog)
		{
			bThere = LogHasText(Log.uEnd, sLog);
		}
		else if(sTitle)
		{
			const FormList Forms;
			for(uint uIndex = 0; uIndex < Forms.Count() && !bThere; uIndex++)
			{
				bThere = Forms[uIndex].uState != FORMSTATE_HIDDEN && ContainsText(Forms[uIndex].sTitle, sTitle);
				if(bThere && !bGone)
				{
					PrintForm(pCall, Forms[uIndex]);
				}
			}
		}
		else{
			char *pText = (char *)malloc(DESCRIBE_BYTES);
			const uint uLength = pText ? Desktop::Describe(uForm, pText, DESCRIBE_BYTES - 1, WAIT_STEP * 5) : 0;
			if(uLength)
			{
				pText[(uLength < DESCRIBE_BYTES) ? uLength : DESCRIBE_BYTES - 1] = '\0';
				bThere = ContainsText(pText, sText);
			}
			else{
				bThere = bGone && FormList().Find(uForm) != NULL;	//It may only be busy.
			}
			free(pText);
		}
		const uint uPassed = GetTickCount() - uStart;
		if(bThere != (bGone && !uProcess && !sLog))
		{
			pCall->Print("It happened after %u ms.", uPassed);
			return true;
		}
		if(uPassed >= uTimeout)
		{
			return pCall->Fail("It did not happen within %u seconds.", uTimeout / 1000);
		}
		(void)Sleep(WAIT_STEP);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool UseClipboard(ToolCall *pCall)
{
	uint uLength;
	if(pCall->Has("text"))
	{
		const char *sText = pCall->CleanText("text");
		if(!Clipboard::SetText(sText, strlen(sText)))
		{
			return pCall->Fail("The text is too long for the clipboard.");
		}
		pCall->Print("Copied.");
		return true;
	}
	char *pText = Clipboard::GetText(&uLength);
	if(!pText)
	{
		return pCall->Fail(Clipboard::HasPicture() ? "The clipboard has a picture." : Clipboard::HasFiles() ? "The clipboard has files." : "The clipboard is empty.");
	}
	pCall->AddText(pText);
	free(pText);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define END					{ NULL, PARAMETER_TEXT, false, NULL, NULL }
#define FORM_PARAMETER		{ "form", PARAMETER_NUMBER, false, "The id of a form. It comes to the front, and x and y count from its corner. Without it, from that of the screen.", NULL }

static const TOOLPARAMETER gNoParameters[] = { END };

static const TOOLPARAMETER gReadFormParameters[] = { { "form", PARAMETER_NUMBER, false, "The id from list_forms. Default the active one.", NULL }, END };

static const TOOLPARAMETER gActionParameters[] = {
	{ "form", PARAMETER_NUMBER, true, "The id from list_forms.", NULL },
	{ "action", PARAMETER_TEXT, true, "activate brings it to the front, also if it is minimized. close is as if the user closes it: it can ask to save first.", "activate|close" }, END };

static const TOOLPARAMETER gScreenshotParameters[] = {
	{ "form", PARAMETER_NUMBER, false, "Only this form, also if others cover it. Default the whole screen.", NULL },
	{ "x", PARAMETER_NUMBER, false, "Only an area, to see details: its left side.", NULL },
	{ "y", PARAMETER_NUMBER, false, "Its top.", NULL },
	{ "width", PARAMETER_NUMBER, false, "Its width.", NULL },
	{ "height", PARAMETER_NUMBER, false, "Its height.", NULL }, END };

static const TOOLPARAMETER gClickParameters[] = {
	{ "text", PARAMETER_TEXT, false, "Click the control, menu item or line with this text on the form. Better than a position.", NULL },
	{ "which", PARAMETER_NUMBER, false, "If several have the text: 1 for the first one.", NULL },
	{ "x", PARAMETER_NUMBER, false, "Instead of text: the position in pixels.", NULL },
	{ "y", PARAMETER_NUMBER, false, "The same.", NULL },
	{ "form", PARAMETER_NUMBER, false, "The id of a form. It comes to the front, and x and y count from its corner. Without it, x and y are of the screen, and text is on the active form.",
		NULL },
	{ "button", PARAMETER_TEXT, false, "Default left.", "left|right|middle" },
	{ "double", PARAMETER_BOOL, false, "A double click. Default false.", NULL },
	{ "hold", PARAMETER_TEXT, false, "Keys that are down meanwhile: Ctrl, Shift or Ctrl+Shift.", NULL }, END };

static const TOOLPARAMETER gDragParameters[] = {
	{ "x", PARAMETER_NUMBER, true, "Where the button goes down.", NULL }, { "y", PARAMETER_NUMBER, true, "The same.", NULL },
	{ "to_x", PARAMETER_NUMBER, true, "Where it is released.", NULL }, { "to_y", PARAMETER_NUMBER, true, "The same.", NULL }, FORM_PARAMETER,
	{ "button", PARAMETER_TEXT, false, "Default left.", "left|right" }, END };

static const TOOLPARAMETER gMoveParameters[] = {
	{ "x", PARAMETER_NUMBER, true, "In pixels.", NULL }, { "y", PARAMETER_NUMBER, true, "The same.", NULL }, FORM_PARAMETER,
	{ "scroll", PARAMETER_NUMBER, false, "Steps of the wheel there. Down is positive.", NULL }, END };

static const TOOLPARAMETER gTypeParameters[] = {
	{ "text", PARAMETER_TEXT, true, "\\n is Enter, \\t is Tab.", NULL },
	{ "form", PARAMETER_NUMBER, false, "Bring this one to the front first. Default what is active.", NULL }, END };

static const TOOLPARAMETER gPressParameters[] = {
	{ "keys", PARAMETER_TEXTS, true, "One after the other, like [\"Ctrl+S\", \"Enter\"]. Keys: " KEY_NAMES ".", NULL },
	{ "form", PARAMETER_NUMBER, false, "Bring this one to the front first. Default what is active.", NULL },
	{ "hold_ms", PARAMETER_NUMBER, false, "How long each is down, for games.", NULL }, END };

static const TOOLPARAMETER gWaitParameters[] = {
	{ "form_title", PARAMETER_TEXT, false, "A form with this in its title is there.", NULL },
	{ "text", PARAMETER_TEXT, false, "This text is on the form.", NULL },
	{ "form", PARAMETER_NUMBER, false, "For text. Default the active one.", NULL },
	{ "process_exit", PARAMETER_NUMBER, false, "The process with this id has ended.", NULL },
	{ "log_text", PARAMETER_TEXT, false, "The kernel writes this in its log from now on.", NULL },
	{ "gone", PARAMETER_BOOL, false, "For form_title and text: wait until it is not there any more. Default false.", NULL },
	{ "timeout_seconds", PARAMETER_NUMBER, false, "Default 10.", NULL }, END };

static const TOOLPARAMETER gClipboardParameters[] = { { "text", PARAMETER_TEXT, false, "Copy this. Without it, the tool returns what is there.", NULL }, END };

static const TOOL gTools[] = {
	{ "list_forms", TOOL_READS, "All forms on the desktop from the top down: id, title, position, state, process.", gNoParameters, ListForms },
	{ "read_form", TOOL_READS, "What is on a form as text: each control with its position, state and text, and everything it draws as text. Use this before a screenshot.",
		gReadFormParameters, ReadForm },
	{ "screenshot", TOOL_READS, "A picture of the screen, a form or an area. In text mode, the text of the screen.", gScreenshotParameters, Screenshot },
	{ "click", 0, "Clicks on something, by its text or by a position. Returns which forms opened or closed.", gClickParameters, Click },
	{ "type_text", 0, "Types text where the focus is.", gTypeParameters, TypeText },
	{ "press_keys", 0, "Presses keys and shortcuts.", gPressParameters, PressKeys },
	{ "drag", 0, "Drags with the mouse, for example a form by its title, or a file.", gDragParameters, Drag },
	{ "move_mouse", 0, "Moves the mouse without a click, for tips and hover, or scrolls there.", gMoveParameters, MoveMouse },
	{ "form_action", 0, "Brings a form to the front, or closes it.", gActionParameters, FormAction },
	{ "wait_for", TOOL_READS, "Waits until one thing happens, instead of asking again and again.", gWaitParameters, WaitFor },
	{ "clipboard", 0, "Reads or sets the text of the clipboard.", gClipboardParameters, UseClipboard }
};

extern const TOOLLIST gFormTools = TOOL_LIST(gTools);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
