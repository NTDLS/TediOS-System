///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_BUTTON_H_
#define _FORMS_BUTTON_H_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Button: raises Click when it is clicked, or with Space or Enter while it has the focus. Form::SetAcceptButton() and
        SetCancelButton() make Enter and Escape click it anywhere on the form. With SetDialogResult(), a click also
        closes the form, and Form::ShowDialog() returns that result. SetImage() puts a picture at the left of the text.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Button : public Control {
public:
	virtual const char *TypeName(void) { return "Button"; }
	Button(void);

	void SetDialogResult(int iResult) { this->iDialogResult = iResult; }	//DIALOG_*, see Form.h.
	int DialogResult(void) { return this->iDialogResult; }

	void SetImage(const Image *pImage);		//Not owned: it has to stay, like one of Resources. NULL for none.
	int ContentWidth(void);					//Of the picture and the text, without the room around them.

protected:
	virtual void OnClick(void);
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseEnter(void);
	virtual void OnMouseLeave(void);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual bool OnMnemonic(char cLetter);

private:
	int iDialogResult;
	const Image *pImage;

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedButton1(void);
	virtual void ReservedButton2(void);

private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
