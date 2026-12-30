////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CALC_ENTRY_CPP_
#define _CALC_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A calculator for whole numbers. The buttons, or the keys: the digits, + - * /, Enter or = for the result,
        Backspace for the last digit, and Escape or Delete to start again.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/sprintf.H"
#include "CalcFormDesign.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MARGIN			10

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class CalcForm : public CalcFormDesign {
public:
	CalcForm(void)
	{
		this->Press('C');
	}

protected:
	virtual bool OnKeyDown(const KEYPRESS *pKey)
	{
		char cKey = (pKey->uCharacter < 128) ? (char)pKey->uCharacter : '\0';
		if(pKey->uKey == KEY_RETURN)
		{
			cKey = '=';
		}
		else if(pKey->uKey == KEY_BACKSPACE)
		{
			cKey = '\b';
		}
		else if(pKey->uKey == KEY_ESCAPE || pKey->uKey == KEY_DELETE)
		{
			cKey = 'C';
		}
		if((cKey >= '0' && cKey <= '9') || cKey == '+' || cKey == '-' || cKey == '*' || cKey == '/' || cKey == '='
			|| cKey == '\b' || cKey == 'C')
		{
			this->Press(cKey);
			return true;
		}
		return false;
	}

private:
	void OnAbout(Component *pSender)
	{
		char sVerBlurb[255];
		char sVerTitle[255];

		snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
		snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

		MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
	}

	void OnKey(Component *pSender)
	{
		//The text is the key, except of two.
		this->Press((pSender == &this->BackButton) ? '\b' : (pSender == &this->SignButton) ? 'N' : static_cast<Button *>(pSender)->Text()[0]);
	}

	void Press(char cKey)
	{
		if(cKey == 'C' || (this->bError && cKey != '\b'))
		{
			this->iTotal = 0;
			this->iEntry = 0;
			this->cOperator = 0;
			this->bTyping = false;
			this->bError = false;
			if(cKey == 'C')
			{
				this->ShowNumber(0);
				return;
			}
		}
		if(this->bError)
		{
			return;
		}

		if(cKey >= '0' && cKey <= '9')
		{
			const int iDigit = cKey - '0';
			if(!this->bTyping)
			{
				this->iEntry = 0;
				this->bTyping = true;
			}
			if(this->iEntry < 100000000 && this->iEntry > -100000000)
			{
				this->iEntry = this->iEntry * 10 + ((this->iEntry < 0) ? -iDigit : iDigit);
			}
			this->ShowNumber(this->iEntry);
		}
		else if(cKey == '\b')
		{
			if(this->bTyping)
			{
				this->iEntry /= 10;
				this->ShowNumber(this->iEntry);
			}
		}
		else if(cKey == 'N')
		{
			this->iEntry = -this->iEntry;
			this->bTyping = true;
			this->ShowNumber(this->iEntry);
		}
		else{
			//An operator or =: the one before is done first, like 2 + 3 * 4 = 20 on a simple calculator.
			if(this->bTyping || !this->cOperator)
			{
				if(!this->Apply())
				{
					return;
				}
				this->ShowNumber(this->iTotal);
			}
			this->cOperator = (cKey == '=') ? 0 : cKey;
			this->iEntry = this->iTotal;
			this->bTyping = false;
		}
	}

	bool Apply(void)
	{
		switch(this->cOperator)
		{
			case '+':
				this->iTotal += this->iEntry;
				break;
			case '-':
				this->iTotal -= this->iEntry;
				break;
			case '*':
				this->iTotal *= this->iEntry;
				break;
			case '/':
				if(this->iEntry == 0)
				{
					this->bError = true;
					this->Screen.SetText("Can not divide by 0");
					return false;
				}
				this->iTotal /= this->iEntry;
				break;
			default:
				this->iTotal = this->iEntry;
				break;
		}
		return true;
	}

	void ShowNumber(int iValue)
	{
		char sValue[16];
		snprintf(sValue, sizeof(sValue), "%d", iValue);
		this->Screen.SetText(sValue);
	}

	int iTotal;
	int iEntry;
	char cOperator;		//0 for none.
	bool bTyping;		//A number is being typed: the next digit adds to it.
	bool bError;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	CalcForm Main;
	return Application::Run(&Main);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
