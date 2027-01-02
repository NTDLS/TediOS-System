///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_TOOLBUTTON_H_
#define _FORMS_TOOLBUTTON_H_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ToolButton: a large button with its picture above its text. It is flat until the mouse is over it, and then the square around the
        picture is sunken. Only that square is the button: a click on the text does nothing. For small pictures in a row, see ToolBar.h.

            this->Open.SetText("Open");
            this->Open.SetBounds(8, 8, 64, 69);
            this->Open.SetImage(Resources::Open.GetImage());
            this->Open.SetDisabledImage(Resources::OpenGray.GetImage());
            this->Open.Click.Add(this, &MainForm::OnOpen);
            this->Add(&this->Open);
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Image;

class ToolButton : public Control {
public:
	virtual const char *TypeName(void) { return "ToolButton"; }
	ToolButton(void);

	//Neither is owned: they have to stay, like those of Resources. NULL for none.
	void SetImage(const Image *pImage);
	void SetDisabledImage(const Image *pImage);		//Displayed while the button is disabled. Without one, the other is.
	void SetFaceSize(int iSize);					//Of the square of the picture, 50 by default. The text is below it.
	int FaceSize(void) { return this->iFaceSize; }

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseEnter(void);
	virtual void OnMouseLeave(void);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseUp(const MOUSEEVENT *pMouse);
	virtual void OnClick(void);

private:
	int FaceLeft(void) { return (this->iWidth - this->iFaceSize) / 2; }

	const Image *pImage;
	const Image *pDisabledImage;
	int iFaceSize;
	bool bOnFace;		//The mouse went down on the face, not on the text.

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedToolButton1(void);
	virtual void ReservedToolButton2(void);

private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
