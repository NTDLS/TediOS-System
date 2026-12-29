////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_PROGRESSBAR_H_
#define _FORMS_PROGRESSBAR_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ProgressBar: how far something is, from Minimum() to Maximum(), 0 to 100 at first. SetShowText(true) writes the
        percentage in the middle.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ProgressBar : public Control {
public:
	virtual const char *TypeName(void) { return "ProgressBar"; }
	ProgressBar(void);

	void SetRange(int iMinimum, int iMaximum);
	int Minimum(void) { return this->iMinimum; }
	int Maximum(void) { return this->iMaximum; }
	void SetValue(int iValue);		//Kept inside the range.
	int Value(void) { return this->iValue; }
	void SetShowText(bool bShow) { this->bShowText = bShow; this->Invalidate(); }

protected:
	virtual void OnDescribe(FormDescription *pOut);
	virtual void OnPaint(Painter *pPainter);

private:
	int iMinimum;
	int iMaximum;
	int iValue;
	bool bShowText;

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedProgressBar1(void);
	virtual void ReservedProgressBar2(void);

private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
