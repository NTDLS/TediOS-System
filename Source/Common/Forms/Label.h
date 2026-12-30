///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_LABEL_H_
#define _FORMS_LABEL_H_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Label: text that the user can not change, with \n for more lines. With AutoSize (the default), it is as large as
        its text.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Label : public Control {
public:
	virtual const char *TypeName(void) { return "Label"; }
	Label(void);

	void SetAutoSize(bool bAutoSize);
	bool AutoSize(void) { return this->bAutoSize; }
	void SetTextAlign(uint uAlign);		//TEXTALIGN_*, of every line.
	uint TextAlign(void) { return this->uAlign; }

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnTextChanged(void);
	virtual void OnFontChanged(void);

private:
	void Fit(void);

	bool bAutoSize;
	uint uAlign;

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedLabel1(void);
	virtual void ReservedLabel2(void);

private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
